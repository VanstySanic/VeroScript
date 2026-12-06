// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

using System.Globalization;
using System.Text;
using System.Text.Json;
using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.Operations;
using Microsoft.CodeAnalysis.VisualBasic;
using Microsoft.CodeAnalysis.VisualBasic.Syntax;
using VeroScript.CSharpFrontend;

namespace VeroScript.VisualBasic;

public sealed record VisualBasicSourceMapEntry(int GeneratedLine, CSharpSourceLocation Original);

public sealed record VisualBasicTranspileResult(string Source, IReadOnlyList<VisualBasicSourceMapEntry> SourceMap,
	IReadOnlyList<CSharpDiagnostic> Diagnostics)
{
	public bool Succeeded => Source.Length != 0
		&& Diagnostics.All(diagnostic => diagnostic.Severity != CSharpDiagnosticSeverity.Error);

	public string GetSourceMapJson() => JsonSerializer.Serialize(new { version = 1, lines = SourceMap });
}

public static partial class VisualBasicTranspiler
{
	public static VisualBasicTranspileResult Translate(VisualBasicAnalysis analysis, string? entryModule = null,
		CancellationToken cancellationToken = default)
	{
		ArgumentNullException.ThrowIfNull(analysis);
		cancellationToken.ThrowIfCancellationRequested();
		if (!analysis.Declarations.Succeeded) return new("", [], analysis.Declarations.Diagnostics);
		try
		{
			return new Emitter(analysis.Compilation, cancellationToken).Run(entryModule, analysis.Declarations.Diagnostics);
		}
		catch (UnsupportedSyntax failure)
		{
			return new("", [], analysis.Declarations.Diagnostics.Append(failure.Diagnostic).ToArray());
		}
	}

	private sealed class UnsupportedSyntax(string message, Location? location) : Exception(message)
	{
		internal CSharpDiagnostic Diagnostic { get; } = new(CSharpDiagnosticSeverity.Error,
			"VSVB3001", message, LocationIn(location));
	}

	private static CSharpSourceLocation LocationIn(Location? location)
	{
		if (location is null || !location.IsInSource) return CSharpSourceLocation.None;
		FileLinePositionSpan span = location.GetLineSpan();
		return new(span.Path, span.StartLinePosition.Line + 1, span.StartLinePosition.Character + 1,
			location.SourceSpan.Start, location.SourceSpan.Length);
	}

	private sealed partial class Emitter(VisualBasicCompilation compilation, CancellationToken cancellationToken)
	{
		private readonly StringBuilder output = new();
		private readonly List<VisualBasicSourceMapEntry> sourceMap = [];
		private readonly Dictionary<IMethodSymbol, Function> functions = new(SymbolEqualityComparer.Default);
		private readonly Dictionary<ISymbol, string> variables = new(SymbolEqualityComparer.Default);
		private readonly Stack<ILoopOperation> loops = new();
		private readonly HashSet<ILocalSymbol> predeclaredLocals = new(SymbolEqualityComparer.Default);
		private int indentation;
		private int lineNumber = 1;
		private int nextTemporary;
		private ILocalSymbol? functionResult;

		private sealed record Function(IMethodSymbol Symbol, DeclaredType Owner, SyntaxNode Syntax,
			IBlockOperation? Body, string Name, int Id, Property? AutomaticProperty = null)
		{
			internal string QualifiedName => Owner.Name + "::" + Name;
		}

		internal VisualBasicTranspileResult Run(string? entryModule, IReadOnlyList<CSharpDiagnostic> diagnostics)
		{
			CollectDeclarations();
			CollectDirectCalls();
			Function entry = FindEntry(entryModule);
			foreach (DeclaredType type in types.Values.OrderBy(type => BaseDepth(type.Symbol)))
			{
				EmitType(type);
			}

			bool takesArguments = entry.Symbol.Parameters.Length != 0;
			string callEntry = entry.QualifiedName + (takesArguments ? "(args);" : "();");
			WriteLine(takesArguments ? "int main(string[] args)" : "int main()");
			WriteLine("{");
			++indentation;
			if (entry.Symbol.ReturnsVoid)
			{
				WriteLine(callEntry);
				WriteLine("return 0;");
			}
			else
			{
				WriteLine("return " + callEntry);
			}
			--indentation;
			WriteLine("}");
			EmitHelpers();
			return new(output.ToString(), sourceMap.ToArray(), diagnostics);
		}

		private Function FindEntry(string? entryType)
		{
			VisualBasicCompilationOptions options = compilation.Options.WithOutputKind(OutputKind.ConsoleApplication);
			if (entryType is not null)
			{
				options = options.WithMainTypeName(entryType);
			}
			IMethodSymbol? resolved = compilation.WithOptions(options).GetEntryPoint(cancellationToken);
			SyntaxReference? syntax = resolved?.DeclaringSyntaxReferences.FirstOrDefault();
			if (resolved is not null && syntax is not null && IsEntrySignature(resolved))
			{
				Function? function = functions.Values.FirstOrDefault(candidate =>
					candidate.Body is not null && candidate.Syntax.SyntaxTree == syntax.SyntaxTree && candidate.Syntax.Span == syntax.Span);
				if (function is not null) return function;
			}

			throw new UnsupportedSyntax("Expected one accessible Sub Main or Function Main As Integer with zero parameters "
				+ "or one String() parameter. Use the qualified entry type when several types declare Main.",
				resolved?.Locations.FirstOrDefault());
		}

		private void DeclareDefaultLocals(IBlockOperation body)
		{
			foreach (IVariableDeclaratorOperation variable in body.Descendants().OfType<IVariableDeclaratorOperation>())
			{
				cancellationToken.ThrowIfCancellationRequested();
				ILocalSymbol local = variable.Symbol;
				if (local.IsStatic)
				{
					throw Unsupported(variable.Syntax, "local static variable");
				}
				var initializer = variable.Initializer ?? (variable.Parent as IVariableDeclarationOperation)?.Initializer;
				if (initializer is not null && (local.IsConst || !initializer.Value.DescendantsAndSelf()
					.OfType<ILocalReferenceOperation>().Any(reference => SymbolEqualityComparer.Default.Equals(reference.Local, local))))
				{
					continue;
				}

				// VB initializes the slot once per call. A self-referencing initializer reads
				// its current value, then writes to the same slot each time the declaration runs.
				predeclaredLocals.Add(local);
				WriteLine(TypeOf(local.Type, variable.Syntax) + " " + Variable(local) + " = "
					+ DefaultValue(local.Type, variable.Syntax) + ";", variable.Syntax);
			}
		}

		private void EmitBlock(IBlockOperation block)
		{
			foreach (IOperation statement in block.Operations)
			{
				Statement(statement);
			}
		}

		private void Statement(IOperation statement)
		{
			cancellationToken.ThrowIfCancellationRequested();
			switch (statement)
			{
				case IBlockOperation block:
					{
						Braced(block);
						break;
					}
				case IVariableDeclarationGroupOperation group:
					{
						foreach (IVariableDeclarationOperation declaration in group.Declarations)
						{
							foreach (IVariableDeclaratorOperation variable in declaration.Declarators)
							{
								Declare(variable.Symbol, variable.Initializer?.Value ?? declaration.Initializer?.Value, variable.Syntax);
							}
						}
						break;
					}
				case IExpressionStatementOperation expression:
					{
						if (!(expression.Operation is IInvocationOperation call && EmitFieldReferenceCall(call, ""))
							&& !EmitMemberAssignment(expression.Operation))
						{
							WriteLine(Expression(expression.Operation) + ";", statement.Syntax);
						}
						break;
					}
				case IReturnOperation returned when returned.Kind == OperationKind.Return:
					{
						if (!(returned.ReturnedValue is IInvocationOperation returningCall && EmitFieldReferenceCall(returningCall, "return ")))
						{
							Return(returned.ReturnedValue, statement.Syntax);
						}
						break;
					}
				case IConditionalOperation conditional when conditional.Type is null:
					{
						WriteLine("if (" + Expression(conditional.Condition) + ")", statement.Syntax);
						Braced(conditional.WhenTrue);
						if (conditional.WhenFalse is not null)
						{
							WriteLine("else");
							Braced(conditional.WhenFalse);
						}
						break;
					}
				case IWhileLoopOperation loop:
					{
						While(loop);
						break;
					}
				case IForToLoopOperation loop:
					{
						ForTo(loop);
						break;
					}
				case IBranchOperation branch:
					{
						Branch(branch);
						break;
					}
				case ILabeledOperation label when label.IsImplicit && label.Operation is null:
				case IEmptyOperation:
					{
						break;
					}
				default:
					{
						throw Unsupported(statement.Syntax, statement.Kind.ToString());
					}
			}
		}

		private void Declare(ILocalSymbol local, IOperation? initializer, SyntaxNode syntax)
		{
			if (initializer is null) return;
			string name = Variable(local);
			if (!predeclaredLocals.Contains(local))
			{
				name = (local.IsConst ? "const " : "") + TypeOf(local.Type, syntax) + " " + name;
			}
			WriteLine(name + " = " + Expression(initializer) + ";", syntax);
		}

		private void Return(IOperation? returned, SyntaxNode syntax)
		{
			string value = returned is not null ? Expression(returned) : functionResult is not null ? Variable(functionResult) : "";
			WriteLine(value.Length == 0 ? "return;" : "return " + value + ";", syntax);
		}

		private void Braced(IOperation statement)
		{
			WriteLine("{");
			++indentation;
			if (statement is IBlockOperation block)
			{
				EmitBlock(block);
			}
			else
			{
				Statement(statement);
			}
			--indentation;
			WriteLine("}");
		}

		private void While(IWhileLoopOperation loop)
		{
			string condition = loop.Condition is null ? "true" : Expression(loop.Condition);
			if (loop.ConditionIsUntil)
			{
				condition = "!(" + condition + ")";
			}
			loops.Push(loop);
			if (loop.ConditionIsTop || loop.Condition is null)
			{
				WriteLine("while (" + condition + ")", loop.Syntax);
				Braced(loop.Body);
			}
			else
			{
				WriteLine("do", loop.Syntax);
				Braced(loop.Body);
				WriteLine("while (" + condition + ");");
			}
			loops.Pop();
		}

		private void ForTo(IForToLoopOperation loop)
		{
			ISymbol symbol;
			ITypeSymbol type;

			switch (loop.LoopControlVariable)
			{
				case IVariableDeclaratorOperation declared:
					{
						symbol = declared.Symbol;
						type = declared.Symbol.Type;
						break;
					}
				case ILocalReferenceOperation local:
					{
						symbol = local.Local;
						type = local.Local.Type;
						break;
					}
				case IParameterReferenceOperation parameter:
					{
						symbol = parameter.Parameter;
						type = parameter.Parameter.Type;
						break;
					}
				default:
					{
						throw Unsupported(loop.Syntax, "For control variable");
					}
			}
			if (!TryInteger(type.SpecialType, out IntegerType integer))
			{
				throw Unsupported(loop.Syntax, "For loop with non-integral bounds");
			}

			// Evaluate initial, limit and step once, before assigning the control variable.
			string suffix = (nextTemporary++).ToString(CultureInfo.InvariantCulture);
			string initial = "__initial_" + suffix;
			string limit = "__limit_" + suffix;
			string step = "__step_" + suffix;
			string counter = Variable(symbol);
			WriteLine("{", loop.Syntax);
			++indentation;
			WriteLine(integer.ScriptType + " " + initial + " = " + Expression(loop.InitialValue) + ";");
			WriteLine(integer.ScriptType + " " + limit + " = " + Expression(loop.LimitValue) + ";");
			WriteLine(integer.ScriptType + " " + step + " = " + Expression(loop.StepValue) + ";");
			string condition = integer.Signed
				? step + " >= 0 ? " + counter + " <= " + limit + " : " + counter + " >= " + limit
				: counter + " <= " + limit;
			string update = BinaryInteger(BinaryOperatorKind.Add, integer, counter, step, loop.IsChecked);
			WriteLine("for (" + counter + " = " + initial
				+ "; " + condition + "; " + counter + " = " + update + ")");
			loops.Push(loop);
			Braced(loop.Body);
			loops.Pop();
			--indentation;
			WriteLine("}");
		}

		private void Branch(IBranchOperation branch)
		{
			if (branch.Syntax.IsKind(SyntaxKind.ExitFunctionStatement) || branch.Syntax.IsKind(SyntaxKind.ExitSubStatement)
				|| branch.Syntax.IsKind(SyntaxKind.ExitPropertyStatement))
			{
				Return(null, branch.Syntax);
				return;
			}
			if (loops.TryPeek(out ILoopOperation? loop))
			{
				if (branch.BranchKind == BranchKind.Break && SymbolEqualityComparer.Default.Equals(branch.Target, loop.ExitLabel))
				{
					WriteLine("break;", branch.Syntax);
					return;
				}
				if (branch.BranchKind == BranchKind.Continue && SymbolEqualityComparer.Default.Equals(branch.Target, loop.ContinueLabel))
				{
					WriteLine("continue;", branch.Syntax);
					return;
				}
			}
			throw Unsupported(branch.Syntax, "branch to a nonlocal target");
		}

		private string Variable(ISymbol symbol)
		{
			if (!variables.TryGetValue(symbol, out string? value))
			{
				value = Name(symbol.Name) + "_" + variables.Count.ToString(CultureInfo.InvariantCulture);
				variables.Add(symbol, value);
			}
			return value;
		}

		private static bool IsEntrySignature(IMethodSymbol method) =>
			method.MethodKind == MethodKind.Ordinary && method.IsStatic && string.Equals(method.Name, "Main", StringComparison.OrdinalIgnoreCase)
			&& (method.ReturnsVoid || method.ReturnType.SpecialType == SpecialType.System_Int32)
			&& (method.Parameters.Length == 0 || method.Parameters.Length == 1
				&& method.Parameters[0].RefKind == RefKind.None && IsStringArray(method.Parameters[0].Type));

		private static bool IsStringArray(ITypeSymbol? type) =>
			type is IArrayTypeSymbol { IsSZArray: true, ElementType.SpecialType: SpecialType.System_String };

		private string ParameterType(IParameterSymbol parameter, SyntaxNode syntax) =>
			IsStringArray(parameter.Type) && IsEntrySignature((IMethodSymbol)parameter.ContainingSymbol)
				? "string[]" : TypeOf(parameter.Type, syntax);

		private static string Name(string text) =>
			text.All(character => char.IsAsciiLetterOrDigit(character) || character == '_')
				? "vb_" + text
				: "vbu_" + Convert.ToHexString(Encoding.UTF8.GetBytes(text));

		private void WriteLine(string text, SyntaxNode? original = null)
		{
			if (original is not null)
			{
				sourceMap.Add(new(lineNumber, LocationIn(original.GetLocation())));
			}
			output.Append('\t', indentation).Append(text).Append('\n');
			++lineNumber;
		}

		private static UnsupportedSyntax Unsupported(SyntaxNode syntax, string feature) =>
			new($"Visual Basic {feature} cannot be translated with equivalent semantics.", syntax.GetLocation());
	}
}
