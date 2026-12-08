// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptEngine.h"
#include "VeroScriptBytecodeVm.h"
#include "VeroScriptJitBackendLoader.h"
#include "VeroScriptPath.h"
#include "VeroScriptSession.h"

#include <cstdint>
#include <filesystem>
#include <iostream>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{
	using namespace VeroScript;
	using FStrings = const std::vector<std::string_view>&;
	using FMacros = const std::vector<FPredefinedMacro>&;

	// Existing consumers may store these exact function pointer types.
	using FLegacySourceEntry = FRunResult (*)(
	    std::string_view, std::string_view, std::ostream&, std::ostream&,
	    ERunMode, FStrings, FStrings, std::istream*, FStrings, FStrings,
	    EExecutionBackend, FMacros, FStrings, bool, bool);
	using FLegacyFileEntry = FRunResult (*)(
	    std::string_view, std::ostream&, std::ostream&, FStrings, FStrings,
	    bool, std::istream*, FStrings, std::string_view, FStrings,
	    EExecutionBackend, const IHostBindingCatalog*, FMacros, FStrings, bool, bool);

	bool ExpectSuccess(const FRunResult& Result, const char* Entry,
	    const std::ostringstream& Diagnostics)
	{
		if (Result.bSuccess && Result.ExitCode == 42) return true;
		std::cerr << Entry << " failed: exit=" << Result.ExitCode << '\n'
		          << Diagnostics.str();
		return false;
	}

	bool CheckNestedCalls(const std::shared_ptr<const IVmBackendFactory>& VmFactory,
	    const std::shared_ptr<const IJitBackendFactory>& JitFactory, const EExecutionBackend Backend)
	{
		struct FCase
		{
			const char* Entry;
			const char* Target;
			std::optional<std::int32_t> ExitCode;
			bool bFails = false;
		};
		const FCase Cases[] = {
			{"call_return", "return_zero", std::nullopt},
			{"call_exit_zero", "exit_zero", 0},
			{"call_exit_nonzero", "exit_nonzero", 13},
			{"call_failure", "fail", std::nullopt, true}
		};
		struct FProbe
		{
			const FCase* Test = nullptr;
			bool bByCallable = false;
			bool bObserved = false;
		} Probe;
		const auto Invoke = [](const FNativeCallContext& Call, FValue& Out, std::string& Error)
		{
			auto& State = *static_cast<FProbe*>(Call.UserData);
			auto* const Invoker = Call.ScriptInvoker;
			if (!Invoker || Call.ArgCount != 1) return false;
			std::vector<FValue> Args{std::int32_t{7}};
			FValue Return = std::int32_t{77};
			const bool bInvoked = State.bByCallable
			    ? Invoker->InvokeCallable(std::get<FFunctionHandle>(Call.Args[0]), Args, Return, Error)
			    : Invoker->InvokeFunction(State.Test->Target, Args, Return, Error);
			std::int32_t ExitCode = -1;
			const bool bExited = Invoker->TryGetRequestedExitCode(ExitCode);
			const bool bReturned = !State.Test->bFails && !State.Test->ExitCode;
			State.bObserved = bInvoked == !State.Test->bFails &&
			    bExited == State.Test->ExitCode.has_value() && ExitCode == State.Test->ExitCode.value_or(-1) &&
			    std::get<std::int32_t>(Args[0]) == (bReturned ? 91 : 7) &&
			    std::get<std::int32_t>(Return) == (bReturned ? 0 : 77);
			if (bInvoked && !bExited)
			{
				Out = std::move(Return);
			}
			return bInvoked;
		};

		std::ostringstream Output, Diagnostics;
		FStreamEngineHost Host(Output, Diagnostics);
		VeroScriptSession Session(Host);
		std::string Error;
		if (!Session.SetVmBackendFactory(VmFactory, Error) ||
		    !Session.RegisterNative("host_nested", FNativeTypeDesc::Scalar(ENativeType::Int),
		        {{FNativeTypeDesc::Function("fn(ref int)->int"), 0}}, Invoke, &Probe))
		{
			std::cerr << Error << '\n' << Diagnostics.str();
			return false;
		}
		Session.SetJitBackendFactory(JitFactory);
		Session.SetExecutionBackend(Backend);
		const auto Load = Session.LoadSource(R"VS(
int return_zero(ref int value) { value = 91; return 0; }
int exit_zero(ref int value) { value = 91; exit(0); return 0; }
int exit_nonzero(ref int value) { value = 91; exit(13); return 0; }
int fail(ref int value) { value = 91; assert(value == 0); return 0; }
int call_return() { function(ref int)->int f = return_zero; return host_nested(f); }
int call_exit_zero() { function(ref int)->int f = exit_zero; return host_nested(f); }
int call_exit_nonzero() { function(ref int)->int f = exit_nonzero; return host_nested(f); }
int call_failure() { function(ref int)->int f = fail; return host_nested(f); }
int reuse() { return 42; }
)VS", "<sdk-nested-calls>");
		if (!Load.bSuccess)
		{
			std::cerr << Load.Error.Message << '\n' << Diagnostics.str();
			return false;
		}
		for (const bool bByCallable : {false, true})
		{
			for (const auto& Test : Cases)
			{
				Probe = {&Test, bByCallable, false};
				const auto Result = Session.CallFunction(Test.Entry);
				FValue Reused;
				if (!Probe.bObserved || Result.bSuccess == Test.bFails ||
				    Result.bExitRequested != Test.ExitCode.has_value() ||
				    (Test.ExitCode && Result.ExitCode != *Test.ExitCode) ||
				    !Session.CallFunction("reuse", {}, &Reused).bSuccess || std::get<std::int32_t>(Reused) != 42)
				{
					std::cerr << Test.Entry << " failed via " << (bByCallable ? "callable" : "name")
					          << '\n' << Result.Error.Message << '\n' << Diagnostics.str();
					return false;
				}
			}
		}
		return true;
	}
}

int RunEngineConsumer(const std::string_view ScriptPath, const std::string_view BackendPath)
{
	using namespace VeroScript;
	if (ScriptPath.empty())
	{
		std::cerr << "Expected a script path and optional JIT backend path\n";
		return 1;
	}
	std::ostringstream Output;
	std::ostringstream Diagnostics;
	const FLegacySourceEntry LegacySource = &VeroScriptEngine::RunSource;
	const FLegacyFileEntry LegacyFile = &VeroScriptEngine::RunFile;
	// Legacy function-pointer signatures remain available. Pure Core now needs an explicit VM.
	const auto OldSource = LegacySource("int main() { return 42; }", "<legacy-sdk-source>",
	    Output, Diagnostics, ERunMode::Script, {}, {}, nullptr, {}, {}, EExecutionBackend::Mixed, {}, {}, true, false);
	const auto OldFile = LegacyFile(ScriptPath, Output, Diagnostics, {}, {}, false,
	    nullptr, {}, {}, {}, EExecutionBackend::Mixed, nullptr, {}, {}, true, false);
	if (OldSource.bSuccess || OldFile.bSuccess || OldSource.Error.MessageId != "diag.vm_backend_required" || OldFile.Error.MessageId != "diag.vm_backend_required")
	{
		return 1;
	}
	const auto VmFactory = BytecodeVm::CreateFactory(GetVmHostServices());
	if (!ExpectSuccess(VeroScriptEngine::RunSource("int main() { return 42; }", "<assembled-sdk-source>",
	                       Output, Diagnostics, ERunMode::Script, {}, {}, nullptr, {}, {}, EExecutionBackend::Mixed,
	                       {}, {}, true, false, {}, VmFactory),
	        "Explicit VM source entry", Diagnostics))
	{
		return 1;
	}

	std::shared_ptr<const IJitBackendFactory> Factory;
	if (!BackendPath.empty())
	{
		std::string Error;
		Factory = LoadJitBackend(BackendPath, Error);
		if (!Factory)
		{
			std::cerr << Error << '\n';
			return 1;
		}
	}
	if (!ExpectSuccess(VeroScriptEngine::RunFile(ScriptPath, Output, Diagnostics,
	                       {}, {}, false, nullptr, {}, {}, {}, Factory ? EExecutionBackend::Jit : EExecutionBackend::Mixed,
	                       nullptr, {}, {}, true, false, Factory, VmFactory),
	        "Explicit backend file entry", Diagnostics))
	{
		return 1;
	}
	for (const auto Backend : {EExecutionBackend::Vm, EExecutionBackend::Mixed, EExecutionBackend::Jit})
	{
		if ((Backend != EExecutionBackend::Jit || Factory) && !CheckNestedCalls(VmFactory, Factory, Backend))
		{
			return 1;
		}
	}
	std::cout << "C++ SDK legacy signatures and file backend entry passed\n";
	return 0;
}

#if defined(_WIN32)
int wmain(const int ArgumentCount, wchar_t* const Arguments[])
{
	// Windows narrow argv uses the active code page; public path APIs use UTF-8.
	const std::string ScriptPath = ArgumentCount > 1
	    ? VeroScript::PathUtil::ToUtf8(std::filesystem::path(Arguments[1]))
	    : std::string{};
	const std::string BackendPath = ArgumentCount > 2
	    ? VeroScript::PathUtil::ToUtf8(std::filesystem::path(Arguments[2]))
	    : std::string{};
	return RunEngineConsumer(ScriptPath, BackendPath);
}
#else
int main(const int ArgumentCount, char* const Arguments[])
{
	return RunEngineConsumer(ArgumentCount > 1 ? Arguments[1] : "",
	    ArgumentCount > 2 ? Arguments[2] : "");
}
#endif
