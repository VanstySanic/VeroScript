// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

using System.Globalization;
using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.VisualBasic;
using Microsoft.CodeAnalysis.VisualBasic.Syntax;
using VeroScript.CSharpFrontend;

namespace VeroScript.VisualBasic;

internal static class VisualBasicDeclarations
{
	internal static CSharpTypeDeclaration[] Read(VisualBasicCompilation compilation, CancellationToken cancellationToken)
	{
		var pending = new Stack<INamespaceOrTypeSymbol>();
		var result = new List<CSharpTypeDeclaration>();
		pending.Push(compilation.Assembly.GlobalNamespace);
		while (pending.TryPop(out INamespaceOrTypeSymbol? symbol))
		{
			cancellationToken.ThrowIfCancellationRequested();
			foreach (INamedTypeSymbol type in symbol.GetTypeMembers())
			{
				pending.Push(type);
			}
			if (symbol is INamespaceSymbol scope)
			{
				foreach (INamespaceSymbol child in scope.GetNamespaceMembers())
				{
					pending.Push(child);
				}
			}
			else if (symbol is INamedTypeSymbol type && type.DeclaringSyntaxReferences.Length != 0)
			{
				result.Add(ReadType(type, cancellationToken));
			}
		}
		return result.OrderBy(type => type.QualifiedName, StringComparer.Ordinal).ToArray();
	}

	private static CSharpTypeDeclaration ReadType(INamedTypeSymbol type, CancellationToken cancellationToken)
	{
		string name = TypeName(type);
		var fields = new List<CSharpFieldDeclaration>();
		var properties = new List<CSharpPropertyDeclaration>();
		var events = new List<CSharpEventDeclaration>();
		var methods = new List<CSharpCallableDeclaration>();
		var values = new List<CSharpEnumValueDeclaration>();
		foreach (ISymbol member in type.GetMembers().Where(member => !member.IsImplicitlyDeclared))
		{
			cancellationToken.ThrowIfCancellationRequested();
			switch (member)
			{
				case IFieldSymbol field when type.TypeKind == TypeKind.Enum && field.HasConstantValue:
					{
						values.Add(new(field.Name, MemberName(field), Constant(field.ConstantValue),
							Documentation(field, cancellationToken), Attributes(field, cancellationToken), LocationOf(field)));
						break;
					}
				case IFieldSymbol field when field.AssociatedSymbol is null:
					{
						fields.Add(ReadField(field, cancellationToken));
						break;
					}
				case IPropertySymbol property:
					{
						properties.Add(ReadProperty(property, cancellationToken));
						break;
					}
				case IEventSymbol eventSymbol:
					{
						events.Add(new(eventSymbol.Name, MemberName(eventSymbol), ReadTypeReference(eventSymbol.Type),
							Access(eventSymbol.DeclaredAccessibility), eventSymbol.IsStatic,
							Documentation(eventSymbol, cancellationToken), Attributes(eventSymbol, cancellationToken),
							LocationOf(eventSymbol)));
						break;
					}
				case IMethodSymbol method when method.MethodKind is MethodKind.Ordinary or MethodKind.UserDefinedOperator
					or MethodKind.Conversion or MethodKind.DeclareMethod or MethodKind.StaticConstructor:
					{
						methods.Add(ReadMethod(method, cancellationToken));
						break;
					}
				default:
					{
						break;
					}
			}
		}
		if (type.TypeKind is TypeKind.Class or TypeKind.Struct)
		{
			foreach (IMethodSymbol constructor in type.InstanceConstructors)
			{
				methods.Add(ReadMethod(constructor, cancellationToken));
			}
		}
		if (type.DelegateInvokeMethod is IMethodSymbol invoke)
		{
			methods.Add(ReadMethod(invoke, cancellationToken));
		}

		bool isPartial = type.DeclaringSyntaxReferences.Length > 1
			|| type.DeclaringSyntaxReferences.Any(reference =>
			{
				SyntaxNode syntax = reference.GetSyntax(cancellationToken);
				TypeStatementSyntax? statement = syntax as TypeStatementSyntax
					?? (syntax as TypeBlockSyntax)?.BlockStatement;
				return statement?.Modifiers.Any(SyntaxKind.PartialKeyword) == true;
			});
		CSharpTypeReference? baseType = type.TypeKind == TypeKind.Class && type.BaseType is INamedTypeSymbol parent
			&& parent.SpecialType != SpecialType.System_Object ? ReadTypeReference(parent) : null;

		return new(type.Name, name, Kind(type.TypeKind), Access(type.DeclaredAccessibility),
			IsEffectivelyPublic(type), type.IsStatic || type.TypeKind == TypeKind.Module, type.IsAbstract,
			type.IsSealed, isPartial, baseType, type.Interfaces.Select(item => ReadTypeReference(item)).ToArray(),
			type.TypeParameters.Select(item => item.Name).ToArray(), fields.ToArray(), properties.ToArray(),
			events.ToArray(), methods.ToArray(), type.EnumUnderlyingType is null ? null : ReadTypeReference(type.EnumUnderlyingType),
			values.ToArray(), Documentation(type, cancellationToken), Attributes(type, cancellationToken),
			type.DeclaringSyntaxReferences.Select(reference =>
				VisualBasicFrontend.SourceLocation(reference.GetSyntax(cancellationToken).GetLocation())).ToArray())
		{
			IsRefLike = type.IsRefLikeType
		};
	}

	private static CSharpFieldDeclaration ReadField(IFieldSymbol field, CancellationToken cancellationToken)
	{
		SyntaxNode? declaration = field.DeclaringSyntaxReferences.FirstOrDefault()?.GetSyntax(cancellationToken);
		VariableDeclaratorSyntax? declarator = declaration as VariableDeclaratorSyntax
			?? declaration?.Ancestors().OfType<VariableDeclaratorSyntax>().FirstOrDefault();
		string initializer = declarator?.Initializer?.Value.ToString()
			?? (declarator?.AsClause as AsNewClauseSyntax)?.NewExpression.ToString() ?? "";
		return new(field.Name, MemberName(field), ReadTypeReference(field.Type, Ref(field.RefKind), field),
			Access(field.DeclaredAccessibility), field.IsStatic, field.IsReadOnly, field.IsConst,
			field.HasConstantValue ? Constant(field.ConstantValue) : "", initializer,
			Documentation(field, cancellationToken), Attributes(field, cancellationToken), LocationOf(field))
		{
			IsRequired = field.IsRequired
		};
	}

	private static CSharpPropertyDeclaration ReadProperty(IPropertySymbol property, CancellationToken cancellationToken) =>
		new(property.Name, MemberName(property), ReadTypeReference(property.Type, Ref(property.RefKind), property),
			Access(property.DeclaredAccessibility), property.IsStatic,
			Access(property.GetMethod?.DeclaredAccessibility ?? Accessibility.NotApplicable),
			Access(property.SetMethod?.DeclaredAccessibility ?? Accessibility.NotApplicable),
			property.GetMethod is not null, property.SetMethod is not null, property.SetMethod?.IsInitOnly == true,
			property.IsIndexer || property.Parameters.Length != 0,
			property.Parameters.Select(item => ReadParameter(item, cancellationToken)).ToArray(),
			Documentation(property, cancellationToken), Attributes(property, cancellationToken), LocationOf(property))
		{
			IsRequired = property.IsRequired
		};

	private static CSharpCallableDeclaration ReadMethod(IMethodSymbol method, CancellationToken cancellationToken)
	{
		SyntaxNode? syntax = method.DeclaringSyntaxReferences.FirstOrDefault()?.GetSyntax(cancellationToken);
		MethodBlockBaseSyntax? body = syntax as MethodBlockBaseSyntax ?? syntax?.Parent as MethodBlockBaseSyntax;
		bool constructor = method.MethodKind is MethodKind.Constructor or MethodKind.StaticConstructor;
		string name = constructor ? method.ContainingType.Name : method.Name;
		return new(name, TypeName(method.ContainingType) + "." + name,
			method.MethodKind switch
			{
				MethodKind.Constructor or MethodKind.StaticConstructor => CSharpCallableKind.Constructor,
				MethodKind.UserDefinedOperator => CSharpCallableKind.Operator,
				MethodKind.Conversion => CSharpCallableKind.Conversion,
				_ => CSharpCallableKind.Method
			},
			ReadTypeReference(method.ReturnType, Ref(method.RefKind), method),
			method.Parameters.Select(item => ReadParameter(item, cancellationToken)).ToArray(),
			method.TypeParameters.Select(item => item.Name).ToArray(),
			Access(method.DeclaredAccessibility), method.IsStatic, method.IsAbstract, method.IsVirtual,
			method.IsOverride, method.IsSealed, method.IsExtern || method.MethodKind == MethodKind.DeclareMethod,
			method.IsAsync, body?.Statements.ToFullString() ?? "", Documentation(method, cancellationToken),
			Attributes(method, cancellationToken), LocationOf(method));
	}

	private static CSharpParameterDeclaration ReadParameter(IParameterSymbol parameter, CancellationToken cancellationToken) =>
		new(parameter.Name, ReadTypeReference(parameter.Type, Ref(parameter.RefKind), parameter),
			parameter.HasExplicitDefaultValue,
			parameter.HasExplicitDefaultValue ? Constant(parameter.ExplicitDefaultValue) : "",
			parameter.IsParams, Attributes(parameter, cancellationToken), LocationOf(parameter));

	private static CSharpTypeReference ReadTypeReference(ITypeSymbol type, CSharpRefKind refKind = CSharpRefKind.None,
		ISymbol? source = null)
	{
		IReadOnlyList<CSharpTypeReference> arguments = type switch
		{
			INamedTypeSymbol named => named.TypeArguments.Select(item => ReadTypeReference(item)).ToArray(),
			IArrayTypeSymbol array => [ReadTypeReference(array.ElementType)],
			IPointerTypeSymbol pointer => [ReadTypeReference(pointer.PointedAtType)],
			_ => []
		};
		string name = TypeName(type);
		return new(name, name, Kind(type.TypeKind),
			type.IsReferenceType && type.NullableAnnotation == NullableAnnotation.Annotated
				|| type is INamedTypeSymbol nullable && nullable.OriginalDefinition.SpecialType == SpecialType.System_Nullable_T,
			type is IArrayTypeSymbol arrayType ? arrayType.Rank : 0, refKind, arguments,
			source is null ? CSharpSourceLocation.None : LocationOf(source));
	}

	private static string TypeName(ITypeSymbol type)
	{
		string? primitive = type.SpecialType switch
		{
			SpecialType.System_Void => "void",
			SpecialType.System_Boolean => "bool",
			SpecialType.System_SByte => "sbyte",
			SpecialType.System_Byte => "byte",
			SpecialType.System_Int16 => "short",
			SpecialType.System_UInt16 => "ushort",
			SpecialType.System_Int32 => "int",
			SpecialType.System_UInt32 => "uint",
			SpecialType.System_Int64 => "long",
			SpecialType.System_UInt64 => "ulong",
			SpecialType.System_Single => "float",
			SpecialType.System_Double => "double",
			SpecialType.System_Char => "char",
			SpecialType.System_String => "string",
			SpecialType.System_Decimal => "decimal",
			SpecialType.System_Object => "object",
			_ => null
		};
		if (primitive is not null) return primitive;
		if (type is IArrayTypeSymbol array) return TypeName(array.ElementType) + "[" + new string(',', array.Rank - 1) + "]";
		if (type is IPointerTypeSymbol pointer) return TypeName(pointer.PointedAtType) + "*";
		if (type is not INamedTypeSymbol named) return type.Name;

		string prefix = named.ContainingType is INamedTypeSymbol outer ? TypeName(outer) + "."
			: named.ContainingNamespace is { IsGlobalNamespace: false } ns ? NamespaceName(ns) + "." : "";
		return prefix + named.Name + (named.Arity == 0 ? ""
			: "<" + string.Join(", ", named.TypeArguments.Select(TypeName)) + ">");
	}

	private static string NamespaceName(INamespaceSymbol symbol)
	{
		var segments = new Stack<string>();
		for (INamespaceSymbol current = symbol; !current.IsGlobalNamespace; current = current.ContainingNamespace)
		{
			segments.Push(current.Name);
		}
		return string.Join(".", segments);
	}

	private static CSharpAttribute[] Attributes(ISymbol symbol, CancellationToken cancellationToken) =>
		symbol.GetAttributes().Select(attribute => new CSharpAttribute(
			attribute.AttributeClass is null ? "<unknown>" : TypeName(attribute.AttributeClass),
			attribute.ConstructorArguments.Select(AttributeConstant).ToArray(),
			attribute.NamedArguments.ToDictionary(item => item.Key, item => AttributeConstant(item.Value), StringComparer.Ordinal),
			VisualBasicFrontend.SourceLocation(attribute.ApplicationSyntaxReference?.GetSyntax(cancellationToken).GetLocation())))
			.ToArray();

	private static string AttributeConstant(TypedConstant constant) =>
		constant.IsNull ? "null" : constant.Kind switch
		{
			TypedConstantKind.Array => "[" + string.Join(", ", constant.Values.Select(AttributeConstant)) + "]",
			TypedConstantKind.Type when constant.Value is ITypeSymbol type => TypeName(type),
			_ => Constant(constant.Value)
		};

	private static string Constant(object? value) => value switch
	{
		null => "null",
		bool boolean => boolean ? "true" : "false",
		_ => Convert.ToString(value, CultureInfo.InvariantCulture) ?? ""
	};

	private static string MemberName(ISymbol symbol) => TypeName(symbol.ContainingType) + "." + symbol.Name;

	private static string Documentation(ISymbol symbol, CancellationToken cancellationToken) =>
		symbol.GetDocumentationCommentXml(cancellationToken: cancellationToken) ?? "";

	private static CSharpSourceLocation LocationOf(ISymbol symbol) =>
		VisualBasicFrontend.SourceLocation(symbol.Locations.FirstOrDefault(location => location.IsInSource));

	private static bool IsEffectivelyPublic(INamedTypeSymbol type)
	{
		for (INamedTypeSymbol? current = type; current is not null; current = current.ContainingType)
		{
			if (current.DeclaredAccessibility != Accessibility.Public) return false;
		}
		return true;
	}

	private static CSharpTypeKind Kind(TypeKind kind) => kind switch
	{
		TypeKind.Class or TypeKind.Module => CSharpTypeKind.Class,
		TypeKind.Struct => CSharpTypeKind.Struct,
		TypeKind.Interface => CSharpTypeKind.Interface,
		TypeKind.Enum => CSharpTypeKind.Enum,
		TypeKind.Delegate => CSharpTypeKind.Delegate,
		TypeKind.TypeParameter => CSharpTypeKind.TypeParameter,
		TypeKind.Array => CSharpTypeKind.Array,
		TypeKind.Pointer => CSharpTypeKind.Pointer,
		TypeKind.Dynamic => CSharpTypeKind.Dynamic,
		TypeKind.Error => CSharpTypeKind.Error,
		_ => CSharpTypeKind.Unknown
	};

	private static CSharpAccessibility Access(Accessibility access) => access switch
	{
		Accessibility.Private => CSharpAccessibility.Private,
		Accessibility.ProtectedAndInternal => CSharpAccessibility.ProtectedAndInternal,
		Accessibility.Protected => CSharpAccessibility.Protected,
		Accessibility.Internal => CSharpAccessibility.Internal,
		Accessibility.ProtectedOrInternal => CSharpAccessibility.ProtectedOrInternal,
		Accessibility.Public => CSharpAccessibility.Public,
		_ => CSharpAccessibility.NotApplicable
	};

	private static CSharpRefKind Ref(RefKind kind) => kind switch
	{
		RefKind.Ref => CSharpRefKind.Ref,
		RefKind.Out => CSharpRefKind.Out,
		RefKind.In => CSharpRefKind.In,
		RefKind.RefReadOnlyParameter => CSharpRefKind.RefReadOnly,
		_ => CSharpRefKind.None
	};
}
