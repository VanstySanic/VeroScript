// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

using System.Text.Json;
using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.VisualBasic;
using VeroScript.CSharpFrontend;
using VeroScript.VisualBasic;

return await Tool.RunAsync(args);

internal static class Tool
{
	private static readonly JsonSerializerOptions JsonOptions = new()
	{
		WriteIndented = true,
		PropertyNamingPolicy = JsonNamingPolicy.CamelCase
	};

	internal static async Task<int> RunAsync(string[] arguments)
	{
		using var cancellation = new CancellationTokenSource();
		ConsoleCancelEventHandler cancel = (_, args) =>
		{
			args.Cancel = true;
			cancellation.Cancel();
		};
		Console.CancelKeyPress += cancel;
		try
		{
			return await ExecuteAsync(arguments, cancellation.Token).ConfigureAwait(false);
		}
		catch (OperationCanceledException)
		{
			Console.Error.WriteLine("Cancelled.");
			return 130;
		}
		catch (Exception error) when (error is ArgumentException or IOException or InvalidOperationException
			or TimeoutException or UnauthorizedAccessException or System.ComponentModel.Win32Exception)
		{
			Console.Error.WriteLine(error.Message);
			return 2;
		}
		finally
		{
			Console.CancelKeyPress -= cancel;
		}
	}

	private static async Task<int> ExecuteAsync(string[] arguments, CancellationToken cancellationToken)
	{
		switch (arguments)
		{
			case ["--version"]:
				{
					Console.WriteLine(typeof(Tool).Assembly.GetName().Version!.ToString(3));
					return 0;
				}
			case [] or ["--help"] or ["-h"]:
				{
					Console.WriteLine("""
					vs-vb analyze [--root-namespace name] [--reference file] source.vb [...]
					vs-vb bind --out new-directory [--require-binding-attribute] [--class-bindings] [--aot-bridge] source.vb [...]
					vs-vb transpile --out new-directory [--entry qualified-type] [--no-check-overflow] source.vb [...]
					vs-vb aot --runtime executable --out new-directory [--name name] [--target-framework framework] source.vs

					AOT defaults to net8.0. Use --target-framework for a framework that can reference all --host-project inputs.
					""");
					return 0;
				}
			default:
				{
					break;
				}
		}

		string command = arguments[0];
		if (command is not ("analyze" or "bind" or "transpile" or "aot"))
		{
			throw new ArgumentException($"Unknown command '{command}'.");
		}

		Arguments options = Arguments.Parse(command, arguments.AsSpan(1));
		if (command == "aot")
		{
			if (options.Files.Count != 1)
			{
				throw new ArgumentException("AOT requires exactly one .vs input.");
			}
			VisualBasicAotProject project = await VisualBasicAot.GenerateAsync(new()
			{
				RuntimeExecutable = options.Required("--runtime"),
				SourcePath = options.Files[0],
				OutputDirectory = options.Required("--out"),
				AssemblyName = options.Value("--name") ?? "Script",
				TargetFramework = options.Value("--target-framework") ?? "net8.0",
				ImportPaths = options.Values("--import-path"),
				StandardLibraryPaths = options.Values("--stdlib-path"),
				BindingCatalogs = options.Values("--binding-catalog"),
				BridgeSources = options.Values("--bridge"),
				HostProjects = options.Values("--host-project"),
				Defines = options.Values("--define")
			}, cancellationToken).ConfigureAwait(false);
			Console.WriteLine(JsonSerializer.Serialize(project, JsonOptions));
			return 0;
		}

		if (options.Files.Count == 0)
		{
			throw new ArgumentException("At least one .vb input is required.");
		}
		VisualBasicAnalysis analysis = VisualBasicFrontend.AnalyzeFiles(options.Files, new()
		{
			RootNamespace = options.Value("--root-namespace") ?? "",
			ReferencePaths = options.Values("--reference"),
			GlobalImports = new VisualBasicAnalysisOptions().GlobalImports.Concat(options.Values("--global-import")).ToArray(),
			PreprocessorSymbols = ParseConstants(options.Values("--define")),
			CheckOverflow = !options.Enabled("--no-check-overflow")
		}, cancellationToken);
		if (command == "analyze")
		{
			Console.WriteLine(JsonSerializer.Serialize(analysis.Declarations, JsonOptions));
			return analysis.Declarations.Succeeded ? 0 : 1;
		}

		string output = options.Required("--out");
		var files = new Dictionary<string, string>(StringComparer.Ordinal);
		if (command == "bind")
		{
			var binding = VisualBasicBindings.Generate(analysis, new()
			{
				EmitRegistrationSource = !options.Enabled("--catalog-only"),
				EmitAotBridgeSource = options.Enabled("--aot-bridge"),
				EmitClassBindings = options.Enabled("--class-bindings"),
				RequireBindingAttribute = options.Enabled("--require-binding-attribute")
			}, cancellationToken);
			WriteDiagnostics(binding.Diagnostics);
			if (!binding.Succeeded) return 1;
			files.Add("bindings.json", binding.CatalogJson);
			if (binding.RegistrationSource.Length != 0)
			{
				files.Add("Bindings.g.cs", binding.RegistrationSource);
			}
			if (binding.AotBridgeSource.Length != 0)
			{
				files.Add("Bindings.Aot.g.cs", binding.AotBridgeSource);
			}
		}
		else
		{
			VisualBasicTranspileResult script = VisualBasicTranspiler.Translate(analysis,
				options.Value("--entry"), cancellationToken);
			WriteDiagnostics(script.Diagnostics);
			if (!script.Succeeded) return 1;
			files.Add("program.vs", script.Source);
			files.Add("program.vs.map.json", script.GetSourceMapJson());
		}
		WriteOutput(output, files, cancellationToken);
		return 0;
	}

	private static void WriteDiagnostics(IReadOnlyList<CSharpDiagnostic> diagnostics)
	{
		foreach (CSharpDiagnostic diagnostic in diagnostics)
		{
			Console.Error.WriteLine($"{diagnostic.Location.File}({diagnostic.Location.Line},{diagnostic.Location.Column}): "
				+ $"{diagnostic.Severity.ToString().ToLowerInvariant()} {diagnostic.Code}: {diagnostic.Message}");
		}
	}

	private static void WriteOutput(string output, IReadOnlyDictionary<string, string> files, CancellationToken cancellationToken)
	{
		output = Path.TrimEndingDirectorySeparator(Path.GetFullPath(output));
		if (Directory.Exists(output) || File.Exists(output))
		{
			throw new IOException($"Output already exists: '{output}'.");
		}
		string parent = Path.GetDirectoryName(output) ?? throw new IOException("Output requires a parent directory.");
		string staging = Path.Combine(parent, ".vs-vb-" + Guid.NewGuid().ToString("N"));
		cancellationToken.ThrowIfCancellationRequested();
		Directory.CreateDirectory(staging);
		try
		{
			foreach ((string name, string text) in files)
			{
				cancellationToken.ThrowIfCancellationRequested();
				File.WriteAllText(Path.Combine(staging, name), text);
			}
			cancellationToken.ThrowIfCancellationRequested();
			Directory.Move(staging, output);
		}
		finally
		{
			if (Directory.Exists(staging))
			{
				Directory.Delete(staging, recursive: true);
			}
		}
	}

	private static IReadOnlyDictionary<string, object> ParseConstants(IReadOnlyList<string> definitions)
	{
		var values = VisualBasicCommandLineParser.ParseConditionalCompilationSymbols(string.Join(",", definitions), out var diagnostics);
		var errors = diagnostics.Where(diagnostic => diagnostic.Severity == DiagnosticSeverity.Error).ToArray();
		if (errors.Length != 0)
		{
			throw new ArgumentException(string.Join(Environment.NewLine, errors.Select(error => error.ToString())));
		}
		return values;
	}

	private sealed class Arguments
	{
		private readonly Dictionary<string, List<string>> values = new(StringComparer.Ordinal);
		internal List<string> Files { get; } = [];

		internal string Required(string option) => Value(option)
			?? throw new ArgumentException($"Missing {option}.");
		internal string? Value(string option) => values.TryGetValue(option, out List<string>? list) ? list[0] : null;
		internal IReadOnlyList<string> Values(string option) => values.TryGetValue(option, out List<string>? list) ? list : [];
		internal bool Enabled(string option) => values.ContainsKey(option);

		internal static Arguments Parse(string command, ReadOnlySpan<string> input)
		{
			var options = new Arguments();
			bool readOptions = true;
			for (int index = 0; index < input.Length; ++index)
			{
				string item = input[index];
				if (readOptions && item == "--")
				{
					readOptions = false;
					continue;
				}
				if (!readOptions || !item.StartsWith("-", StringComparison.Ordinal))
				{
					options.Files.Add(item);
					continue;
				}

				bool flag = item switch
				{
					"--catalog-only" or "--aot-bridge" or "--class-bindings" or "--require-binding-attribute" => command == "bind",
					"--no-check-overflow" => command != "aot",
					_ => false
				};
				bool repeatable = item switch
				{
					"--define" => true,
					"--reference" or "--global-import" => command != "aot",
					"--import-path" or "--stdlib-path" or "--binding-catalog" or "--bridge" or "--host-project" => command == "aot",
					_ => false
				};
				bool single = item switch
				{
					"--out" => command != "analyze",
					"--root-namespace" => command != "aot",
					"--entry" => command == "transpile",
					"--runtime" or "--name" or "--target-framework" => command == "aot",
					_ => false
				};
				if (!flag && !repeatable && !single)
				{
					throw new ArgumentException($"Unknown {command} option '{item}'.");
				}
				if (!options.values.TryGetValue(item, out List<string>? list))
				{
					list = [];
					options.values.Add(item, list);
				}
				else if (!repeatable)
				{
					throw new ArgumentException($"Duplicate option '{item}'.");
				}

				if (flag)
				{
					list.Add("");
				}
				else if (++index >= input.Length || input[index].StartsWith("--", StringComparison.Ordinal))
				{
					throw new ArgumentException($"Missing value for '{item}'.");
				}
				else
				{
					list.Add(input[index]);
				}
			}
			return options;
		}
	}
}
