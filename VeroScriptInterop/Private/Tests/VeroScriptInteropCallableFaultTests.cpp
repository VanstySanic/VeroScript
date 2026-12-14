// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptInterop.h"

#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iostream>

namespace VeroScript::Interop
{
	namespace
	{
		std::atomic<bool> GFailNextCallableMaskSnapshot{false};
	}

	bool ShouldFailCallableMaskSnapshotForTest() noexcept
	{
		return GFailNextCallableMaskSnapshot.exchange(false, std::memory_order_acq_rel);
	}
}

namespace
{
	bool Expect(const bool Condition, const char* Message)
	{
		if (!Condition)
		{
			std::cerr << "FAILED: " << Message << '\n';
		}
		return Condition;
	}

	vs_interop_string_view View(const char* Text)
	{
		return {Text, std::strlen(Text)};
	}

	struct FValueOwner
	{
		vs_interop_value* Value = nullptr;
		FValueOwner()
		{
			(void)vs_interop_value_create(&Value);
		}
		~FValueOwner()
		{
			vs_interop_value_destroy(Value);
		}
		FValueOwner(const FValueOwner&) = delete;
		FValueOwner& operator=(const FValueOwner&) = delete;
	};

	struct FSelfDestroyState
	{
		vs_interop_callable* Callable = nullptr;
		int DestroyCalls = 0;
	};

	vs_interop_callback_result VS_INTEROP_CALL DestroyCallableCallback(
	    vs_interop_call_context*,
	    vs_interop_value*,
	    void* UserData)
	{
		auto* State = static_cast<FSelfDestroyState*>(UserData);
		if (State && State->Callable)
		{
			vs_interop_callable_destroy(State->Callable);
			State->Callable = nullptr;
			++State->DestroyCalls;
		}
		return VS_INTEROP_CALLBACK_OK;
	}
}

int main()
{
	vs_interop_session* Session = nullptr;
	if (!Expect(vs_interop_session_create(nullptr, &Session) == VS_INTEROP_STATUS_OK && Session,
	        "create session for callable fault tests"))
	{
		return EXIT_FAILURE;
	}

	FSelfDestroyState DestroyState{};
	vs_interop_native_type_desc VoidReturn{};
	VoidReturn.struct_size = sizeof(VoidReturn);
	VoidReturn.type = VS_INTEROP_NATIVE_VOID;
	if (!Expect(vs_interop_session_register_native(Session, View("destroy_holder"),
	                &VoidReturn, nullptr, 0, &DestroyCallableCallback, &DestroyState) == VS_INTEROP_STATUS_OK,
	        "register destroy_holder native"))
	{
		(void)vs_interop_session_destroy(Session);
		return EXIT_FAILURE;
	}

	static const char* Source =
	    "int calls = 0;\n"
	    "int bump(int& n) {\n"
	    "    calls = calls + 1;\n"
	    "    n = n + 2;\n"
	    "    return n;\n"
	    "}\n"
	    "int bump_and_destroy(int& n) {\n"
	    "    calls = calls + 1;\n"
	    "    destroy_holder();\n"
	    "    n = n + 5;\n"
	    "    return n;\n"
	    "}\n"
	    "fn(int&)->int get_bump() { return bump; }\n"
	    "fn(int&)->int get_bump_and_destroy() { return bump_and_destroy; }\n"
	    "int get_calls() { return calls; }\n"
	    "void main() {}\n";

	vs_interop_run_result Run{};
	Run.struct_size = sizeof(Run);
	if (!Expect(vs_interop_session_set_hot_reload_enabled(Session, 1) == VS_INTEROP_STATUS_OK &&
	            vs_interop_session_load_source(Session, View(Source), View("callable_fault.vs"), &Run) == VS_INTEROP_STATUS_OK &&
	            Run.success &&
	            vs_interop_session_run(Session, VS_INTEROP_RUN_EVAL_ONCE, &Run) == VS_INTEROP_STATUS_OK &&
	            Run.success,
	        "load callable fault test script"))
	{
		(void)vs_interop_session_destroy(Session);
		return EXIT_FAILURE;
	}

	const auto ReadCalls = [&]() -> int32_t
	{
		FValueOwner Out;
		vs_interop_run_result CallRun{};
		CallRun.struct_size = sizeof(CallRun);
		int32_t Value = -1;
		if (vs_interop_session_call_function(Session, View("get_calls"), nullptr, 0, Out.Value, &CallRun) == VS_INTEROP_STATUS_OK &&
		    CallRun.success)
		{
			(void)vs_interop_value_get_int32(Out.Value, &Value);
		}
		return Value;
	};

	FValueOwner FnVal;
	Run = {sizeof(Run)};
	vs_interop_callable* Callable = nullptr;
	if (!Expect(vs_interop_session_call_function(Session, View("get_bump"), nullptr, 0, FnVal.Value, &Run) == VS_INTEROP_STATUS_OK &&
	            Run.success &&
	            vs_interop_session_retain_callable(Session, FnVal.Value, 1, 0, &Callable) == VS_INTEROP_STATUS_OK &&
	            Callable != nullptr,
	        "retain bump callable"))
	{
		(void)vs_interop_session_destroy(Session);
		return EXIT_FAILURE;
	}

	FValueOwner Arg;
	FValueOwner Ret;
	(void)vs_interop_value_set_int32(Arg.Value, 3);
	(void)vs_interop_value_set_int32(Ret.Value, 99);
	vs_interop_value* Args[] = {Arg.Value};

	// 1. Trigger a one-shot std::bad_alloc at the non-empty WritableRefMask snapshot point.
	VeroScript::Interop::GFailNextCallableMaskSnapshot.store(true, std::memory_order_release);
	Run = {sizeof(Run)};
	Run.success = 1;
	Run.exit_requested = 1;
	Run.exit_code = 0;
	const vs_interop_status FaultStatus =
	    vs_interop_callable_invoke(Callable, Args, 1, Ret.Value, &Run);
	int32_t ArgAfterFault = 0;
	int32_t RetAfterFault = 0;
	(void)vs_interop_value_get_int32(Arg.Value, &ArgAfterFault);
	(void)vs_interop_value_get_int32(Ret.Value, &RetAfterFault);
	if (!Expect(FaultStatus == VS_INTEROP_STATUS_OUT_OF_MEMORY &&
	            !Run.success && !Run.exit_requested && Run.exit_code != 0 &&
	            ReadCalls() == 0 && ArgAfterFault == 3 && RetAfterFault == 99,
	        "callable_invoke contains WritableRefMask snapshot std::bad_alloc without invoking script or committing slots"))
	{
		vs_interop_callable_destroy(Callable);
		(void)vs_interop_session_destroy(Session);
		return EXIT_FAILURE;
	}

	// 2. With fault injection disarmed, the same session and callable succeed normally.
	Run = {sizeof(Run)};
	const vs_interop_status RetryStatus =
	    vs_interop_callable_invoke(Callable, Args, 1, Ret.Value, &Run);
	int32_t ArgAfterRetry = 0;
	int32_t RetAfterRetry = 0;
	(void)vs_interop_value_get_int32(Arg.Value, &ArgAfterRetry);
	(void)vs_interop_value_get_int32(Ret.Value, &RetAfterRetry);
	if (!Expect(RetryStatus == VS_INTEROP_STATUS_OK && Run.success && !Run.exit_requested &&
	            ReadCalls() == 1 && ArgAfterRetry == 5 && RetAfterRetry == 5,
	        "callable_invoke succeeds on same session after fault injection disabled"))
	{
		vs_interop_callable_destroy(Callable);
		(void)vs_interop_session_destroy(Session);
		return EXIT_FAILURE;
	}
	vs_interop_callable_destroy(Callable);
	Callable = nullptr;

	// 3. Callback destroys the original vs_interop_callable wrapper mid-call; snapshot still commits ref + return.
	Run = {sizeof(Run)};
	if (!Expect(vs_interop_session_call_function(Session, View("get_bump_and_destroy"), nullptr, 0, FnVal.Value, &Run) == VS_INTEROP_STATUS_OK &&
	            Run.success &&
	            vs_interop_session_retain_callable(Session, FnVal.Value, 1, 0, &DestroyState.Callable) == VS_INTEROP_STATUS_OK &&
	            DestroyState.Callable != nullptr,
	        "retain self-destroying callable"))
	{
		(void)vs_interop_session_destroy(Session);
		return EXIT_FAILURE;
	}
	(void)vs_interop_value_set_int32(Arg.Value, 10);
	(void)vs_interop_value_set_int32(Ret.Value, 0);
	Run = {sizeof(Run)};
	const vs_interop_status DestroyInvokeStatus =
	    vs_interop_callable_invoke(DestroyState.Callable, Args, 1, Ret.Value, &Run);
	int32_t ArgAfterDestroy = 0;
	int32_t RetAfterDestroy = 0;
	(void)vs_interop_value_get_int32(Arg.Value, &ArgAfterDestroy);
	(void)vs_interop_value_get_int32(Ret.Value, &RetAfterDestroy);
	if (!Expect(DestroyInvokeStatus == VS_INTEROP_STATUS_OK && Run.success && !Run.exit_requested &&
	            DestroyState.DestroyCalls == 1 && DestroyState.Callable == nullptr &&
	            ReadCalls() == 2 && ArgAfterDestroy == 15 && RetAfterDestroy == 15,
	        "callable_invoke completes ref write-back and return commit when callback destroys wrapper"))
	{
		if (DestroyState.Callable)
		{
			vs_interop_callable_destroy(DestroyState.Callable);
		}
		(void)vs_interop_session_destroy(Session);
		return EXIT_FAILURE;
	}

	(void)vs_interop_value_reset(FnVal.Value);
	(void)vs_interop_value_reset(Arg.Value);
	(void)vs_interop_value_reset(Ret.Value);
	if (!Expect(vs_interop_session_destroy(Session) == VS_INTEROP_STATUS_OK,
	        "destroy session after callable fault tests"))
	{
		return EXIT_FAILURE;
	}

	std::cout << "VeroScriptInteropCallableFaultTests passed\n";
	return EXIT_SUCCESS;
}
