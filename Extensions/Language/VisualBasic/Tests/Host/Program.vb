' SPDX-FileCopyrightText: VanstySanic
' SPDX-License-Identifier: MIT

Imports VeroScript
Imports VeroScript.VisualBasic

Module Program
	Sub Main(args As String())
		If args.Length < 2 OrElse args.Length > 3 Then
			Throw New ArgumentException("Expected VM backend, standard library, and optional JIT backend paths.")
		End If

		Dim expectedVersion = GetType(Program).Assembly.GetName().Version.ToString(3)
		Require(VeroScriptRuntime.RuntimeVersion.StartsWith(expectedVersion & " ", StringComparison.Ordinal), "candidate Interop version")
		For Each backend In {VeroScriptExecutionBackend.Vm, VeroScriptExecutionBackend.Mixed, VeroScriptExecutionBackend.Jit}
			If backend = VeroScriptExecutionBackend.Vm OrElse args.Length = 3 Then
				TestSession(args, backend)
				TestClass(args, backend)
			End If
		Next
		Console.WriteLine("Visual Basic host contracts passed.")
	End Sub

	Private Sub TestSession(args As String(), backend As VeroScriptExecutionBackend)
		Dim output As New List(Of String)()
		Using session As New VeroScriptSession(New VeroScriptSessionOptions With {.Print = AddressOf output.Add})
			session.SetVmBackend(args(0))
			session.SetJitBackend(If(backend = VeroScriptExecutionBackend.Vm, "none", args.Last()))
			If backend <> VeroScriptExecutionBackend.Vm Then
				Require(session.GetJitBackendInfo().NativeCode, "native JIT backend selected")
			End If
			session.ApplyConfiguration(New VeroScriptConfiguration With {
				.ExecutionBackend = backend,
				.StandardLibrarySearchPaths = {args(1)}
			})

			session.RegisterFunction("increment", VeroScriptNativeType.Int32,
				{New VeroScriptNativeParameter(VeroScriptNativeType.Int32)},
				Sub(context, result)
					Using argumentCopy = context.GetArgument(0).Clone(),
						resultOfScript = context.InvokeFunction("twice", argumentCopy)
						result.Set(resultOfScript.GetInt32() + 1)
					End Using
				End Sub)
			session.RegisterFunction("write_back", VeroScriptNativeType.Void,
				{New VeroScriptNativeParameter(VeroScriptNativeType.Int32, VeroScriptParameterFlags.Ref)},
				Sub(context, result)
					Dim value = context.GetMutableArgument(0)
					value.Set(value.GetInt32() + 7)
				End Sub)
			Dim nestedExitCode As Integer? = Nothing
			session.RegisterFunction("invoke_script", VeroScriptNativeType.Int32,
				{New VeroScriptNativeParameter(New VeroScriptNativeType(VeroScriptNativeTypeKind.Function, "fn(int)->int")),
				 New VeroScriptNativeParameter(VeroScriptNativeType.Int32)},
				Sub(context, result)
					Using argument = context.GetArgument(1).Clone()
						Try
							Using value = context.InvokeCallable(context.GetArgument(0), argument)
								result.Set(value.GetInt32())
							End Using
						Catch termination As VeroScriptExitException
							nestedExitCode = termination.ExitCode
							Throw
						End Try
					End Using
				End Sub)

			session.RegisterExternalSerializer("Counter", 3UI,
				Sub(context) context.SetSerializedBytes(BitConverter.GetBytes(context.GetField(0UL).Value.GetInt32())),
				Sub(context)
					Using restored As New VeroScriptValue()
						restored.Set(BitConverter.ToInt32(context.GetBytes(), 0))
						context.AddField("value", restored)
					End Using
				End Sub)

			Dim source As String =
"class Counter { public: int value = 31; };
int twice(int value) { return value * 2; }
int answer(int value) { int n = increment(value); write_back(ref n); return n; }
int exit_now(int code) { exit(code); return 99; }
int check_nested_exit(int code) { function(int)->int f = exit_now; return invoke_script(f, code); }
string echo(string value) { return value; }
int main() { print(""{}"", answer(17)); return 0; }"
			Require(session.LoadSource(source, "vb-host.vs").Success, session.GetLastError())
			Require(session.Run().Success, session.GetLastError())
			Require(output.Any(Function(line) line.Trim() = "42"), $"managed output delegate on {backend}: {String.Join(", ", output)}")

			Using argument As New VeroScriptValue()
				argument.SetString("简体 Ελληνικά 🌏")
				Dim response = session.CallFunction("echo", argument)
				Using returned = response.ReturnValue
					Require(response.Result.Success AndAlso returned.GetString() = argument.GetString(), "UTF-8 value")
				End Using
			End Using

			For Each code In {0, 13}
				nestedExitCode = Nothing
				Using argument As New VeroScriptValue(), result As New VeroScriptValue()
					argument.Set(code)
					result.Set(77)
					Dim execution = session.CallFunction("check_nested_exit", {argument}, result)
					Require(nestedExitCode.HasValue AndAlso nestedExitCode.Value = code, "nested callable exit code")
					Require(execution.Success AndAlso execution.ExitRequested AndAlso execution.ExitCode = code,
						"outer structured exit code")
					Require(result.GetInt32() = 77, "nested exit preserves the return slot")
				End Using
			Next

			VerifySerialization(session)
			VerifyMemory(session)
			VerifyPackage(session)
		End Using
	End Sub

	Private Class HostCounter
		Public Sub New(initial As Integer)
			Value = initial
		End Sub

		Public Property Value As Integer
	End Class

	Private Sub TestClass(args As String(), backend As VeroScriptExecutionBackend)
		Using session As New VeroScriptSession()
			session.SetVmBackend(args(0))
			session.SetJitBackend(If(backend = VeroScriptExecutionBackend.Vm, "none", args.Last()))
			session.ApplyConfiguration(New VeroScriptConfiguration With {
				.ExecutionBackend = backend,
				.StandardLibrarySearchPaths = {args(1)}
			})
			Dim binding = session.RegisterClass(Of HostCounter)("VB::Counter")
			Dim intArgument = New VeroScriptNativeParameter(VeroScriptNativeType.Int32)
			Dim refArgument = New VeroScriptNativeParameter(VeroScriptNativeType.Int32, VeroScriptParameterFlags.Ref)
			binding.RegisterConstructor({intArgument}, Function(context) New HostCounter(context.GetArgument(0).GetInt32()))
			binding.RegisterPropertyGetter("value", VeroScriptNativeType.Int32,
				Sub(counter, context, result) result.Set(counter.Value))
			binding.RegisterPropertySetter("value", VeroScriptNativeType.Int32,
				Sub(counter, context, result) counter.Value = context.GetArgument(1).GetInt32())
			binding.RegisterField("current", VeroScriptNativeType.Int32,
				Sub(counter, context, result) result.Set(counter.Value))
			binding.RegisterStaticMethod("twice", VeroScriptNativeType.Int32, {intArgument},
				Sub(context, result) result.Set(context.GetArgument(0).GetInt32() * 2))
			binding.RegisterStaticConstant("baseline", VeroScriptNativeType.Int32,
				Sub(context, result) result.Set(7))
			binding.RegisterMethod("add", VeroScriptNativeType.Int32, {refArgument},
				Sub(counter, context, result)
					Dim amount = context.GetMutableArgument(1)
					counter.Value += amount.GetInt32()
					amount.Set(counter.Value)
					result.Set(counter.Value)
				End Sub)
			binding.RegisterMethod("add", VeroScriptNativeType.String,
				{New VeroScriptNativeParameter(VeroScriptNativeType.String)},
				Sub(counter, context, result) result.SetString(context.GetArgument(1).GetString() & ":" & counter.Value))

			Dim instance As New HostCounter(10)
			Using exposure = binding.RegisterInstance("active_counter", instance),
				handle = exposure.CloneValue()
				Dim script =
"VB::Counter current() { return active_counter(); }
int mutate() {
	VB::Counter object = active_counter();
	object.value = VB::Counter::twice(VB::Counter::baseline);
	int delta = 3;
	int total = object.add(ref delta);
	assert(object.add(""label"") == ""label:17"");
	assert(delta == 17 && object.current == 17);
	assert(object == active_counter());
	VB::Counter local = VB::Counter(5);
	assert(local.value == 5 && local != object);
	return total;
}
int read(VB::Counter argument) { return argument.value; }"
				Require(session.LoadSource(script, "vb-host-class.vs").Success, session.GetLastError())
				Dim execution = session.CallFunction("mutate")
				Using result = execution.ReturnValue
					Require(execution.Result.Success AndAlso result.GetInt32() = 17 AndAlso instance.Value = 17,
						$"class binding on {backend}: {session.GetLastError()}")
				End Using
				Dim published = session.CallFunction("current")
				Using result = published.ReturnValue
					Require(published.Result.Success AndAlso Object.ReferenceEquals(result.GetHostObject(Of HostCounter)(), instance),
						"the published value returns the registered CLR instance")
				End Using
				exposure.Dispose()
				Dim read = session.CallFunction("read", handle)
				Using result = read.ReturnValue
					Require(read.Result.Success AndAlso result.GetInt32() = 17, "a retained value survives release of the getter exposure")
				End Using
				Dim released = session.CallFunction("current")
				Using result = released.ReturnValue
					Require(Not released.Result.Success, "calling a released getter fails")
				End Using
			End Using
		End Using
	End Sub

	Private Sub VerifySerialization(session As VeroScriptSession)
		Dim constructed = session.Construct("Counter")
		Using instance = constructed.Instance
			Require(constructed.Result.Success, session.GetLastError())
			Dim original = session.SerializeObject(instance)
			Require(original.Version = 3UI AndAlso original.Bytes.Length = 4, "serialized byte array")
			Using replacement As New VeroScriptValue()
				replacement.Set(7)
				Require(session.SetField(instance, "value", replacement).Success, session.GetLastError())
			End Using
			session.DeserializeObjectBytes(instance, original.Bytes, original.Version)
			Dim restored = session.GetField(instance, "value")
			Using value = restored.Value
				Require(restored.Result.Success AndAlso value.GetInt32() = 31, "restored byte array")
			End Using
		End Using
	End Sub

	Private Sub VerifyMemory(session As VeroScriptSession)
		Using value = session.Memory.CreateBuffer(4)
			Using lease = session.Memory.AcquireLease(value, write:=True)
				lease.WriteBytes(1, {CByte(3), CByte(7)})
				Require(lease.ReadBytes(1, 2).SequenceEqual({CByte(3), CByte(7)}), "copy byte arrays through a memory lease")
			End Using
			Using lease = session.Memory.AcquireLease(value)
				Dim readOnlyRejected As Boolean
				Try
					lease.WriteBytes(0, {CByte(1)})
				Catch ex As VeroScriptException When ex.Status = VeroScriptStatus.ReadOnly
					readOnlyRejected = True
				End Try
				Require(readOnlyRejected, "read-only leases reject writes")
			End Using
		End Using
	End Sub

	Private Sub VerifyPackage(session As VeroScriptSession)
		Dim built = session.BuildPackageFile(IO.Path.Combine(AppContext.BaseDirectory, "Package.vs"),
			New VeroScriptPackageBuildOptions With {.PackageName = "vb-test", .PackageVersion = 1UL})
		Require(built.Result.Success, session.GetLastError())
		Using package = VisualBasicHost.ReadPackage(built.PackageBytes)
			Require(package.Name = "vb-test" AndAlso package.Version = 1UL, "package identity")
			Require(session.LoadPackage(package).Success, session.GetLastError())
			Dim run = session.Run()
			Require(run.Success AndAlso run.ExitCode = 23, "run compiled package")
		End Using

		Dim invalidPackage As Boolean
		Try
			Using package = VisualBasicHost.ReadPackage({CByte(1), CByte(2), CByte(3)})
				Throw New InvalidOperationException("invalid package accepted")
			End Using
		Catch ex As VeroScriptException
			invalidPackage = True
		End Try
		Require(invalidPackage, "invalid package propagates managed VeroScriptException")
	End Sub

	Private Sub Require(condition As Boolean, message As String)
		If Not condition Then Throw New InvalidOperationException(message)
	End Sub
End Module
