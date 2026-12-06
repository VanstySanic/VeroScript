// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

using System.Diagnostics;
using System.Globalization;
using System.Reflection;
using System.Runtime.Loader;
using System.Text;
using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.CSharp;
using VeroScript;
using VeroScript.CSharpFrontend;
using VeroScript.VisualBasic;

if (args.Length is < 4 or > 5)
{
	throw new ArgumentException("Expected CLI, VM backend (file or auto), standard library, scratch directory, and optional JIT backend.");
}

string runtime = Path.GetFullPath(args[0]);
string vm = args[1] == "auto" ? args[1] : Path.GetFullPath(args[1]);
string stdlib = Path.GetFullPath(args[2]);
string scratch = Path.GetFullPath(args[3]);
string? jit = args.Length == 5 ? Path.GetFullPath(args[4]) : null;
Directory.CreateDirectory(scratch);
string fixtures = Path.Combine(AppContext.BaseDirectory, "Fixtures");
const string RootNamespace = "Game";

VerifyBindings();
VerifyTranspilation();
VerifyClassTranspilation();
VerifyFailures();
Console.WriteLine("Visual Basic tooling contracts passed.");

void VerifyBindings()
{
	VisualBasicAnalysis analysis = VisualBasicFrontend.AnalyzeFiles(
		[Path.Combine(fixtures, "BindGen", "Counter.vb"), Path.Combine(fixtures, "BindGen", "Counter.Partial.vb")],
		new()
		{
			RootNamespace = RootNamespace,
			ReferencePaths = [typeof(VeroScriptBindingAttribute).Assembly.Location]
		});
	Require(analysis.Declarations.Succeeded, Diagnostics(analysis.Declarations.Diagnostics));
	CSharpTypeDeclaration counter = analysis.Declarations.Unit.Types.Single(type => type.QualifiedName == "Game.Host.Counter");
	Require(counter.IsPartial && counter.Declarations.Count == 2 && counter.Callables.Any(method =>
		method.Name == "Touch" && method.Parameters[0].Type.RefKind == CSharpRefKind.Ref), "partial types and ByRef metadata");
	CSharpTypeDeclaration mode = analysis.Declarations.Unit.Types.Single(type => type.Name == "Mode");
	Require(mode.EnumUnderlyingType?.DisplayName == "short"
		&& mode.EnumValues.First().Attributes.Any(attribute => attribute.TypeName == "System.ObsoleteAttribute"),
		"enum underlying type and member attributes");

	// Use a separate bridge case for AOT because the dependency emitter currently fixes
	// the CLR bridge surface and may diagnose unsupported declarations.
	var generated = VisualBasicBindings.Generate(analysis, new() { RequireBindingAttribute = true, EmitClassBindings = true });
	Require(generated.Succeeded && generated.ApiReference.Length == 0
		&& !generated.CatalogJson.Contains("InternalValue", StringComparison.Ordinal), Diagnostics(generated.Diagnostics));
	string catalog = Path.Combine(scratch, "vb-host-catalog.json");
	File.WriteAllText(catalog, generated.CatalogJson);
	CommandResult validation = RunNative("bindings", "validate", catalog);
	Require(validation.ExitCode == 0, validation.StandardError);

	byte[] image = Emit(analysis.Compilation.WithAssemblyName("VisualBasicBindingFixture"));
	using var assemblyStream = new MemoryStream(image);
	Assembly managed = AssemblyLoadContext.Default.LoadFromStream(assemblyStream);
	byte[] registrationImage = Emit(CSharpCompilation.Create("VisualBasicBindingRegistration",
		[CSharpSyntaxTree.ParseText(generated.RegistrationSource)],
		analysis.Compilation.References.Append(MetadataReference.CreateFromImage(image)),
		new CSharpCompilationOptions(OutputKind.DynamicallyLinkedLibrary)));
	using var registrationStream = new MemoryStream(registrationImage);
	Assembly registration = AssemblyLoadContext.Default.LoadFromStream(registrationStream);
	MethodInfo register = registration.GetType("VeroScript.GeneratedBindings.VeroScriptVisualBasicBindings", throwOnError: true)!
		.GetMethod("RegisterClasses")!;
	Type managedCounter = managed.GetType("Game.Host.Counter", throwOnError: true)!;

	foreach (VeroScriptExecutionBackend backend in jit is null
		? [VeroScriptExecutionBackend.Vm] : Enum.GetValues<VeroScriptExecutionBackend>())
	{
		using var session = new VeroScriptSession();
		session.SetVmBackend(vm);
		session.SetJitBackend(backend == VeroScriptExecutionBackend.Vm ? "none" : jit);
		session.ApplyConfiguration(new() { ExecutionBackend = backend, StandardLibrarySearchPaths = [stdlib] });
		VisualBasicClassBindings bindings = (VisualBasicClassBindings)register.Invoke(null, [session])!;
		object retained = Activator.CreateInstance(managedCounter, [93])!;
		object hostClass = typeof(VisualBasicClassBindings).GetMethod("GetClass")!.MakeGenericMethod(managedCounter)
			.Invoke(bindings, null)!;
		using var exposure = (VisualBasicHostInstance)hostClass.GetType().GetMethod("RegisterInstance")!
			.Invoke(hostClass, ["current_counter", retained])!;
		Require(session.LoadSource("""
			Game::Host::Counter existing()
			{
				Game::Host::Counter value = current_counter();
				value.Number = 101;
				return current_counter();
			}
			int answer()
			{
				Game::Host::Counter counter = Game::Host::Counter(34);
				int input = 6;
				int result = counter.Touch(ref input);
				array<int> values = counter.Scale(array<int>{1, 2});
				return result + input + counter.Read() + values[1];
			}
			""", "vb-generated-registration.vs").Success, session.GetLastError());
		var (answer, call) = session.CallFunction("answer");
		using (answer) Require(call.Success && answer.GetInt32() == 150, "generated registration " + backend + ": " + session.GetLastError());
		var (existing, fetched) = session.CallFunction("existing");
		using (existing) Require(fetched.Success && ReferenceEquals(existing.GetHostObject().Value, retained)
			&& (int)managedCounter.GetProperty("Number")!.GetValue(retained)! == 101, "generated registration retains the existing CLR instance");
	}

	VisualBasicAnalysis bridgeAnalysis = VisualBasicFrontend.Analyze([new("Scalar.vb", """
		Public Module Scalar
			Public Function Triple(value As Integer) As Integer
				Return value * 3
			End Function
		End Module
		""")]);
	var bridge = VisualBasicBindings.Generate(bridgeAnalysis, new() { EmitAotBridgeSource = true });
	Require(bridge.Succeeded && bridge.AotBridgeSource.Contains(".@Triple(", StringComparison.Ordinal), Diagnostics(bridge.Diagnostics));
}

void VerifyTranspilation()
{
	VisualBasicAnalysis analysis = VisualBasicFrontend.AnalyzeFiles(
		[Path.Combine(fixtures, "Transpile", "Main.vb"), Path.Combine(fixtures, "Transpile", "Arithmetic.vb")],
		new() { RootNamespace = RootNamespace });
	Compare(analysis, "multifile", 0);
	Compare(VisualBasicFrontend.Analyze([new("Integers.vb", """
		Module Arithmetic
			Private Sub Bump(ByRef value As Integer)
				value += 1
			End Sub

			Private Function Mark(ByRef value As Integer) As Boolean
				Bump(value)
				Return True
			End Function

			Function Main() As Integer
				Dim low As Long = Long.MinValue + 1
				Dim high As ULong = ULong.MaxValue - 3UL
				Dim delta As Long = -1L
				Dim wrap As Short = Short.MinValue
				Dim left As Byte = 1
				Dim shift As Integer = 10
				Dim invocations As Integer
				Dim ignored = False And Mark(invocations)
				ignored = True Or Mark(invocations)
				ignored = False AndAlso Mark(invocations)
				ignored = True OrElse Mark(invocations)
				Return If(low + delta = Long.MinValue AndAlso high + 3UL = ULong.MaxValue AndAlso
					(wrap >> 1) = -16384S AndAlso (left << shift) = 4 AndAlso invocations = 2, 0, 1)
			End Function
		End Module
		""")]), "integers", 0);
	Compare(VisualBasicFrontend.Analyze([new("LocalLifetime.vb", """
		Module Locals
			Function Main() As Integer
				Dim total = 0
				For index As Integer = 1 To 3
					Dim uninitialized As Integer
					Dim reset As Integer = 0
					Dim previous As Integer = previous + 1
					uninitialized += 1
					reset += 1
					total += uninitialized + reset + previous
				Next
				Return If(total = 15, 0, 1)
			End Function
		End Module
		""")]), "local-lifetime", 0);
	Compare(VisualBasicFrontend.Analyze([new("Arguments.vb", """
		Module Program
			Function Main(args As String()) As Integer
				Console.WriteLine(args(1))
				Return If(args.Length = 2 AndAlso args(0) = "hello", 0, 1)
			End Function
		End Module
		""")]), "entry-arguments", 0, ["hello", "世界"]);
	VisualBasicSource overflow = new("Overflow.vb", """
		Module Arithmetic
			Function Main() As Integer
				Dim left As Integer = Integer.MaxValue
				Dim right As Integer = 1
				Dim total = left + right
				Return If(total = Integer.MinValue, 0, 1)
			End Function
		End Module
		""");
	VerifyCheckedOverflow(overflow, "overflow");
	VerifyCheckedOverflow(new("Narrowing.vb", """
		Module Arithmetic
			Function Main() As Integer
				Dim wide As Integer = 256
				Dim narrow As Byte = CByte(wide)
				Return CInt(narrow)
			End Function
		End Module
		"""), "narrowing");
}

void VerifyCheckedOverflow(VisualBasicSource source, string name)
{
	Compare(VisualBasicFrontend.Analyze([source], new() { CheckOverflow = false }), "unchecked-" + name, 0);
	VisualBasicAnalysis checkedAnalysis = VisualBasicFrontend.Analyze([source]);
	try
	{
		_ = RunManaged(checkedAnalysis);
		throw new InvalidOperationException("VB overflow did not throw.");
	}
	catch (TargetInvocationException error) when (error.InnerException is OverflowException)
	{
	}
	VisualBasicTranspileResult checkedScript = VisualBasicTranspiler.Translate(checkedAnalysis);
	Require(checkedScript.Succeeded, Diagnostics(checkedScript.Diagnostics));
	string path = Path.Combine(scratch, "checked-" + name + ".vs");
	File.WriteAllText(path, checkedScript.Source);
	foreach (string backend in Backends())
	{
		CommandResult overflowResult = RunScript(path, backend);
		Require(overflowResult.ExitCode != 0 && (overflowResult.StandardError + overflowResult.StandardOutput)
			.Contains("uncaught script exception", StringComparison.Ordinal), name + " " + backend + ": " + overflowResult);
	}
}

void VerifyClassTranspilation()
{
	VisualBasicAnalysis initial = VisualBasicFrontend.AnalyzeFiles(
		[Path.Combine(fixtures, "Classes", "Base.vb"), Path.Combine(fixtures, "Classes", "Entry.vb"),
			Path.Combine(fixtures, "Classes", "Child.Partial.vb")],
		new() { RootNamespace = RootNamespace });
	VisualBasicAnalysis analysis = VisualBasicFrontend.AnalyzeCompilation(initial.Compilation);
	Require(ReferenceEquals(initial.Compilation, analysis.Compilation), "reuse prepared VB compilation");
	CSharpTypeDeclaration child = analysis.Declarations.Unit.Types.Single(type => type.Name == "Child");
	Require(child.IsPartial && child.IsSealed && child.BaseType?.QualifiedName == "Game.BaseTypes.Parent"
		&& child.Callables.Any(method => method.Kind == CSharpCallableKind.Constructor
			&& method.QualifiedName == "Game.App.Child.Child")
		&& child.Properties.Any(property => property.Name == "Fixed" && property.HasGetter && !property.HasSetter)
		&& child.Callables.Any(method => method.Name == "Read" && method.IsOverride), "class declaration metadata");
	Compare(analysis, "classes", 0);
	VisualBasicAnalysis severalEntries = VisualBasicFrontend.Analyze([new("Startup.vb", """
		Module First
			Function Main() As Integer
				Return 1
			End Function
		End Module
		Module Second
			Function Main() As Integer
				Return 2
			End Function
		End Module
		""")], new() { RootNamespace = RootNamespace });
	Require(!VisualBasicTranspiler.Translate(severalEntries).Succeeded, "ambiguous default startup type");
	var configured = severalEntries.Compilation.WithOptions(severalEntries.Compilation.Options
		.WithOutputKind(OutputKind.ConsoleApplication).WithMainTypeName("Game.Second"));
	Compare(VisualBasicFrontend.AnalyzeCompilation(configured), "configured-entry", 2);
}

void VerifyFailures()
{
	VisualBasicAnalysis syntaxError = VisualBasicFrontend.Analyze([new("broken.vb", """
		Module Broken
			Sub Main()
				Dim count As Integer = "text"
			End Sub
		End Module
		""")]);
	Require(!syntaxError.Declarations.Succeeded
		&& syntaxError.Declarations.Diagnostics.Any(diagnostic => diagnostic.Location.File == "broken.vb"
			&& diagnostic.Location.Line == 3), "VB diagnostic source location");

	VisualBasicAnalysis textComparison = VisualBasicFrontend.Analyze([new("text-compare.vb", """
		Option Compare Text
		Module Program
			Function Main() As Integer
				Dim first = "text"
				Return If(first = "TEXT", 0, 1)
			End Function
		End Module
		""")]);
	VisualBasicTranspileResult rejected = VisualBasicTranspiler.Translate(textComparison);
	Require(!rejected.Succeeded && rejected.Source.Length == 0 && rejected.Diagnostics.Any(diagnostic =>
		diagnostic.Code == "VSVB3001" && diagnostic.Location.File == "text-compare.vb"), "comparison rejected without output");

	VisualBasicAnalysis copiedRef = VisualBasicFrontend.Analyze([new("copies.vb", """
		Module Program
			Sub Touch(ByRef x As Integer)
				x += 1
			End Sub
			Sub Main()
				Dim value = 0
				Touch((value))
			End Sub
		End Module
		""")]);
	Require(copiedRef.Declarations.Succeeded && !VisualBasicTranspiler.Translate(copiedRef).Succeeded,
		"ByRef copy semantics cannot pass through as a direct ref");

	VisualBasicAnalysis staticLocal = VisualBasicFrontend.Analyze([new("static.vb", """
		Module Program
			Sub Main()
				Static counter As Integer
				counter += 1
			End Sub
		End Module
		""")]);
	Require(staticLocal.Declarations.Succeeded && !VisualBasicTranspiler.Translate(staticLocal).Succeeded,
		"local static semantics require a dedicated lowering");

	VisualBasicAnalysis propertyRef = VisualBasicFrontend.Analyze([new("property-ref.vb", """
		Class Target
			Public Property Number As Integer
		End Class
		Module Program
			Sub Write(ByRef value As Integer)
				value = 42
			End Sub
			Sub Main()
				Dim item As New Target()
				Write(item.Number)
			End Sub
		End Module
		""")]);
	Require(propertyRef.Declarations.Succeeded && !VisualBasicTranspiler.Translate(propertyRef).Succeeded,
		"ByRef property copy-in/out must not turn into a direct alias");

	using var cancelled = new CancellationTokenSource();
	cancelled.Cancel();
	try
	{
		_ = VisualBasicFrontend.Analyze([], cancellationToken: cancelled.Token);
		throw new InvalidOperationException("A cancelled analysis succeeded.");
	}
	catch (OperationCanceledException)
	{
	}
}

void Compare(VisualBasicAnalysis analysis, string name, int expectedExit, string[]? arguments = null)
{
	VisualBasicTranspileResult generated = VisualBasicTranspiler.Translate(analysis);
	Require(generated.Succeeded, Diagnostics(generated.Diagnostics));
	Require(generated.SourceMap.Count > 0 && generated.SourceMap.All(entry => entry.GeneratedLine >= 1 && entry.Original.Line >= 1),
		"source map");
	(string output, int code) = RunManaged(analysis, arguments);
	Require(code == expectedExit, "VB parity fixture failed: " + name);
	string path = Path.Combine(scratch, name + ".vs");
	File.WriteAllText(path, generated.Source);
	foreach (string backend in Backends())
	{
		CommandResult result = RunScript(path, backend, arguments ?? []);
		Require(result.ExitCode == code && result.StandardOutput.ReplaceLineEndings("\n").TrimEnd('\n')
			== output.ReplaceLineEndings("\n").TrimEnd('\n'), name + " " + backend + ": " + result);
	}
}

IEnumerable<string> Backends() => jit is null ? ["vm"] : ["vm", "mixed", "jit"];

CommandResult RunScript(string source, string backend, params string[] arguments) =>
	RunNative(["--lang", "en-US", "--bc-cache=off", "--backend=" + backend,
		"--vm-backend", vm, "--jit-backend", backend == "vm" ? "none" : jit!,
		"--stdlib-path", stdlib, source, .. arguments]);

CommandResult RunNative(params string[] arguments)
{
	var start = new ProcessStartInfo(runtime)
	{
		UseShellExecute = false,
		RedirectStandardError = true,
		RedirectStandardOutput = true,
		StandardOutputEncoding = Encoding.UTF8,
		StandardErrorEncoding = Encoding.UTF8
	};
	foreach (string argument in arguments)
	{
		start.ArgumentList.Add(argument);
	}
	using Process process = Process.Start(start)!;
	Task<string> stdout = process.StandardOutput.ReadToEndAsync();
	Task<string> stderr = process.StandardError.ReadToEndAsync();
	if (!process.WaitForExit(30000))
	{
		process.Kill(entireProcessTree: true);
		process.WaitForExit();
		throw new TimeoutException("VeroScript test invocation timed out.");
	}
	return new(process.ExitCode, stdout.GetAwaiter().GetResult(), stderr.GetAwaiter().GetResult());
}

static (string Output, int Code) RunManaged(VisualBasicAnalysis analysis, string[]? arguments = null)
{
	var compilation = analysis.Compilation.WithOptions(analysis.Compilation.Options.WithOutputKind(OutputKind.ConsoleApplication));
	var context = new AssemblyLoadContext("Parity", isCollectible: true);
	TextWriter previous = Console.Out;
	using var output = new StringWriter(CultureInfo.InvariantCulture);
	try
	{
		Console.SetOut(output);
		using var image = new MemoryStream(Emit(compilation));
		MethodInfo entry = context.LoadFromStream(image).EntryPoint!;
		object? result = entry.Invoke(null, entry.GetParameters().Length == 0 ? null : [arguments ?? []]);
		return (output.ToString(), result is int exit ? exit : 0);
	}
	finally
	{
		Console.SetOut(previous);
		context.Unload();
	}
}

static byte[] Emit(Compilation compilation)
{
	using var output = new MemoryStream();
	var result = compilation.Emit(output);
	Require(result.Success, string.Join(Environment.NewLine, result.Diagnostics));
	return output.ToArray();
}

static string Diagnostics(IReadOnlyList<CSharpDiagnostic> diagnostics) => string.Join(Environment.NewLine, diagnostics);

static void Require(bool condition, string message)
{
	if (!condition)
	{
		throw new InvalidOperationException(message);
	}
}

internal sealed record CommandResult(int ExitCode, string StandardOutput, string StandardError);
