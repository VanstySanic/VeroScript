// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.CSharp;
using Microsoft.CodeAnalysis.CSharp.Syntax;
using VeroScript.CSharpBindGen;
using VeroScript.CSharpFrontend;

namespace VeroScript.VisualBasic;

public sealed class VisualBasicBindingOptions
{
	public bool EmitRegistrationSource { get; init; } = true;
	public bool EmitAotBridgeSource { get; init; }
	public bool EmitClassBindings { get; init; }
	public bool RequireBindingAttribute { get; init; }
	public string RegistrationNamespace { get; init; } = "VeroScript.GeneratedBindings";
	public string RegistrationClassName { get; init; } = "VeroScriptVisualBasicBindings";
}

public static class VisualBasicBindings
{
	private const string BindingAttribute = "VeroScript.VeroScriptBindingAttribute";
	private const string IgnoreAttribute = "VeroScript.VeroScriptIgnoreAttribute";

	public static CSharpBindGenResult Generate(VisualBasicAnalysis analysis, VisualBasicBindingOptions? options = null,
		CancellationToken cancellationToken = default)
	{
		ArgumentNullException.ThrowIfNull(analysis);
		options ??= new();
		cancellationToken.ThrowIfCancellationRequested();
		IReadOnlyList<CSharpDiagnostic> sourceDiagnostics = analysis.Declarations.Diagnostics;
		if (!analysis.Declarations.Succeeded) return new("", "", "", sourceDiagnostics);

		CSharpTranslationUnit unit = analysis.Declarations.Unit;
		CSharpTypeDeclaration[] types = unit.Types.Where(type => type.IsEffectivelyPublic
			&& !Ignored(type.Attributes) && (!options.RequireBindingAttribute
				|| type.Attributes.Any(attribute => attribute.TypeName == BindingAttribute)))
			.Select(RemoveIgnoredMembers).ToArray();

		if (options.EmitClassBindings && !options.EmitRegistrationSource)
		{
			return Failed(sourceDiagnostics, "An instance binding overlay requires registration source.", CSharpSourceLocation.None);
		}
		if (options.EmitRegistrationSource && (string.IsNullOrWhiteSpace(options.RegistrationNamespace)
			|| string.IsNullOrWhiteSpace(options.RegistrationClassName)))
		{
			return Failed(sourceDiagnostics, "Generated registration requires a namespace and class name.", CSharpSourceLocation.None);
		}
		string? className = options.RegistrationClassName?.TrimStart('@');
		if (options.EmitRegistrationSource && (className == "Register"
			|| options.EmitClassBindings && (className is "RegisterClasses" or "RegisterCore")))
		{
			return Failed(sourceDiagnostics, $"'{className}' conflicts with a generated registration method.",
				CSharpSourceLocation.None);
		}

		CSharpBindGenResult bindings = CSharpBindGen.CSharpBindGen.GenerateBindings(unit with { Types = types }, new()
		{
			EmitApiReference = false,
			EmitRegistrationSource = options.EmitRegistrationSource,
			EmitAotBridgeSource = options.EmitAotBridgeSource,
			RegistrationNamespace = options.RegistrationNamespace,
			RegistrationClassName = options.RegistrationClassName ?? "",
			IgnoreAttributeName = IgnoreAttribute
		});
		cancellationToken.ThrowIfCancellationRequested();
		IReadOnlyList<CSharpDiagnostic> diagnostics = sourceDiagnostics.Concat(bindings.Diagnostics).ToArray();
		if (!bindings.Succeeded) return bindings with { Diagnostics = diagnostics };

		CompilationUnitSyntax registration = SyntaxFactory.ParseCompilationUnit(bindings.RegistrationSource);
		if (registration.ContainsDiagnostics || SyntaxFactory.ParseCompilationUnit(bindings.AotBridgeSource).ContainsDiagnostics)
		{
			return Failed(diagnostics, "The selected Visual Basic declarations cannot be expressed in the managed binding source.",
				types.FirstOrDefault()?.Declarations.FirstOrDefault() ?? CSharpSourceLocation.None);
		}
		if (!options.EmitClassBindings) return bindings with { Diagnostics = diagnostics };

		string? rewritten = AddClassRegistration(registration, types, cancellationToken);
		return rewritten is null
			? Failed(diagnostics, "The managed registration generator did not emit the expected type registrations.",
				CSharpSourceLocation.None)
			: bindings with { RegistrationSource = rewritten, Diagnostics = diagnostics };
	}

	private static bool Ignored(IReadOnlyList<CSharpAttribute> attributes) =>
		attributes.Any(attribute => attribute.TypeName == IgnoreAttribute);

	private static CSharpTypeDeclaration RemoveIgnoredMembers(CSharpTypeDeclaration type) => type with
	{
		Fields = type.Fields.Where(field => !Ignored(field.Attributes)).ToArray(),
		Properties = type.Properties.Where(property => !Ignored(property.Attributes)).ToArray(),
		Events = type.Events.Where(eventDeclaration => !Ignored(eventDeclaration.Attributes)).ToArray(),
		Callables = type.Callables.Where(callable => !Ignored(callable.Attributes)).ToArray(),
		EnumValues = type.EnumValues.Where(value => !Ignored(value.Attributes)).ToArray()
	};

	private static CSharpBindGenResult Failed(IReadOnlyList<CSharpDiagnostic> diagnostics, string message,
		CSharpSourceLocation location) =>
		new("", "", "", [.. diagnostics, new(CSharpDiagnosticSeverity.Error, "VSVB2001", message, location)]);

	private static string? AddClassRegistration(CompilationUnitSyntax unit, IReadOnlyList<CSharpTypeDeclaration> types,
		CancellationToken cancellationToken)
	{
		if (unit.Members is not [FileScopedNamespaceDeclarationSyntax scope]
			|| scope.Members is not [ClassDeclarationSyntax container]
			|| container.Members.OfType<MethodDeclarationSyntax>()
				.Where(method => method.Identifier.ValueText == "Register").Take(2).ToArray()
				is not [{ Body: BlockSyntax body } register])
		{
			return null;
		}

		Dictionary<string, string> eligible = types.Where(type => type.Kind == CSharpTypeKind.Class && !type.IsStatic)
			.ToDictionary(type => type.QualifiedName.Replace(".", "::", StringComparison.Ordinal),
				type => "global::" + string.Join(".", type.QualifiedName.Split('.').Select(part => "@" + part)),
				StringComparer.Ordinal);
		var captures = new List<StatementSyntax>(eligible.Count);
		foreach (VariableDeclaratorSyntax local in body.Statements.OfType<LocalDeclarationStatementSyntax>()
			.SelectMany(statement => statement.Declaration.Variables))
		{
			cancellationToken.ThrowIfCancellationRequested();
			if (local.Initializer?.Value is not InvocationExpressionSyntax
				{
					Expression: MemberAccessExpressionSyntax { Name.Identifier.ValueText: "RegisterHostType" }
				} call || call.ArgumentList.Arguments is not [{ Expression: ObjectCreationExpressionSyntax definition }])
			{
				continue;
			}
			var name = definition.Initializer?.Expressions.OfType<AssignmentExpressionSyntax>()
				.FirstOrDefault(entry => entry.Left is IdentifierNameSyntax { Identifier.ValueText: "Name" })
				?.Right as LiteralExpressionSyntax;
			if (name is not null && eligible.Remove(name.Token.ValueText, out string? managedType))
			{
				captures.Add(SyntaxFactory.ParseStatement(
					$"classes?.Add(new(typeof({managedType}), {name.Token.Text}, {local.Identifier.Text}));"));
			}
		}
		if (eligible.Count != 0 || captures.Any(capture => capture.ContainsDiagnostics)) return null;

		const string EntryType = "global::VeroScript.VisualBasic.VisualBasicClassBindings";
		const string ListType = "global::System.Collections.Generic.List<global::VeroScript.VisualBasic.VisualBasicClassRegistration>";
		var addedParameter = SyntaxFactory.ParseParameterList($"({ListType}? classes)").Parameters[0];
		var core = register.WithIdentifier(SyntaxFactory.Identifier("RegisterCore"))
			.WithModifiers(SyntaxFactory.TokenList(SyntaxFactory.Token(SyntaxKind.PrivateKeyword),
				SyntaxFactory.Token(SyntaxKind.StaticKeyword)))
			.AddParameterListParameters(addedParameter)
			.WithBody(body.AddStatements(captures.ToArray()));
		MemberDeclarationSyntax original = SyntaxFactory.ParseMemberDeclaration(
			"public static void Register(global::VeroScript.VeroScriptSession session) => RegisterCore(session, null);")!;
		MemberDeclarationSyntax captureMethod = SyntaxFactory.ParseMemberDeclaration($$"""
			public static {{EntryType}} RegisterClasses(global::VeroScript.VeroScriptSession session)
			{
				var classes = new {{ListType}}();
				RegisterCore(session, classes);
				return new(session, classes);
			}
			""")!;

		var enriched = container.ReplaceNode(register, core).AddMembers(original, captureMethod);
		return unit.ReplaceNode(container, enriched).NormalizeWhitespace("\t", "\n").ToFullString() + "\n";
	}
}
