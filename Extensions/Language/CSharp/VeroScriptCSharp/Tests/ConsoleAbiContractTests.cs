// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using VeroScript;
using VeroScript.Interop;

internal static unsafe class ConsoleAbiContractTests
{
	internal static void Run()
	{
		uint prefix = (uint)Marshal.OffsetOf<NativeSessionOptions>(nameof(NativeSessionOptions.ConsoleQueryCallback));
		Require(prefix == (Environment.Is64BitProcess ? 32u : 16u), "original options prefix is unchanged");
		uint fullSize = (uint)sizeof(NativeSessionOptions);
		foreach (uint size in new[] { 0u, prefix, fullSize - 1 })
		{
			var incomplete = new NativeSessionOptions { StructSize = size };
			nint rejected = 0;
			Require(NativeMethods.vs_interop_session_create(&incomplete, &rejected) == VeroScriptStatus.InvalidArgument
				&& rejected == 0, "incomplete options are rejected");
		}

		var options = new NativeSessionOptions
		{
			StructSize = fullSize,
			ConsoleQueryCallback = &OnQuery,
			ConsoleControlCallback = &OnControl,
			ConsoleWriteCallback = &OnWrite
		};
		nint session = 0;
		Require(NativeMethods.vs_interop_session_create(&options, &session) == VeroScriptStatus.Ok
			&& session != 0, "complete session options are accepted");
		try
		{
			using var source = new Utf8("void main(){assert(std::console::is_output_terminal());assert(std::console::clear());std::console::write(\"text\");}");
			using var label = new Utf8("console-options.vs");
			var result = new NativeRunResult { StructSize = (uint)sizeof(NativeRunResult) };
			Require(NativeMethods.vs_interop_session_load_source(session, source.View, label.View, &result)
				== VeroScriptStatus.Ok && result.Success != 0, "load console-options source");
			_writes = 0;
			Require(NativeMethods.vs_interop_session_run(session, VeroScriptRunMode.Script, &result)
				== VeroScriptStatus.Ok && result.Success != 0 && _writes == 1, "run all console callbacks");
		}
		finally
		{
			Require(NativeMethods.vs_interop_session_destroy(session) == VeroScriptStatus.Ok, "destroy session");
		}
	}

	[UnmanagedCallersOnly(CallConvs = [typeof(CallConvCdecl)])]
	private static byte OnQuery(NativeConsoleInfo* info, nint userData)
	{
		info->Flags = 15;
		return 1;
	}

	[UnmanagedCallersOnly(CallConvs = [typeof(CallConvCdecl)])]
	private static byte OnControl(uint operation, int first, int second, nint userData) => 1;

	[UnmanagedCallersOnly(CallConvs = [typeof(CallConvCdecl)])]
	private static byte OnWrite(NativeStringView text, nint userData)
	{
		_writes++;
		return 1;
	}

	private static void Require(bool condition, string message)
	{
		if (!condition)
		{
			throw new InvalidOperationException("Console ABI: " + message);
		}
	}

	private static int _writes;
}
