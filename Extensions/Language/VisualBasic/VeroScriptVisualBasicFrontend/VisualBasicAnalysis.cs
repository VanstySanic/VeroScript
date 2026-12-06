// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

using System.Collections.Immutable;
using System.Globalization;
using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.Text;
using Microsoft.CodeAnalysis.VisualBasic;
using VeroScript.CSharpFrontend;

namespace VeroScript.VisualBasic;

public sealed record VisualBasicSource(string Path, string Text);

public sealed class VisualBasicAnalysisOptions
{
	public string RootNamespace { get; init; } = "";
	public LanguageVersion LanguageVersion { get; init; } = LanguageVersion.Latest;
	public OptionStrict OptionStrict { get; init; } = OptionStrict.On;
	public bool OptionExplicit { get; init; } = true;
	public bool OptionInfer { get; init; } = true;
	public bool OptionCompareText { get; init; }
	public bool CheckOverflow { get; init; } = true;
	public bool TreatWarningsAsErrors { get; init; }
	public IReadOnlyList<string> GlobalImports { get; init; } =
		["Microsoft.VisualBasic", "System", "System.Collections", "System.Collections.Generic",
			"System.Diagnostics", "System.Linq", "System.Xml.Linq", "System.Threading.Tasks"];
	public IReadOnlyList<string> ReferencePaths { get; init; } = [];
	public IReadOnlyDictionary<string, object> PreprocessorSymbols { get; init; } =
		ImmutableDictionary<string, object>.Empty;
}

public sealed class VisualBasicAnalysis
{
	internal VisualBasicAnalysis(VisualBasicCompilation compilation, CSharpParseResult declarations)
	{
		Compilation = compilation;
		Declarations = declarations;
	}

	public VisualBasicCompilation Compilation { get; }
	public CSharpParseResult Declarations { get; }
}

public static class VisualBasicFrontend
{
	private static StringComparer PathComparer => OperatingSystem.IsWindows()
		? StringComparer.OrdinalIgnoreCase : StringComparer.Ordinal;

	public static VisualBasicAnalysis AnalyzeFiles(IReadOnlyList<string> paths,
		VisualBasicAnalysisOptions? options = null, CancellationToken cancellationToken = default)
	{
		ArgumentNullException.ThrowIfNull(paths);
		var sources = new List<VisualBasicSource>(paths.Count);
		foreach (string path in paths)
		{
			cancellationToken.ThrowIfCancellationRequested();
			ArgumentException.ThrowIfNullOrWhiteSpace(path);
			string fullPath = Path.GetFullPath(path);
			sources.Add(new(fullPath, File.ReadAllText(fullPath)));
		}
		return Analyze(sources, options, cancellationToken);
	}

	public static VisualBasicAnalysis Analyze(IReadOnlyList<VisualBasicSource> sources,
		VisualBasicAnalysisOptions? options = null, CancellationToken cancellationToken = default)
	{
		ArgumentNullException.ThrowIfNull(sources);
		options ??= new();
		var diagnostics = new List<CSharpDiagnostic>();
		var trees = new List<SyntaxTree>(sources.Count);
		var paths = new HashSet<string>(PathComparer);
		var parseOptions = new VisualBasicParseOptions(options.LanguageVersion,
			DocumentationMode.Parse, preprocessorSymbols: options.PreprocessorSymbols);
		foreach (VisualBasicSource source in sources)
		{
			cancellationToken.ThrowIfCancellationRequested();
			ArgumentNullException.ThrowIfNull(source);
			ArgumentException.ThrowIfNullOrWhiteSpace(source.Path);
			string identity = source.Path.StartsWith('<') && source.Path.EndsWith('>')
				? source.Path : Path.GetFullPath(source.Path);
			if (!paths.Add(identity))
			{
				diagnostics.Add(new(CSharpDiagnosticSeverity.Error, "VSVB1001",
					$"Duplicate Visual Basic source path '{source.Path}'.", CSharpSourceLocation.None));
				continue;
			}
			trees.Add(VisualBasicSyntaxTree.ParseText(SourceText.From(source.Text),
				parseOptions, source.Path, cancellationToken));
		}

		var compilationOptions = new VisualBasicCompilationOptions(OutputKind.DynamicallyLinkedLibrary,
			rootNamespace: options.RootNamespace, globalImports: GlobalImport.Parse(options.GlobalImports),
			optionStrict: options.OptionStrict, optionInfer: options.OptionInfer,
			optionExplicit: options.OptionExplicit, optionCompareText: options.OptionCompareText,
			checkOverflow: options.CheckOverflow, deterministic: true,
			generalDiagnosticOption: options.TreatWarningsAsErrors ? ReportDiagnostic.Error : ReportDiagnostic.Default);

		var compilation = VisualBasicCompilation.Create("VeroScript.VisualBasic.Analysis", trees,
			CreateReferences(options, diagnostics, cancellationToken), compilationOptions);
		return AnalyzeCompilation(compilation, diagnostics, cancellationToken);
	}

	public static VisualBasicAnalysis AnalyzeCompilation(VisualBasicCompilation compilation, CancellationToken cancellationToken = default)
	{
		ArgumentNullException.ThrowIfNull(compilation);
		return AnalyzeCompilation(compilation, [], cancellationToken);
	}

	private static VisualBasicAnalysis AnalyzeCompilation(VisualBasicCompilation compilation,
		List<CSharpDiagnostic> diagnostics, CancellationToken cancellationToken)
	{
		cancellationToken.ThrowIfCancellationRequested();
		diagnostics.AddRange(compilation.GetDiagnostics(cancellationToken)
			.Where(diagnostic => diagnostic.Severity != DiagnosticSeverity.Hidden)
			.Select(ToDiagnostic));

		var unit = new CSharpTranslationUnit(compilation.SyntaxTrees.Select(tree => tree.FilePath).ToArray(),
			VisualBasicDeclarations.Read(compilation, cancellationToken));
		return new(compilation, new(unit, diagnostics.ToArray()));
	}

	private static ImmutableArray<MetadataReference> CreateReferences(VisualBasicAnalysisOptions options,
		List<CSharpDiagnostic> diagnostics, CancellationToken cancellationToken)
	{
		var paths = new HashSet<string>(PathComparer);
		if (AppContext.GetData("TRUSTED_PLATFORM_ASSEMBLIES") is string platformAssemblies)
		{
			paths.UnionWith(platformAssemblies.Split(Path.PathSeparator, StringSplitOptions.RemoveEmptyEntries));
		}
		paths.UnionWith(options.ReferencePaths.Select(Path.GetFullPath));

		var references = ImmutableArray.CreateBuilder<MetadataReference>(paths.Count);
		foreach (string path in paths.Order(PathComparer))
		{
			cancellationToken.ThrowIfCancellationRequested();
			try
			{
				references.Add(MetadataReference.CreateFromFile(path));
			}
			catch (Exception exception) when (exception is IOException or UnauthorizedAccessException or BadImageFormatException)
			{
				diagnostics.Add(new(CSharpDiagnosticSeverity.Error, "VSVB1002",
					$"Cannot load metadata reference '{path}': {exception.Message}", CSharpSourceLocation.None));
			}
		}
		return references.ToImmutable();
	}

	private static CSharpDiagnostic ToDiagnostic(Diagnostic diagnostic) =>
		new(diagnostic.Severity switch
		{
			DiagnosticSeverity.Error => CSharpDiagnosticSeverity.Error,
			DiagnosticSeverity.Warning => CSharpDiagnosticSeverity.Warning,
			_ => CSharpDiagnosticSeverity.Info
		}, diagnostic.Id, diagnostic.GetMessage(CultureInfo.InvariantCulture), SourceLocation(diagnostic.Location));

	internal static CSharpSourceLocation SourceLocation(Location? location)
	{
		if (location is null || !location.IsInSource) return CSharpSourceLocation.None;
		FileLinePositionSpan span = location.GetLineSpan();
		return new(span.Path, span.StartLinePosition.Line + 1, span.StartLinePosition.Character + 1,
			location.SourceSpan.Start, location.SourceSpan.Length);
	}
}
