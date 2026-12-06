// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

using System.Collections.Immutable;
using System.Globalization;
using System.Text;
using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.Operations;
using Microsoft.CodeAnalysis.VisualBasic;

namespace VeroScript.VisualBasic;

public static partial class VisualBasicTranspiler
{
	private sealed partial class Emitter
	{
		private string TypeOf(ITypeSymbol? type, SyntaxNode syntax, bool allowVoid = false)
		{
			if (type is INamedTypeSymbol named && types.TryGetValue(named, out DeclaredType? declared) && !declared.IsModule)
			{
				return declared.Name;
			}
			SpecialType value = type?.SpecialType ?? SpecialType.None;
			if (TryInteger(value, out IntegerType integer)) return integer.ScriptType;
			return value switch
			{
				SpecialType.System_Void when allowVoid => "void",
				SpecialType.System_Boolean => "bool",
				SpecialType.System_Single => "float",
				SpecialType.System_Double => "double",
				SpecialType.System_String => "string",
				_ => throw Unsupported(syntax, $"type '{type?.ToDisplayString() ?? "<unknown>"}'")
			};
		}

		private string Expression(IOperation operation)
		{
			cancellationToken.ThrowIfCancellationRequested();
			if (operation.ConstantValue.HasValue)
			{
				return Constant(operation.ConstantValue.Value, operation.Type, operation.Syntax);
			}

			return operation switch
			{
				ILocalReferenceOperation local => Variable(local.Local),
				IParameterReferenceOperation parameter => Variable(parameter.Parameter),
				IParenthesizedOperation group => "(" + Expression(group.Operand) + ")",
				IInvocationOperation call => Invoke(call),
				IObjectCreationOperation creation => Construct(creation),
				IInstanceReferenceOperation { ReferenceKind: InstanceReferenceKind.ContainingTypeInstance } => "this",
				IFieldReferenceOperation field => ReadField(field),
				IPropertyReferenceOperation property when property.Property.Name == "Length"
					&& property.Property.ContainingType.SpecialType == SpecialType.System_Array
					&& property.Instance is not null && IsStringArray(property.Instance.Type) =>
					Coerce("int", "len(" + Expression(property.Instance) + ")"),
				IPropertyReferenceOperation property => ReadProperty(property),
				IArrayElementReferenceOperation element when IsStringArray(element.ArrayReference.Type) && element.Indices.Length == 1 =>
					Expression(element.ArrayReference) + "[" + Expression(element.Indices[0]) + "]",
				IConversionOperation conversion => ConvertValue(conversion),
				IBinaryOperation binary => Binary(binary),
				IUnaryOperation unary => Unary(unary),
				ISimpleAssignmentOperation assignment => Target(assignment.Target) + " = " + Expression(assignment.Value),
				ICompoundAssignmentOperation assignment => Compound(assignment),
				IConditionalOperation { WhenFalse: not null } conditional =>
					"(" + Expression(conditional.Condition) + " ? " + Expression(conditional.WhenTrue)
					+ " : " + Expression(conditional.WhenFalse) + ")",
				_ => throw Unsupported(operation.Syntax, operation.Kind.ToString())
			};
		}

		private string Invoke(IInvocationOperation call)
		{
			IMethodSymbol method = call.TargetMethod;
			if (method.IsStatic && method.Name == "WriteLine"
				&& SymbolEqualityComparer.Default.Equals(method.ContainingType, compilation.GetTypeByMetadataName("System.Console")))
			{
				if (method.Parameters.Length == 0) return "print(\"\")";
				if (method.Parameters.Length == 1 && method.Parameters[0].Type.SpecialType == SpecialType.System_String)
				{
					return "print(\"{}\", " + Expression(call.Arguments[0].Value) + ")";
				}
				throw Unsupported(call.Syntax, "culture-dependent Console.WriteLine overload");
			}

			if (!functions.TryGetValue(method.OriginalDefinition, out Function? function))
			{
				throw Unsupported(call.Syntax, $"call to '{method.ToDisplayString()}'");
			}

			return MethodAccess(function, call.Instance, "") + "(" + ArgumentList(method, call.Arguments, call.Syntax) + ")";
		}

		private string ArgumentList(IMethodSymbol method, ImmutableArray<IArgumentOperation> inputs, SyntaxNode syntax,
			Func<IArgumentOperation, IParameterSymbol, string, string>? prepare = null)
		{
			var arguments = new string[method.Parameters.Length];
			int previousExplicitOrdinal = -1;
			foreach (IArgumentOperation argument in inputs)
			{
				IParameterSymbol parameter = argument.Parameter ?? throw Unsupported(argument.Syntax, "unbound argument");
				if (argument.ArgumentKind == ArgumentKind.Explicit)
				{
					if (parameter.Ordinal <= previousExplicitOrdinal)
					{
						throw Unsupported(argument.Syntax, "out-of-order named arguments");
					}
					previousExplicitOrdinal = parameter.Ordinal;
				}
				if (parameter.RefKind == RefKind.Ref
					&& (argument.ArgumentKind != ArgumentKind.Explicit
						|| !argument.InConversion.IsIdentity || !argument.OutConversion.IsIdentity
						|| !IsWritableVariable(argument.Value)))
				{
					throw Unsupported(argument.Syntax, "ByRef argument requiring a copy or conversion");
				}
				string expression = Expression(argument.Value);
				if (IsClass(parameter.Type) && argument.Value.ConstantValue is { HasValue: true, Value: null })
				{
					expression = Coerce(TypeOf(parameter.Type, argument.Syntax), expression);
				}
				if (prepare is not null)
				{
					expression = prepare(argument, parameter, expression);
				}
				if (parameter.RefKind == RefKind.Ref)
				{
					if (expression.StartsWith('('))
					{
						throw Unsupported(argument.Syntax, "ByRef field on a conditional receiver");
					}
					expression = "ref " + expression;
				}
				arguments[parameter.Ordinal] = expression;
			}
			if (arguments.Any(argument => argument is null))
			{
				throw Unsupported(syntax, "missing argument");
			}
			return string.Join(", ", arguments);
		}

		private string ConvertValue(IConversionOperation operation)
		{
			if (operation.OperatorMethod is not null)
			{
				throw Unsupported(operation.Syntax, "user-defined conversion");
			}
			string value = Expression(operation.Operand);
			if (operation.Conversion.IsIdentity) return value;
			if (operation.Conversion.IsReference && IsClass(operation.Operand.Type) && IsClass(operation.Type))
			{
				for (INamedTypeSymbol? current = (INamedTypeSymbol)operation.Operand.Type!; current is not null; current = BaseType(current))
				{
					if (SymbolEqualityComparer.Default.Equals(current, operation.Type))
					{
						return Coerce(TypeOf(operation.Type, operation.Syntax), value);
					}
				}
			}
			SpecialType source = operation.Operand.Type?.SpecialType ?? SpecialType.None;
			SpecialType target = operation.Type?.SpecialType ?? SpecialType.None;
			if (TryInteger(source, out IntegerType from) && TryInteger(target, out IntegerType to))
			{
				// Roslyn's VB conversion operation does not expose the compilation's overflow option.
				return ConvertInteger(value, from, to, compilation.Options.CheckOverflow);
			}
			if (IsFloating(target) && (TryInteger(source, out _) || IsFloating(source)))
			{
				return Coerce(TypeOf(operation.Type, operation.Syntax), value);
			}
			throw Unsupported(operation.Syntax, $"conversion from '{operation.Operand.Type}' to '{operation.Type}'");
		}

		private string Binary(IBinaryOperation operation)
		{
			if (operation.OperatorMethod is not null || operation.IsLifted)
			{
				throw Unsupported(operation.Syntax, "user-defined or nullable operator");
			}
			if (operation.Syntax.IsKind(SyntaxKind.IsExpression) || operation.Syntax.IsKind(SyntaxKind.IsNotExpression))
			{
				return Infix(ReferenceOperand(operation.LeftOperand),
					operation.Syntax.IsKind(SyntaxKind.IsExpression) ? "==" : "!=", ReferenceOperand(operation.RightOperand));
			}
			string left = Expression(operation.LeftOperand);
			string right = Expression(operation.RightOperand);
			SpecialType operandType = operation.LeftOperand.Type?.SpecialType ?? SpecialType.None;
			SpecialType rightType = operation.RightOperand.Type?.SpecialType ?? SpecialType.None;
			SpecialType resultType = operation.Type?.SpecialType ?? SpecialType.None;
			BinaryOperatorKind kind = operation.OperatorKind;
			if (operandType == SpecialType.System_String && rightType == operandType)
			{
				if (kind is BinaryOperatorKind.Add or BinaryOperatorKind.Concatenate) return Infix(left, "+", right);
				if (!operation.IsCompareText && kind is BinaryOperatorKind.Equals or BinaryOperatorKind.NotEquals)
				{
					return Infix(left, Token(kind), right);
				}
				throw Unsupported(operation.Syntax, "text comparison or ordering");
			}
			if (operandType == SpecialType.System_Boolean && rightType == operandType)
			{
				if (kind is BinaryOperatorKind.And or BinaryOperatorKind.Or)
				{
					string name = kind == BinaryOperatorKind.And ? "bool_and" : "bool_or";
					string token = kind == BinaryOperatorKind.And ? "&&" : "||";
					return Helper(name, $"bool {name}(bool a, bool b) {{ return a {token} b; }}") + $"({left}, {right})";
				}
				if (kind == BinaryOperatorKind.ExclusiveOr) return Infix(left, "!=", right);
				if (kind is BinaryOperatorKind.ConditionalAnd or BinaryOperatorKind.ConditionalOr
					or BinaryOperatorKind.Equals or BinaryOperatorKind.NotEquals)
				{
					return Infix(left, Token(kind), right);
				}
				throw Unsupported(operation.Syntax, "Boolean comparison");
			}
			if (TryInteger(operandType, out _) && TryInteger(rightType, out _))
			{
				if (IsComparison(kind)) return Infix(left, Token(kind), right);
				if (TryInteger(resultType, out IntegerType integer) && IsIntegerOperator(kind))
				{
					return BinaryInteger(kind, integer, left, right, operation.IsChecked);
				}
			}
			if (IsFloating(operandType) && IsFloating(rightType))
			{
				if (IsComparison(kind)) return Infix(left, Token(kind), right);
				if (kind is BinaryOperatorKind.Add or BinaryOperatorKind.Subtract or BinaryOperatorKind.Multiply)
				{
					return Coerce(TypeOf(operation.Type, operation.Syntax), Infix(left, Token(kind), right));
				}
			}
			throw Unsupported(operation.Syntax, $"operator '{kind}'");
		}

		private string Unary(IUnaryOperation operation)
		{
			if (operation.OperatorMethod is not null || operation.IsLifted)
			{
				throw Unsupported(operation.Syntax, "user-defined or nullable unary operator");
			}
			string value = Expression(operation.Operand);
			if (operation.OperatorKind == UnaryOperatorKind.Plus) return value;
			SpecialType type = operation.Type?.SpecialType ?? SpecialType.None;
			if (TryInteger(type, out IntegerType integer))
			{
				if (operation.OperatorKind == UnaryOperatorKind.Minus)
				{
					return BinaryInteger(BinaryOperatorKind.Subtract, integer, Coerce(integer.ScriptType, "0"), value, operation.IsChecked);
				}
				if (operation.OperatorKind == UnaryOperatorKind.Not)
				{
					return FromBits("~" + ToBits(value, integer), integer);
				}
			}
			if (type == SpecialType.System_Boolean && operation.OperatorKind == UnaryOperatorKind.Not) return "!(" + value + ")";
			if (IsFloating(type) && operation.OperatorKind == UnaryOperatorKind.Minus)
			{
				return Coerce(TypeOf(operation.Type, operation.Syntax), "-(" + value + ")");
			}
			throw Unsupported(operation.Syntax, $"unary operator '{operation.OperatorKind}'");
		}

		private string Compound(ICompoundAssignmentOperation operation)
		{
			string target = Target(operation.Target);
			return target + " = " + CompoundValue(operation, target);
		}

		private string CompoundValue(ICompoundAssignmentOperation operation, string left)
		{
			if (!operation.InConversion.IsIdentity || !operation.OutConversion.IsIdentity
				|| operation.IsLifted || operation.OperatorMethod is not null)
			{
				throw Unsupported(operation.Syntax, "compound assignment requiring a conversion or user-defined operator");
			}
			string value = Expression(operation.Value);
			SpecialType type = operation.Target.Type?.SpecialType ?? SpecialType.None;
			BinaryOperatorKind kind = operation.OperatorKind;
			if (TryInteger(type, out IntegerType integer) && IsIntegerOperator(kind))
			{
				return BinaryInteger(kind, integer, left, value, operation.IsChecked);
			}
			else if (type == SpecialType.System_String && kind is BinaryOperatorKind.Add or BinaryOperatorKind.Concatenate)
			{
				return Infix(left, "+", value);
			}
			else if (IsFloating(type) && kind is BinaryOperatorKind.Add or BinaryOperatorKind.Subtract or BinaryOperatorKind.Multiply)
			{
				return Coerce(TypeOf(operation.Target.Type, operation.Syntax), Infix(left, Token(kind), value));
			}
			throw Unsupported(operation.Syntax, $"compound assignment '{kind}'");
		}

		private string Target(IOperation operation) => IsWritableVariable(operation)
			? Expression(operation) : throw Unsupported(operation.Syntax, "assignment to a nonlocal variable");

		private bool IsWritableVariable(IOperation operation) =>
			operation is ILocalReferenceOperation { Local.IsConst: false } or IParameterReferenceOperation
			|| operation is IFieldReferenceOperation { Field: { IsConst: false, IsReadOnly: false } field }
				&& fields.ContainsKey(field);

		private static bool IsFloating(SpecialType type) => type is SpecialType.System_Single or SpecialType.System_Double;

		private static string Infix(string left, string token, string right) => $"({left} {token} {right})";

		private string Coerce(string target, string value)
		{
			string? builtin = target switch
			{
				"int" => "to_int",
				"unsigned int" => "to_unsigned",
				"int64" => "to_int64",
				"uint64" => "to_uint64",
				"float" => "to_float",
				"double" => "to_double",
				_ => null
			};
			if (builtin is not null) return builtin + "(" + value + ")";

			// Use the checked argument conversion shared by VM and AOT for the
			// narrow scalar widths and for assigning a precise class reference type.
			string name = "as_" + target;
			return Helper(name, $"{target} {name}({target} value) {{ return value; }}") + "(" + value + ")";
		}

		private static bool IsComparison(BinaryOperatorKind kind) => kind is
			BinaryOperatorKind.Equals or BinaryOperatorKind.NotEquals or BinaryOperatorKind.LessThan
			or BinaryOperatorKind.LessThanOrEqual or BinaryOperatorKind.GreaterThan or BinaryOperatorKind.GreaterThanOrEqual;

		private static string Token(BinaryOperatorKind kind) => kind switch
		{
			BinaryOperatorKind.Add => "+",
			BinaryOperatorKind.Subtract => "-",
			BinaryOperatorKind.Multiply => "*",
			BinaryOperatorKind.IntegerDivide => "/",
			BinaryOperatorKind.Remainder => "%",
			BinaryOperatorKind.And => "&",
			BinaryOperatorKind.Or => "|",
			BinaryOperatorKind.ExclusiveOr => "^",
			BinaryOperatorKind.ConditionalAnd => "&&",
			BinaryOperatorKind.ConditionalOr => "||",
			BinaryOperatorKind.LeftShift => "<<",
			BinaryOperatorKind.RightShift => ">>",
			BinaryOperatorKind.Equals => "==",
			BinaryOperatorKind.NotEquals => "!=",
			BinaryOperatorKind.LessThan => "<",
			BinaryOperatorKind.LessThanOrEqual => "<=",
			BinaryOperatorKind.GreaterThan => ">",
			BinaryOperatorKind.GreaterThanOrEqual => ">=",
			_ => throw new ArgumentOutOfRangeException(nameof(kind))
		};

		private string DefaultValue(ITypeSymbol type, SyntaxNode syntax) =>
			IsClass(type) ? "nullptr" : type.SpecialType switch
			{
				SpecialType.System_Boolean => "false",
				SpecialType.System_String => "\"\"",
				_ => Coerce(TypeOf(type, syntax), "0")
			};

		private string Constant(object? value, ITypeSymbol? type, SyntaxNode syntax)
		{
			if (value is null)
			{
				if (type is null)
				{
					throw Unsupported(syntax, "untyped Nothing literal");
				}
				return DefaultValue(type, syntax);
			}
			if (type is null)
			{
				throw Unsupported(syntax, "untyped expression");
			}
			if (TryInteger(type.SpecialType, out IntegerType integer))
			{
				string text = value is char character ? ((ushort)character).ToString(CultureInfo.InvariantCulture)
					: System.Convert.ToString(value, CultureInfo.InvariantCulture)!;
				return Coerce(integer.ScriptType, IntegerLiteral(text, integer.Signed));
			}
			return value switch
			{
				bool boolean => boolean ? "true" : "false",
				float number when float.IsFinite(number) => FloatingLiteral(number.ToString("R", CultureInfo.InvariantCulture)) + "f",
				double number when double.IsFinite(number) => FloatingLiteral(number.ToString("R", CultureInfo.InvariantCulture)),
				string text => StringLiteral(text, syntax),
				_ => throw Unsupported(syntax, $"constant of type '{type}'")
			};
		}

		private static string FloatingLiteral(string text) => text.Contains('.') || text.Contains('E') ? text : text + ".0";

		private static string StringLiteral(string value, SyntaxNode syntax)
		{
			var text = new StringBuilder("\"");
			for (int index = 0; index < value.Length; ++index)
			{
				char character = value[index];
				switch (character)
				{
					case '"':
						{
							text.Append("\\\"");
							break;
						}
					case '\\':
						{
							text.Append("\\\\");
							break;
						}
					case '\t':
						{
							text.Append("\\t");
							break;
						}
					case '\r':
						{
							text.Append("\\r");
							break;
						}
					case '\n':
						{
							text.Append("\\n");
							break;
						}
					default:
						{
							if (char.IsHighSurrogate(character) && index + 1 < value.Length && char.IsLowSurrogate(value[index + 1]))
							{
								text.Append(character).Append(value[++index]);
							}
							else if (char.IsSurrogate(character) || char.IsControl(character))
							{
								throw Unsupported(syntax, "string literal with unsupported code units");
							}
							else
							{
								text.Append(character);
							}
							break;
						}
				}
			}
			return text.Append('"').ToString();
		}
	}
}
