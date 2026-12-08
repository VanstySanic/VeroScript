// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

using VeroScript;

internal static class NestedCallContractTests
{
	private const string Source = """
		int ReturnZero(ref int value){value=91;return 0;}
		int ExitZero(ref int value){value=91;exit(0);return 0;}
		int ExitThirteen(ref int value){value=91;exit(13);return 0;}
		int FailNested(ref int value){value=91;assert(value==0);return 0;}
		int MustNotRun(){exit(99);return 0;}
		int HostReturn(){function(ref int)->int f=ReturnZero;return host_completion(f);}
		int HostExitZero(){function(ref int)->int f=ExitZero;return host_completion(f);}
		int HostExitThirteen(){function(ref int)->int f=ExitThirteen;return host_completion(f);}
		int HostFail(){function(ref int)->int f=FailNested;return host_completion(f);}
		int Reuse(){return 42;}
		""";

	internal static void Run()
	{
		CheckInvocations(byCallable: false);
		CheckInvocations(byCallable: true);
	}

	private static void CheckInvocations(bool byCallable)
	{
		using var session = new VeroScriptSession();
		string? vm = Environment.GetEnvironmentVariable("VEROSCRIPT_TEST_VM_BACKEND");
		if (!string.IsNullOrEmpty(vm))
		{
			session.SetVmBackend(vm);
		}
		session.ApplyConfiguration(new() { ExecutionBackend = VeroScriptExecutionBackend.Vm });
		string target = "";
		int? observedExit = null;
		VeroScriptStatus? observedFailure = null;
		int observedRef = 0;
		int? pendingExit = null;
		session.RegisterFunction("host_completion", VeroScriptNativeType.Int32,
			[new(new VeroScriptNativeType(VeroScriptNativeTypeKind.Function, "fn(ref int)->int"))],
			(context, output) =>
			{
				using var argument = new VeroScriptValue();
				argument.Set(7);
				try
				{
					using var value = byCallable
						? context.InvokeCallable(context.GetArgument(0), argument)
						: context.InvokeFunction(target, argument);
					output.Set(value.GetInt32());
				}
				catch (VeroScriptExitException exit)
				{
					observedExit = exit.ExitCode;
					try
					{
						using var unexpected = context.InvokeFunction("MustNotRun");
					}
					catch (VeroScriptExitException pending)
					{
						pendingExit = pending.ExitCode;
					}
					throw;
				}
				catch (VeroScriptException failure)
				{
					observedFailure = failure.Status;
					throw;
				}
				finally
				{
					observedRef = argument.GetInt32();
				}
			});
		Require(session.LoadSource(Source, "nested-call-contracts.vs").Success, session.GetLastError());

		(string Entry, string Target, int? ExitCode, bool Fails)[] cases =
		[
			("HostReturn", "ReturnZero", null, false),
			("HostExitZero", "ExitZero", 0, false),
			("HostExitThirteen", "ExitThirteen", 13, false),
			("HostFail", "FailNested", null, true)
		];
		using var resultValue = new VeroScriptValue();
		foreach (var item in cases)
		{
			target = item.Target;
			observedExit = pendingExit = null;
			observedFailure = null;
			observedRef = 0;
			resultValue.Set(77);
			VeroScriptRunResult result = session.CallFunction(item.Entry, [], resultValue);
			bool returned = !item.Fails && item.ExitCode is null;
			Require(observedExit == item.ExitCode && pendingExit == item.ExitCode, $"{item.Entry} nested exit");
			Require(observedFailure == (item.Fails ? (VeroScriptStatus?)VeroScriptStatus.EngineError : null),
				$"{item.Entry} nested failure");
			Require(observedRef == (returned ? 91 : 7), $"{item.Entry} ref write-back");
			Require(result.Success == !item.Fails && result.ExitRequested == item.ExitCode.HasValue
				&& (item.ExitCode is null || result.ExitCode == item.ExitCode.Value), $"{item.Entry} outer result");
			Require(resultValue.GetInt32() == (returned ? 0 : 77), $"{item.Entry} return slot");
			Require(session.CallFunction("Reuse", [], resultValue).Success && resultValue.GetInt32() == 42,
				$"{item.Entry} leaves the session reusable");
		}
	}

	private static void Require(bool condition, string message)
	{
		if (!condition)
		{
			throw new InvalidOperationException("Nested call: " + message);
		}
	}
}
