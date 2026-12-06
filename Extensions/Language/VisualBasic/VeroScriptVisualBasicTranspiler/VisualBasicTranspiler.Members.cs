// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.Operations;

namespace VeroScript.VisualBasic;

public static partial class VisualBasicTranspiler
{
	private sealed partial class Emitter
	{
		private string Construct(IObjectCreationOperation creation)
		{
			if (creation.Constructor is not IMethodSymbol constructor || creation.Initializer is not null
				|| !functions.TryGetValue(constructor.OriginalDefinition, out Function? function))
			{
				throw Unsupported(creation.Syntax, "construction of an external class or an object initializer");
			}
			return function.Owner.Name + "(" + ArgumentList(constructor, creation.Arguments, creation.Syntax) + ")";
		}

		private string ReferenceOperand(IOperation operand)
		{
			while (true)
			{
				if (operand.ConstantValue is { HasValue: true, Value: null }) return "nullptr";
				if (operand is IParenthesizedOperation group)
				{
					operand = group.Operand;
				}
				else if (operand is IConversionOperation { Type.SpecialType: SpecialType.System_Object } conversion
					&& conversion.Conversion.IsReference)
				{
					operand = conversion.Operand;
				}
				else
				{
					break;
				}
			}
			if (!IsClass(operand.Type))
			{
				throw Unsupported(operand.Syntax, "reference comparison of a non-script class value");
			}
			return Expression(operand);
		}

		private string MethodAccess(Function function, IOperation? instance, string receiver)
		{
			if (function.Symbol.IsStatic) return function.QualifiedName;
			if (instance is null)
			{
				throw Unsupported(function.Syntax, "omitted instance receiver");
			}
			string name = IsDirectReceiver(instance) && directCalls.Contains(function.Symbol)
				? DirectName(function) : function.Name;
			return (receiver.Length == 0 ? Receiver(instance) : receiver) + "." + name;
		}

		private string ReadField(IFieldReferenceOperation field)
		{
			if (!fields.TryGetValue(field.Field, out Storage? storage))
			{
				throw Unsupported(field.Syntax, $"field '{field.Field.Name}'");
			}
			return StorageAccess(storage, types[field.Field.ContainingType], field.Field.IsStatic ? "" : Receiver(field.Instance));
		}

		private string ReadProperty(IPropertyReferenceOperation read)
		{
			if (!properties.TryGetValue(read.Property, out Property? property) || property.Symbol.GetMethod is null)
			{
				throw Unsupported(read.Syntax, $"property '{read.Property.Name}'");
			}
			return MethodAccess(functions[property.Symbol.GetMethod], read.Instance, "") + "()";
		}

		private string Receiver(IOperation? instance)
		{
			while (instance is IParenthesizedOperation group)
			{
				instance = group.Operand;
			}
			return instance is null ? "" : Expression(instance);
		}

		private bool EmitFieldReferenceCall(IInvocationOperation call, string prefix)
		{
			if (!functions.TryGetValue(call.TargetMethod.OriginalDefinition, out Function? function)
				|| !call.Arguments.Any(argument => argument.Parameter?.RefKind == RefKind.Ref
					&& argument.Value is IFieldReferenceOperation))
			{
				return false;
			}

			WriteLine("{", call.Syntax);
			++indentation;
			string receiver = "";
			if (!function.Symbol.IsStatic && call.Instance is { } instance && instance is not IInstanceReferenceOperation)
			{
				receiver = DeclareTemporary(instance.Type!, instance.Syntax, Expression(instance), byRef: false);
			}

			// A real ref local preserves field aliasing and evaluation order. .NET AOT
			// can forward these locals as writable ref arguments to the callee.
			string arguments = ArgumentList(call.TargetMethod, call.Arguments, call.Syntax, (argument, parameter, value) =>
			{
				bool byRef = parameter.RefKind == RefKind.Ref;
				if (byRef && argument.Value is not IFieldReferenceOperation) return value;
				return DeclareTemporary(parameter.Type, argument.Syntax, value, byRef);
			});
			WriteLine(prefix + MethodAccess(function, call.Instance, receiver) + "(" + arguments + ");", call.Syntax);
			--indentation;
			WriteLine("}");
			return true;
		}

		private string DeclareTemporary(ITypeSymbol type, SyntaxNode syntax, string value, bool byRef)
		{
			string temporary = "__argument_" + Ordinal(nextTemporary++);
			WriteLine((byRef ? "ref " : "") + TypeOf(type, syntax) + " " + temporary + " = " + value + ";", syntax);
			return temporary;
		}

		private bool EmitMemberAssignment(IOperation operation)
		{
			IOperation? target = operation switch
			{
				ISimpleAssignmentOperation simple => simple.Target,
				ICompoundAssignmentOperation compound => compound.Target,
				_ => null
			};
			IOperation? instance;
			Storage? storage;
			Property? property = null;
			DeclaredType owner;
			switch (target)
			{
				case IFieldReferenceOperation field when fields.TryGetValue(field.Field, out storage):
					{
						instance = field.Field.IsStatic ? null : field.Instance;
						owner = types[field.Field.ContainingType];
						break;
					}
				case IPropertyReferenceOperation targetProperty when properties.TryGetValue(targetProperty.Property, out property):
					{
						instance = targetProperty.Property.IsStatic ? null : targetProperty.Instance;
						owner = types[targetProperty.Property.ContainingType];
						storage = null;
						if (property.Symbol.SetMethod is null
							&& currentFunction?.Symbol.MethodKind == MethodKind.Constructor
							&& currentFunction.Owner == owner)
						{
							storage = property.BackingField;
						}
						break;
					}
				default:
					return false;
			}

			// VB reads the receiver before the value expression. Keep an explicit copy of
			// the reference when the value may run script or rebind the original variable.
			bool snapshot = instance is not null and not IInstanceReferenceOperation;
			string receiver = snapshot ? "__receiver_" + Ordinal(nextTemporary++) : Receiver(instance);
			if (snapshot)
			{
				WriteLine("{", operation.Syntax);
				++indentation;
				WriteLine(TypeOf(instance!.Type, instance.Syntax) + " " + receiver + " = " + Expression(instance) + ";", instance.Syntax);
			}

			string value;
			string? fieldTarget = storage is null ? null : StorageAccess(storage, owner, receiver);
			if (operation is ICompoundAssignmentOperation compoundAssignment)
			{
				string read = fieldTarget ?? PropertyCall(property!.Symbol.GetMethod, instance, receiver, "", target!.Syntax);
				value = CompoundValue(compoundAssignment, read);
			}
			else
			{
				value = Expression(((ISimpleAssignmentOperation)operation).Value);
			}
			string write = fieldTarget is null
				? PropertyCall(property!.Symbol.SetMethod, instance, receiver, value, target!.Syntax)
				: fieldTarget + " = " + value;
			WriteLine(write + ";", operation.Syntax);
			if (snapshot)
			{
				--indentation;
				WriteLine("}");
			}
			return true;
		}

		private string PropertyCall(IMethodSymbol? method, IOperation? instance, string receiver, string argument,
			SyntaxNode syntax)
		{
			if (method is null)
			{
				throw Unsupported(syntax, "property access without an accessor");
			}
			return MethodAccess(functions[method], instance, receiver) + "(" + argument + ")";
		}
	}
}
