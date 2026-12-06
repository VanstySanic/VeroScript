// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

using System.Diagnostics;
using System.Globalization;
using System.Text.RegularExpressions;
using System.Xml.Linq;
using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.CSharp;
using Microsoft.CodeAnalysis.CSharp.Syntax;

namespace VeroScript.VisualBasic;

public sealed class VisualBasicAotOptions
{
	public required string RuntimeExecutable { get; init; }
	public required string SourcePath { get; init; }
	public required string OutputDirectory { get; init; }
	public string AssemblyName { get; init; } = "Script";
	public string TargetFramework { get; init; } = "net8.0";
	public IReadOnlyList<string> ImportPaths { get; init; } = [];
	public IReadOnlyList<string> StandardLibraryPaths { get; init; } = [];
	public IReadOnlyList<string> BindingCatalogs { get; init; } = [];
	public IReadOnlyList<string> BridgeSources { get; init; } = [];
	public IReadOnlyList<string> HostProjects { get; init; } = [];
	public IReadOnlyList<string> Defines { get; init; } = [];
	public TimeSpan Timeout { get; init; } = TimeSpan.FromMinutes(2);
}

public sealed record VisualBasicAotProject(string ProjectPath, string EntryTypeName);

public static class VisualBasicAot
{
	public static async Task<VisualBasicAotProject> GenerateAsync(VisualBasicAotOptions options,
		CancellationToken cancellationToken = default)
	{
		ArgumentNullException.ThrowIfNull(options);
		ArgumentException.ThrowIfNullOrWhiteSpace(options.RuntimeExecutable);
		ArgumentException.ThrowIfNullOrWhiteSpace(options.SourcePath);
		ArgumentException.ThrowIfNullOrWhiteSpace(options.OutputDirectory);
		ArgumentException.ThrowIfNullOrWhiteSpace(options.AssemblyName);
		ArgumentException.ThrowIfNullOrWhiteSpace(options.TargetFramework);
		ArgumentOutOfRangeException.ThrowIfLessThanOrEqual(options.Timeout, TimeSpan.Zero);
		if (!Regex.IsMatch(options.AssemblyName, @"\A[A-Za-z_][A-Za-z0-9_]*\z", RegexOptions.CultureInvariant))
		{
			throw new ArgumentException("AssemblyName must be a portable identifier.", nameof(options));
		}
		if (!Regex.IsMatch(options.TargetFramework, @"\Anet(?:[89]|[1-9][0-9]+)\.[0-9]+(?:-[a-z]+(?:[0-9]+(?:\.[0-9]+)*)?)?\z",
			RegexOptions.CultureInvariant | RegexOptions.IgnoreCase))
		{
			throw new ArgumentException("TargetFramework must be a single .NET 8.0 or later target framework, such as net9.0.",
				nameof(options.TargetFramework));
		}
		string workingDirectory = Directory.GetCurrentDirectory();
		string source = Path.GetFullPath(options.SourcePath, workingDirectory);
		string executable = Path.GetFullPath(options.RuntimeExecutable, workingDirectory);
		string output = Path.TrimEndingDirectorySeparator(Path.GetFullPath(options.OutputDirectory, workingDirectory));
		if (!File.Exists(source))
		{
			throw new FileNotFoundException("VeroScript source not found.", source);
		}
		if (!File.Exists(executable))
		{
			throw new FileNotFoundException("VeroScript runtime not found.", executable);
		}
		if (File.Exists(output) || Directory.Exists(output))
		{
			throw new IOException($"AOT output already exists: '{output}'.");
		}
		string parent = Path.GetDirectoryName(output) ?? throw new IOException("AOT output requires a parent directory.");
		cancellationToken.ThrowIfCancellationRequested();
		string staging = Path.Combine(parent, ".vs-vb-aot-" + Guid.NewGuid().ToString("N"));
		using var deadline = CancellationTokenSource.CreateLinkedTokenSource(cancellationToken);
		deadline.CancelAfter(options.Timeout);

		string entry = options.AssemblyName + "Entry";
		string projectFile = "VeroScript." + options.AssemblyName + ".csproj";
		Directory.CreateDirectory(staging);
		try
		{
			await EmitProgramAsync(executable, source, staging, workingDirectory, options, deadline.Token).ConfigureAwait(false);
			await File.WriteAllTextAsync(Path.Combine(staging, "Entry.g.cs"), EntrySource(entry), deadline.Token)
				.ConfigureAwait(false);
			string project = await WriteProjectAsync(staging, output, workingDirectory, options, deadline.Token).ConfigureAwait(false);
			await File.WriteAllTextAsync(Path.Combine(staging, projectFile), project, deadline.Token)
				.ConfigureAwait(false);
			deadline.Token.ThrowIfCancellationRequested();
			Directory.Move(staging, output);
			return new(Path.Combine(output, projectFile), "VeroScript.Generated." + entry);
		}
		catch (OperationCanceledException) when (!cancellationToken.IsCancellationRequested)
		{
			throw new TimeoutException($"VeroScript AOT generation exceeded {options.Timeout}.");
		}
		finally
		{
			if (Directory.Exists(staging))
			{
				Directory.Delete(staging, recursive: true);
			}
		}
	}

	private static async Task EmitProgramAsync(string executable, string source, string staging, string workingDirectory,
		VisualBasicAotOptions options, CancellationToken cancellationToken)
	{
		string generated = Path.Combine(staging, "Program.g.cs");
		var start = new ProcessStartInfo(executable)
		{
			UseShellExecute = false,
			RedirectStandardOutput = true,
			RedirectStandardError = true,
			CreateNoWindow = true,
			WorkingDirectory = Path.GetDirectoryName(source)!
		};
		start.ArgumentList.Add("aot");
		start.ArgumentList.Add("--target=csharp");
		AddValues("--stdlib-path", options.StandardLibraryPaths, paths: true);
		AddValues("--import-path", options.ImportPaths, paths: true);
		AddValues("--binding-catalog", options.BindingCatalogs, paths: true);
		AddValues("--define", options.Defines, paths: false);
		start.ArgumentList.Add("-o");
		start.ArgumentList.Add(generated);
		start.ArgumentList.Add(source);

		cancellationToken.ThrowIfCancellationRequested();
		using Process process = Process.Start(start) ?? throw new IOException("Could not start VeroScript AOT generation.");
		Task<string> stdout = process.StandardOutput.ReadToEndAsync(cancellationToken);
		Task<string> stderr = process.StandardError.ReadToEndAsync(cancellationToken);
		try
		{
			await process.WaitForExitAsync(cancellationToken).ConfigureAwait(false);
			await Task.WhenAll(stdout, stderr).ConfigureAwait(false);
		}
		catch (OperationCanceledException)
		{
			try
			{
				if (!process.HasExited)
				{
					process.Kill(entireProcessTree: true);
				}
			}
			catch (InvalidOperationException) when (process.HasExited)
			{
			}
			await process.WaitForExitAsync().ConfigureAwait(false);
			throw;
		}

		if (process.ExitCode != 0 || !File.Exists(generated) || new FileInfo(generated).Length == 0)
		{
			throw new InvalidOperationException(
				$"VeroScript AOT generation failed (exit {process.ExitCode}).{Environment.NewLine}{await stderr}{await stdout}");
		}

		await UseHostConsoleEncodingAsync(generated, cancellationToken).ConfigureAwait(false);

		void AddValues(string flag, IReadOnlyList<string> values, bool paths)
		{
			foreach (string value in values)
			{
				start.ArgumentList.Add(flag);
				start.ArgumentList.Add(paths ? Path.GetFullPath(value, workingDirectory) : value);
			}
		}
	}

	private static async Task UseHostConsoleEncodingAsync(string path, CancellationToken cancellationToken)
	{
		string source = await File.ReadAllTextAsync(path, cancellationToken).ConfigureAwait(false);
		var root = CSharpSyntaxTree.ParseText(source, path: path, cancellationToken: cancellationToken)
			.GetCompilationUnitRoot(cancellationToken);
		var body = root.Members.OfType<ClassDeclarationSyntax>()
			.SingleOrDefault(type => type.Identifier.ValueText == "VeroScriptGeneratedProgram")?
			.Members.OfType<MethodDeclarationSyntax>()
			.SingleOrDefault(method => method.Identifier.ValueText == "Main" && method.Modifiers.Any(SyntaxKind.StaticKeyword))?.Body
			?? throw new InvalidOperationException("The VeroScript AOT output has no supported entry point.");

		// The standalone entry sets the process console encoding. The library entry uses its host's encoding.
		var input = SyntaxFactory.ParseStatement("Console.InputEncoding = Encoding.UTF8;");
		var output = SyntaxFactory.ParseStatement("Console.OutputEncoding = new UTF8Encoding(false);");
		var settings = body.Statements.Where(statement =>
			SyntaxFactory.AreEquivalent(statement, input) || SyntaxFactory.AreEquivalent(statement, output)).ToArray();
		if (settings.Length == 0) return;
		var hosted = root.RemoveNodes(settings, SyntaxRemoveOptions.KeepExteriorTrivia)!;
		await File.WriteAllTextAsync(path, hosted.ToFullString(), cancellationToken).ConfigureAwait(false);
	}

	private static string EntrySource(string name) => $$"""
		// <auto-generated/>
		#nullable enable
		using System;
		using System.Globalization;

		namespace VeroScript.Generated;

		public static class {{name}}
		{
			private static readonly object Gate = new();
			private static bool Running;

			public static int Run(params string[] args)
			{
				ArgumentNullException.ThrowIfNull(args);
				lock (Gate)
				{
					if (Running) throw new InvalidOperationException("The generated script is already running.");
					var culture = CultureInfo.CurrentCulture;
					var uiCulture = CultureInfo.CurrentUICulture;
					Running = true;
					try
					{
						return global::VeroScriptGeneratedProgram.Main(args);
					}
					finally
					{
						Running = false;
						CultureInfo.CurrentCulture = culture;
						CultureInfo.CurrentUICulture = uiCulture;
					}
				}
			}
		}
		""";

	private static async Task<string> WriteProjectAsync(string staging, string output, string workingDirectory,
		VisualBasicAotOptions options, CancellationToken cancellationToken)
	{
		var files = new XElement("ItemGroup",
			new XElement("Compile", new XAttribute("Include", "Program.g.cs;Entry.g.cs")));
		for (int index = 0; index < options.BridgeSources.Count; ++index)
		{
			string source = Path.GetFullPath(options.BridgeSources[index], workingDirectory);
			string name = "BindingBridge" + index.ToString(CultureInfo.InvariantCulture) + ".g.cs";
			string code = await File.ReadAllTextAsync(source, cancellationToken).ConfigureAwait(false);
			await File.WriteAllTextAsync(Path.Combine(staging, name), code, cancellationToken).ConfigureAwait(false);
			files.Add(new XElement("Compile", new XAttribute("Include", name)));
		}
		foreach (string project in options.HostProjects)
		{
			cancellationToken.ThrowIfCancellationRequested();
			string path = Path.GetFullPath(project, workingDirectory);
			if (!File.Exists(path))
			{
				throw new FileNotFoundException("Managed host project not found.", path);
			}
			string reference = Path.GetRelativePath(output, path);
			files.Add(new XElement("ProjectReference", new XAttribute("Include", EscapeMSBuild(reference))));
		}

		var result = new XElement("Project", new XAttribute("Sdk", "Microsoft.NET.Sdk"),
			new XElement("PropertyGroup",
				new XElement("TargetFramework", options.TargetFramework),
				new XElement("Version", typeof(VisualBasicAot).Assembly.GetName().Version!.ToString(3)),
				new XElement("Nullable", "enable"),
				new XElement("Deterministic", "true"),
				new XElement("IsAotCompatible", "true"),
				new XElement("EnableDefaultCompileItems", "false")),
			files);
		return result + Environment.NewLine;
	}

	private static string EscapeMSBuild(string value) =>
		Regex.Replace(value, @"[%$@';?*()]", match =>
			"%" + ((int)match.Value[0]).ToString("X2", CultureInfo.InvariantCulture));
}
