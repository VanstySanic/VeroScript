// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

using System.Globalization;
using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.Operations;
using Microsoft.CodeAnalysis.VisualBasic;
using Microsoft.CodeAnalysis.VisualBasic.Syntax;

namespace VeroScript.VisualBasic;

public static partial class VisualBasicTranspiler
{
	private sealed partial class Emitter
	{
		private readonly Dictionary<INamedTypeSymbol, DeclaredType> types = new(SymbolEqualityComparer.Default);
		private readonly Dictionary<IFieldSymbol, Storage> fields = new(SymbolEqualityComparer.Default);
		private readonly Dictionary<IPropertySymbol, Property> properties = new(SymbolEqualityComparer.Default);
		private readonly Dictionary<IMethodSymbol, string> methodNames = new(SymbolEqualityComparer.Default);
		private readonly HashSet<IMethodSymbol> directCalls = new(SymbolEqualityComparer.Default);
		private Function? currentFunction;
		private int storageCount;

		private sealed class DeclaredType(INamedTypeSymbol symbol, SyntaxNode syntax, int id)
		{
			internal INamedTypeSymbol Symbol { get; } = symbol;
			internal SyntaxNode Syntax { get; } = syntax;
			internal bool IsModule => Symbol.TypeKind == TypeKind.Module;
			// Unique global names keep constructor initializer lookup and AOT qualified calls
			// independent of the original VB namespace. Roslyn retains the source identity.
			internal string Name { get; } = (symbol.TypeKind == TypeKind.Module ? "vbgen_module_" : "vbgen_class_")
				+ Ordinal(id) + "_" + Emitter.Name(symbol.Name);
			internal List<Storage> Storage { get; } = [];
			internal List<Function> Functions { get; } = [];
		}

		private sealed record Storage(ISymbol Symbol, ITypeSymbol Type, SyntaxNode Syntax, string Name,
			IOperation? Initializer);

		private sealed record Property(IPropertySymbol Symbol, Storage? BackingField);

		private void CollectDeclarations()
		{
			var scopes = new Stack<INamespaceSymbol>();
			scopes.Push(compilation.Assembly.GlobalNamespace);
			while (scopes.TryPop(out INamespaceSymbol? scope))
			{
				cancellationToken.ThrowIfCancellationRequested();
				foreach (INamespaceSymbol child in scope.GetNamespaceMembers().OrderByDescending(child => child.Name, StringComparer.Ordinal))
				{
					scopes.Push(child);
				}
				foreach (INamedTypeSymbol type in scope.GetTypeMembers()
					.Where(type => type.DeclaringSyntaxReferences.Length != 0).OrderBy(type => type.Name, StringComparer.Ordinal))
				{
					SyntaxNode declaration = type.DeclaringSyntaxReferences[0].GetSyntax(cancellationToken);
					if (type.TypeKind is not (TypeKind.Module or TypeKind.Class)
						|| type.IsGenericType || type.Interfaces.Length != 0)
					{
						throw Unsupported(declaration, $"type declaration '{type.Name}'");
					}
					RejectSourceAttributes(type, declaration);
					types.Add(type, new(type, declaration, types.Count));
				}
			}

			var treeOrder = compilation.SyntaxTrees.Select((tree, index) => (tree, index))
				.ToDictionary(entry => entry.tree, entry => entry.index);
			foreach (DeclaredType type in types.Values)
			{
				if (!type.IsModule && BaseType(type.Symbol) is INamedTypeSymbol parent && !types.ContainsKey(parent))
				{
					throw Unsupported(type.Syntax, "external base class");
				}

				// Partial class initializers follow compilation-file order, then declaration order.
				foreach (ISymbol member in type.Symbol.GetMembers().Where(member => !member.IsImplicitlyDeclared && member.DeclaringSyntaxReferences.Length != 0)
					.OrderBy(member => treeOrder[member.DeclaringSyntaxReferences[0].SyntaxTree])
					.ThenBy(member => member.DeclaringSyntaxReferences[0].Span.Start))
				{
					cancellationToken.ThrowIfCancellationRequested();
					SyntaxNode declaration = member.DeclaringSyntaxReferences[0].GetSyntax(cancellationToken);
					RejectSourceAttributes(member, declaration);
					switch (member)
					{
						case IFieldSymbol { IsConst: true }:
							{
								break;
							}
						case IFieldSymbol { AssociatedSymbol: null, IsReadOnly: false } field:
							{
								CollectField(type, field, declaration);
								break;
							}
						case IPropertySymbol property:
							{
								CollectProperty(type, property, declaration);
								break;
							}
						case IMethodSymbol { MethodKind: MethodKind.PropertyGet or MethodKind.PropertySet }:
							{
								break;
							}
						case IMethodSymbol { MethodKind: MethodKind.Ordinary or MethodKind.Constructor } method:
							{
								CollectFunction(type, method, declaration);
								break;
							}
						default:
							{
								throw Unsupported(declaration, $"member '{member.Name}'");
							}
					}
				}
				if (!type.IsModule)
				{
					foreach (IMethodSymbol constructor in type.Symbol.InstanceConstructors.Where(method => method.IsImplicitlyDeclared))
					{
						CollectFunction(type, constructor, type.Syntax);
					}
					ValidateConstructorSignatures(type);
				}
			}
		}

		private static void RejectSourceAttributes(ISymbol symbol, SyntaxNode declaration)
		{
			if (symbol.GetAttributes().Any(attribute => attribute.ApplicationSyntaxReference is not null))
			{
				throw Unsupported(declaration, "runtime attribute");
			}
		}

		private void CollectField(DeclaredType owner, IFieldSymbol field, SyntaxNode syntax)
		{
			VariableDeclaratorSyntax? declaration = syntax as VariableDeclaratorSyntax ?? syntax.Parent as VariableDeclaratorSyntax;
			if (declaration is null)
			{
				throw Unsupported(syntax, "field declaration");
			}
			Storage storage = CollectStorage(owner, field, field.Type, syntax,
				(SyntaxNode?)declaration.Initializer ?? declaration.AsClause as AsNewClauseSyntax);
			fields.Add(field, storage);
		}

		private void CollectProperty(DeclaredType owner, IPropertySymbol symbol, SyntaxNode syntax)
		{
			if (symbol.Parameters.Length != 0 || symbol.RefKind != RefKind.None || symbol.IsWithEvents)
			{
				throw Unsupported(syntax, "indexed, ByRef-returning or WithEvents property");
			}

			PropertyStatementSyntax declaration = syntax as PropertyStatementSyntax
				?? (syntax as PropertyBlockSyntax)?.PropertyStatement
				?? throw Unsupported(syntax, "property declaration");
			_ = TypeOf(symbol.Type, syntax);
			bool automatic = declaration.Parent is not PropertyBlockSyntax && !symbol.IsAbstract;
			Storage? storage = automatic ? CollectStorage(owner, symbol, symbol.Type, syntax,
				(SyntaxNode?)declaration.Initializer ?? declaration.AsClause as AsNewClauseSyntax) : null;
			var property = new Property(symbol, storage);
			properties.Add(symbol, property);
			foreach (IMethodSymbol method in new[] { symbol.GetMethod, symbol.SetMethod }.OfType<IMethodSymbol>())
			{
				SyntaxNode accessor = method.DeclaringSyntaxReferences.FirstOrDefault()?.GetSyntax(cancellationToken) ?? syntax;
				RejectSourceAttributes(method, accessor);
				CollectFunction(owner, method, accessor, automatic ? property : null);
			}
		}

		private Storage CollectStorage(DeclaredType owner, ISymbol symbol, ITypeSymbol type,
			SyntaxNode syntax, SyntaxNode? initializer)
		{
			_ = TypeOf(type, syntax);
			IOperation? value = null;
			if (initializer is not null)
			{
				value = compilation.GetSemanticModel(initializer.SyntaxTree).GetOperation(initializer, cancellationToken) switch
				{
					IFieldInitializerOperation field => field.Value,
					IPropertyInitializerOperation property => property.Value,
					_ => throw Unsupported(initializer, "member initializer")
				};
				if (symbol.IsStatic && !value.ConstantValue.HasValue)
				{
					throw Unsupported(initializer, "nonconstant Shared initializer");
				}
			}
			var slot = new Storage(symbol, type, syntax, Name(symbol.Name) + "_slot" + Ordinal(storageCount++), value);
			owner.Storage.Add(slot);
			return slot;
		}

		private void CollectFunction(DeclaredType owner, IMethodSymbol symbol, SyntaxNode declaration,
			Property? automaticProperty = null)
		{
			if (symbol.IsGenericMethod || symbol.IsAsync || symbol.IsExtern || symbol.IsExtensionMethod
				|| symbol.PartialDefinitionPart is not null || symbol.PartialImplementationPart is not null
				|| symbol.RefKind != RefKind.None || symbol.Parameters.Any(parameter =>
					parameter.IsParams || parameter.RefKind is not (RefKind.None or RefKind.Ref)))
			{
				throw Unsupported(declaration, $"signature of '{symbol.Name}'");
			}
			foreach (IParameterSymbol parameter in symbol.Parameters)
			{
				RejectSourceAttributes(parameter, declaration);
				_ = ParameterType(parameter, declaration);
			}
			_ = TypeOf(symbol.ReturnType, declaration, allowVoid: true);

			IBlockOperation? body = null;
			if (automaticProperty is null && !symbol.IsAbstract && !symbol.IsImplicitlyDeclared)
			{
				var block = declaration as MethodBlockBaseSyntax ?? declaration.Parent as MethodBlockBaseSyntax;
				if (block is null || block.BlockStatement.Modifiers.Any(SyntaxKind.IteratorKeyword)
					|| block.BlockStatement is MethodStatementSyntax { HandlesClause: not null })
				{
					throw Unsupported(declaration, $"body of '{symbol.Name}'");
				}
				body = compilation.GetSemanticModel(block.SyntaxTree).GetOperation(block, cancellationToken) as IBlockOperation
					?? throw Unsupported(block, $"body of '{symbol.Name}'");
			}
			else if (symbol.IsImplicitlyDeclared && symbol.MethodKind != MethodKind.Constructor && automaticProperty is null)
			{
				throw Unsupported(declaration, $"implicit member '{symbol.Name}'");
			}

			string name = symbol.MethodKind == MethodKind.Constructor ? owner.Name : MethodName(symbol);
			var function = new Function(symbol, owner, declaration, body, name, functions.Count, automaticProperty);
			owner.Functions.Add(function);
			functions.Add(symbol, function);
		}

		private void ValidateConstructorSignatures(DeclaredType type)
		{
			var signatures = new HashSet<string>(StringComparer.Ordinal);
			foreach (Function function in type.Functions.Where(function => function.Symbol.MethodKind == MethodKind.Constructor))
			{
				string signature = string.Join(",", function.Symbol.Parameters.Select(parameter =>
					ParameterType(parameter, function.Syntax) + (parameter.RefKind == RefKind.Ref ? "&" : "")));
				if (!signatures.Add(signature))
				{
					throw Unsupported(function.Syntax, "constructors with the same signature after type mapping");
				}
			}
		}

		private string MethodName(IMethodSymbol symbol)
		{
			IMethodSymbol slot = symbol;
			while (slot.OverriddenMethod is IMethodSymbol @base)
			{
				slot = @base;
			}
			if (!methodNames.TryGetValue(slot, out string? name))
			{
				name = Name(slot.Name) + "_" + Ordinal(methodNames.Count);
				methodNames.Add(slot, name);
			}
			return name;
		}

		private void CollectDirectCalls()
		{
			foreach (DeclaredType type in types.Values)
			{
				if (type.IsModule)
				{
					continue;
				}
				foreach (Function function in type.Functions)
				{
					if (function.Body is not null)
					{
						Scan(function.Body);
					}
				}
				foreach (Storage storage in type.Storage)
				{
					if (storage.Initializer is not null)
					{
						Scan(storage.Initializer);
					}
				}
			}

			void Scan(IOperation root)
			{
				foreach (IOperation node in root.DescendantsAndSelf())
				{
					cancellationToken.ThrowIfCancellationRequested();
					if (node is IInvocationOperation call && IsDirectReceiver(call.Instance))
					{
						Record(call.TargetMethod);
					}
					else if (node is IPropertyReferenceOperation property && IsDirectReceiver(property.Instance))
					{
						Record(property.Property.GetMethod);
						Record(property.Property.SetMethod);
					}
				}
			}

			void Record(IMethodSymbol? method)
			{
				if (method is not null && !method.IsAbstract && HasVirtualSlot(method) && functions.ContainsKey(method.OriginalDefinition))
				{
					directCalls.Add(method.OriginalDefinition);
				}
			}
		}

		private static bool HasVirtualSlot(IMethodSymbol method) => method.IsVirtual || method.IsOverride || method.IsAbstract;

		private static bool IsDirectReceiver(IOperation? instance) => instance is IInstanceReferenceOperation reference
			&& (reference.Syntax.IsKind(SyntaxKind.MyBaseExpression) || reference.Syntax.IsKind(SyntaxKind.MyClassExpression));

		private static string DirectName(Function function) => "vbgen_body_" + Ordinal(function.Id);

		private static INamedTypeSymbol? BaseType(INamedTypeSymbol symbol) =>
			symbol.BaseType is { SpecialType: not SpecialType.System_Object } parent ? parent : null;

		private static int BaseDepth(INamedTypeSymbol type)
		{
			int depth = 0;
			for (INamedTypeSymbol? parent = BaseType(type); parent is not null; parent = BaseType(parent))
			{
				++depth;
			}
			return depth;
		}

		private bool IsClass(ITypeSymbol? type) =>
			type is INamedTypeSymbol named && types.TryGetValue(named, out DeclaredType? declaration) && !declaration.IsModule;

		private static string Ordinal(int number) => number.ToString(CultureInfo.InvariantCulture);

		private void EmitType(DeclaredType type)
		{
			if (type.IsModule)
			{
				WriteLine("namespace " + type.Name, type.Syntax);
				WriteLine("{");
				++indentation;
			}
			if (!type.IsModule)
			{
				string baseType = BaseType(type.Symbol) is INamedTypeSymbol parent ? " : public " + types[parent].Name : "";
				WriteLine("class " + type.Name + (type.Symbol.IsSealed ? " final" : "") + baseType, type.Syntax);
				WriteLine("{");
				++indentation;
			}
			foreach (Storage storage in type.Storage)
			{
				if (!type.IsModule)
				{
					WriteLine(storage.Symbol is IPropertySymbol ? "private:" : AccessLabel(storage.Symbol));
				}
				string prefix = !type.IsModule && storage.Symbol.IsStatic ? "static " : "";
				string value = storage.Symbol.IsStatic && storage.Initializer is not null
					? Expression(storage.Initializer) : DefaultValue(storage.Type, storage.Syntax);
				WriteLine(prefix + TypeOf(storage.Type, storage.Syntax) + " " + storage.Name + " = " + value + ";", storage.Syntax);
			}
			foreach (Function function in type.Functions)
			{
				EmitFunction(function);
			}
			if (!type.IsModule)
			{
				--indentation;
				WriteLine("};");
			}
			if (type.IsModule)
			{
				--indentation;
				WriteLine("}");
			}
		}

		private static string AccessLabel(ISymbol symbol) => symbol.DeclaredAccessibility switch
		{
			Accessibility.Private => "private:",
			Accessibility.Protected or Accessibility.ProtectedAndInternal => "protected:",
			_ => "public:"
		};

		private void EmitFunction(Function function)
		{
			currentFunction = function;
			variables.Clear();
			nextTemporary = 0;
			functionResult = function.Body?.Locals.SingleOrDefault(local => local.IsFunctionValue);
			IMethodSymbol method = function.Symbol;
			string returnType = method.MethodKind == MethodKind.Constructor ? "" : TypeOf(method.ReturnType, function.Syntax, allowVoid: true) + " ";
			StringList parameters = BuildParameters(function);
			bool split = directCalls.Contains(method);
			string signature = "(" + parameters.Declarations + ")";
			string prefix = method.IsStatic && !function.Owner.IsModule ? "static " : "";
			string modifier = method.IsVirtual || method.IsAbstract ? "virtual " : "";
			string suffix = (method.IsOverride ? " override" : "") + (method.IsSealed ? " final" : "");
			if (!function.Owner.IsModule)
			{
				WriteLine(AccessLabel(method));
			}
			if (method.IsAbstract)
			{
				WriteLine(modifier + returnType + function.Name + signature + suffix + " = 0;", function.Syntax);
				currentFunction = null;
				return;
			}
			if (split)
			{
				WriteLine(modifier + returnType + function.Name + signature + suffix, function.Syntax);
				WriteLine("{");
				++indentation;
				WriteLine((method.ReturnsVoid ? "" : "return ") + "this." + DirectName(function) + "(" + parameters.Forward + ");");
				--indentation;
				WriteLine("}");
				modifier = "";
				suffix = "";
			}

			(string initializer, int skip) = ConstructorInitializer(function);
			WriteLine(prefix + modifier + returnType + (split ? DirectName(function) : function.Name)
				+ signature + suffix + initializer, function.Syntax);
			WriteLine("{");
			++indentation;
			if (method.MethodKind == MethodKind.Constructor)
			{
				EmitInstanceInitializers(function.Owner);
			}
			if (function.AutomaticProperty?.BackingField is Storage storage)
			{
				string target = StorageAccess(storage, function.Owner, "this");
				WriteLine(method.MethodKind == MethodKind.PropertyGet ? "return " + target + ";"
					: target + " = " + Variable(method.Parameters[0]) + ";", function.Syntax);
			}
			else if (function.Body is IBlockOperation body)
			{
				DeclareDefaultLocals(body);
				foreach (IOperation statement in body.Operations.Skip(skip))
				{
					Statement(statement);
				}
			}
			--indentation;
			WriteLine("}");
			currentFunction = null;
		}

		private void EmitInstanceInitializers(DeclaredType owner)
		{
			// VB initializes derived instance fields after the base constructor.
			// Keep these assignments in the constructor body for both VM and AOT.
			foreach (Storage storage in owner.Storage)
			{
				if (storage.Symbol.IsStatic || storage.Initializer is null)
				{
					continue;
				}
				WriteLine("this." + storage.Name + " = " + Expression(storage.Initializer) + ";", storage.Initializer.Syntax);
			}
		}

		private sealed record StringList(string Declarations, string Forward);

		private StringList BuildParameters(Function function)
		{
			var declarations = new List<string>();
			var forward = new List<string>();
			foreach (IParameterSymbol parameter in function.Symbol.Parameters)
			{
				bool isRef = parameter.RefKind == RefKind.Ref;
				string name = Variable(parameter);
				declarations.Add(ParameterType(parameter, function.Syntax) + (isRef ? "& " : " ") + name);
				forward.Add((isRef ? "&" : "") + name);
			}
			return new(string.Join(", ", declarations), string.Join(", ", forward));
		}

		private (string Text, int Skip) ConstructorInitializer(Function function)
		{
			if (function.Symbol.MethodKind != MethodKind.Constructor) return ("", 0);
			INamedTypeSymbol? parent = BaseType(function.Owner.Symbol);
			if (function.Body is null)
			{
				return (parent is null ? "" : " : " + types[parent].Name + "()", 0);
			}
			if (function.Body.Operations.FirstOrDefault() is not IExpressionStatementOperation
				{ Operation: IInvocationOperation { TargetMethod.MethodKind: MethodKind.Constructor } initializer })
			{
				throw Unsupported(function.Syntax, "constructor initialization");
			}

			INamedTypeSymbol target = initializer.TargetMethod.ContainingType;
			if (target.SpecialType == SpecialType.System_Object) return ("", 1);
			if (parent is null || !SymbolEqualityComparer.Default.Equals(parent, target))
			{
				throw Unsupported(initializer.Syntax, "delegating constructor");
			}
			return (" : " + types[target].Name + "("
				+ ArgumentList(initializer.TargetMethod, initializer.Arguments, initializer.Syntax) + ")", 1);
		}

		private static string StorageAccess(Storage storage, DeclaredType owner, string receiver) =>
			(storage.Symbol.IsStatic ? owner.Name + "::" : receiver + ".") + storage.Name;
	}
}
