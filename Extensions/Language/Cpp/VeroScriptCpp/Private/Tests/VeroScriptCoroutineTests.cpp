// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptTestVm.h"
#include "VeroScriptSession.h"
#include "VeroScriptJitBackendLoader.h"
#include "VeroScriptPackage.h"
#include "VeroScriptVmBackendLoader.h"

#include <condition_variable>
#include <iostream>
#include <stdexcept>
#include <thread>

namespace
{
	using namespace VeroScript;
	using namespace std::chrono_literals;

	class FHost final : public IEngineHost
	{
	public:
		//~ Begin IEngineHost Interface
		void OnPrintLine(std::string_view) override
		{
		}
		void OnDiagnosticLine(std::string_view) override
		{
		}
		//~ End IEngineHost Interface
	};

	class FSlowStart final : public ISessionDebugBridge
	{
	public:
		//~ Begin ISessionDebugBridge Interface
		void ProgramChanged(const FSessionDebugProgramView&) noexcept override
		{
		}
		std::shared_ptr<VeroScriptDebugger> BeginExecution(const FSessionDebugExecutionContext& Context) noexcept override
		{
			if (Context.Kind == ESessionDebugExecutionKind::CoroutineStart)
			{
				std::this_thread::sleep_for(100ms);
			}
			return nullptr;
		}
		void EndExecution() noexcept override
		{
		}
		void Detached() noexcept override
		{
		}
		//~ End ISessionDebugBridge Interface
	};

	void Require(const bool Condition, const std::string& Message)
	{
		if (!Condition)
		{
			throw std::runtime_error(Message);
		}
	}

	struct FWorkerGate
	{
		std::mutex Mutex;
		std::condition_variable Ready;
		bool Open = false;
	};

	bool WaitForGate(const FNativeCallContext& Context, FValue&, std::string& Error)
	{
		auto& Gate = *static_cast<FWorkerGate*>(Context.UserData);
		std::unique_lock<std::mutex> Lock(Gate.Mutex);
		if (Gate.Ready.wait_for(Lock, 5s, [&Gate]()
		{
			return Gate.Open;
		}))
		{
			return true;
		}
		Error = "worker test gate did not open";
		return false;
	}

	void Check(const EExecutionBackend Mode, const std::shared_ptr<const IJitBackendFactory>& Factory,
	    const std::shared_ptr<const IVmBackendFactory>& VmFactory)
	{
		FHost Host;
		FWorkerGate Gate;
		VeroScriptSession Session(Host);
		FEngineConfig Config;
		Config.VmBackendFactory = VmFactory;
		Test::Configure(Config);
		Config.ExecutionBackend = Mode;
		Config.JitBackendFactory = Factory;
		Config.StdlibSearchPaths = {VEROSCRIPT_CPP_STDLIB_DIR};
		Require(Session.ApplyConfig(Config), "configure session");
		Require(Session.SetCoroutinesEnabled(true), "enable coroutine compilation");
		Require(Session.RegisterNative("wait_for_gate", ENativeType::Void, {}, WaitForGate, &Gate), "register worker gate");
		Require(Session.RegisterNative("enter_borrowed", ENativeType::Int, {},
		    [](const FNativeCallContext& Context, FValue& Return, std::string& Failure)
		{
			std::vector<FValue> Arguments;
			return Context.ScriptInvoker && Context.ScriptInvoker->InvokeFunction("inner", Arguments, Return, Failure);
		}), "register a borrowed native reentry");
		const auto Loaded = Session.LoadSource(R"VS(
import "concurrent.vs";
int cleaned = 0;
int orders = 0;
int read_cleaned() { return cleaned; }
int read_orders() { return orders; }
int leaf(int a) { return a * 3; }
int inner() { yield; return 7; }
int invalid_native_suspension() { return enter_borrowed(); }
int outer()
{
	try
	{
		int stored = inner();
		yield false;
		return stored + leaf(4);
	}
	finally { cleaned++; }
}
void lots()
{
	try { for (int i = 0; i < 100; i++) yield i; }
	finally { cleaned++; }
}
export void worker(channel<int> output)
{
	wait_for_gate();
	std::concurrent::channel_send(output, 42);
}
task<int> request()
{
	orders++;
	return std::concurrent::spawn_task<int>("worker");
}
int receive()
{
	try { return await request(); }
	finally { cleaned++; }
}
int ref_owner_destroyed = 0;
class RefOwner
{
public:
	int value = 31;
	~RefOwner() { ref_owner_destroyed++; }
};
RefOwner ref_owner = RefOwner();
RefOwner read_ref_owner() { return ref_owner; }
void release_ref_owner() { ref_owner = nullptr; }
int read_ref_owner_destroyed() { return ref_owner_destroyed; }
int hold_field(ref int field) { yield; field++; return field; }
int hold_reference() { return hold_field(ref ref_owner.value); }
struct YieldSnapshot
{
	int value = 1;
};
int yield_snapshot()
{
	YieldSnapshot local = YieldSnapshot();
	yield local;
	local.value = 2;
	return local.value;
}
)VS", "coroutines.vs");
		Require(Loaded.bSuccess, "compile coroutines: " + Loaded.Error.Message);

		FCoroutineHandle First;
		auto Step = Session.StartCoroutine("outer", {}, First);
		Require(Step.State == ECoroutineState::Yielded && !Step.Value.IsRegistered(),
		    "nested empty yield: " + Step.Execution.Error.Message);
		Require(!Session.LoadSource("int main(){return 99;}", "replacement.vs").bSuccess,
		    "a parked frame must prevent program replacement");
		Step = Session.ResumeCoroutine(First);
		Require(Step.State == ECoroutineState::Yielded && Step.Value.Read() &&
		    std::get<bool>(*Step.Value.Read()) == false, "false yield is distinct from empty yield");
		Session.Clear();
		Require(Session.IsLoaded() && Session.GetCoroutineState(First) == ECoroutineState::Yielded,
		    "clear rejected by a live result root leaves the coroutine parked");
		Step = Session.ResumeCoroutine(First);
		Require(Step.State == ECoroutineState::Completed && Step.Value.Read() &&
		    std::get<std::int32_t>(*Step.Value.Read()) == 19, "nested frame and local restored");
		if (Mode == EExecutionBackend::Jit && Factory->GetDescription().bNativeCode)
		{
			const auto& Stats = Session.GetLastJitStats();
			Require(Stats.NativeLeafExecutions + Stats.NativeCfgExecutions > 0,
			    "a non-suspending scalar callee still executes natively");
		}
		Require(!Session.ResumeCoroutine(First).Execution.bSuccess, "a completed coroutine cannot execute twice");
		Step.Value.Reset();

		FCoroutineHandle Snapshot;
		auto FirstYield = Session.StartCoroutine("yield_snapshot", {}, Snapshot);
		Require(FirstYield.State == ECoroutineState::Yielded && FirstYield.Value.Read(),
		    "a struct yield returns an owned value");
		Step = Session.ResumeCoroutine(Snapshot);
		Require(Step.State == ECoroutineState::Completed && Step.Value.Read() &&
		    std::get<std::int32_t>(*Step.Value.Read()) == 2, "resume modifies the local struct");
		const auto* SnapshotObject = std::get_if<FObjectHandle>(FirstYield.Value.Read());
		FValue SnapshotField;
		Require(SnapshotObject && *SnapshotObject &&
		    Session.GetField(*SnapshotObject, "value", SnapshotField).bSuccess &&
		    std::get<std::int32_t>(SnapshotField) == 1, "an exported struct yield does not alias its local");
		FirstYield.Value.Reset();
		Step.Value.Reset();

		FCoroutineHandle Reentry;
		Step = Session.StartCoroutine("invalid_native_suspension", {}, Reentry);
		Require(Step.State == ECoroutineState::Failed && !Session.RequiresReset(),
		    "suspension cannot cross an active native borrow");

		Session.SetExecutionLimits({47, 0});
		FCoroutineHandle Limited;
		Step = Session.StartCoroutine("lots", {}, Limited);
		int Yields = 0;
		std::uint64_t Previous = 0;
		while (Step.State == ECoroutineState::Yielded && Yields++ < 100)
		{
			Require(Step.ExecutedInstructions > Previous && Step.ExecutedInstructions <= 47,
			    "quota is cumulative across resumes");
			Previous = Step.ExecutedInstructions;
			Step = Session.ResumeCoroutine(Limited);
		}
		Require(Yields > 1 && Step.State == ECoroutineState::Failed &&
		    Step.Execution.Error.MessageId == "diag.runtime_execution_instruction_limit_exceeded" &&
		    !Session.RequiresReset(), "resume exhausts original budget and unwinds: " + Step.Execution.Error.Message);
		Session.SetExecutionLimits({});

		FCoroutineHandle Waiting;
		Step = Session.StartCoroutine("receive", {}, Waiting);
		Require(Step.State == ECoroutineState::Waiting, "await suspends while worker is unavailable: " + Step.Execution.Error.Message);
		const auto Count = Step.ExecutedInstructions;
		for (int Poll = 0; Poll < 3; Poll++)
		{
			Require(Session.GetCoroutineState(Waiting) == ECoroutineState::Waiting, "query does not drive script");
			Step = Session.ResumeCoroutine(Waiting);
			Require(Step.State == ECoroutineState::Waiting && Step.ExecutedInstructions == Count,
			    "polling neither repeats the operand nor spends instructions");
		}
		{
			std::lock_guard<std::mutex> Lock(Gate.Mutex);
			Gate.Open = true;
		}
		Gate.Ready.notify_all();
		const auto WaitDeadline = std::chrono::steady_clock::now() + 3s;
		while (Step.State == ECoroutineState::Waiting && std::chrono::steady_clock::now() < WaitDeadline)
		{
			std::this_thread::sleep_for(1ms);
			Step = Session.ResumeCoroutine(Waiting);
		}
		Require(Step.State == ECoroutineState::Completed && Step.Value.Read() &&
		    std::get<std::int32_t>(*Step.Value.Read()) == 42, "consume a ready task once: " + Step.Execution.Error.Message);
		FValue Result;
		Require(Session.CallFunction("read_orders", {}, &Result).bSuccess &&
		    std::get<std::int32_t>(Result) == 1, "await operand evaluated once");

		FValue RefOwner;
		FValueRoot RefOwnerRoot;
		std::string RefError;
		Require(Session.CallFunction("read_ref_owner", {}, &RefOwner).bSuccess &&
		    Session.RetainValue(RefOwner, RefOwnerRoot, RefError), "retain the field owner");
		RefOwner = std::int32_t{0};
		FCoroutineHandle Borrow;
		Require(Session.StartCoroutine("hold_reference", {}, Borrow).State == ECoroutineState::Yielded &&
		    Session.CallFunction("release_ref_owner", {}).bSuccess, "park a field reference and release its global owner");
		RefOwnerRoot.Reset();
		Step = Session.ResumeCoroutine(Borrow);
		Require(Step.State == ECoroutineState::Completed && Step.Value.Read() &&
		    std::get<std::int32_t>(*Step.Value.Read()) == 32,
		    "an external root retirement preserves a receiver held by a suspended field reference: " +
		    Step.Execution.Error.Message);
		Require(Session.CallFunction("read_ref_owner_destroyed", {}, &Result).bSuccess &&
		    std::get<std::int32_t>(Result) == 1, "the suspended reference releases its last owner once");

		FCoroutineHandle Timeout;
		Session.SetExecutionLimits({0, 500});
		Step = Session.StartCoroutine("outer", {}, Timeout, std::chrono::steady_clock::now() + 2s);
		Require(Step.State == ECoroutineState::Yielded, "initial yield before deadline");
		Session.SetExecutionLimits({});
		std::this_thread::sleep_for(510ms);
		Step = Session.ResumeCoroutine(Timeout);
		Require(Step.State == ECoroutineState::Failed &&
		    Step.Execution.Error.MessageId == "diag.execution_time_limit_exceeded" &&
		    !Session.RequiresReset(), "paused wall clock counts against the earlier relative deadline");

		FCoroutineHandle Cancelled;
		FCoroutineHandle Other;
		Require(Session.StartCoroutine("outer", {}, Cancelled).State == ECoroutineState::Yielded &&
		    Session.StartCoroutine("outer", {}, Other).State == ECoroutineState::Yielded, "independent parked frames");
		Require(Session.CancelCoroutine(Cancelled).State == ECoroutineState::Cancelled &&
		    Session.GetCoroutineState(Other) == ECoroutineState::Yielded && Session.CancelCoroutines() &&
		    Session.GetCoroutineState(Other) == ECoroutineState::Cancelled, "one and all coroutine cancellation");
		Require(Session.CallFunction("read_cleaned", {}, &Result).bSuccess &&
		    std::get<std::int32_t>(Result) == 6, "finally ran once on return, error and cancellation");
		FCoroutineHandle Clearing;
		Require(Session.StartCoroutine("outer", {}, Clearing).State == ECoroutineState::Yielded,
		    "park a coroutine before clearing");
		Session.Clear();
		Require(Session.GetCoroutineState(First) == ECoroutineState::Invalid &&
		    Session.GetCoroutineState(Clearing) == ECoroutineState::Invalid && !Session.IsLoaded(),
		    "clear settles parked frames and retires old-generation handles");

		FCompileOptions Options;
		Options.ScriptCompileExtensions.VmBackendFactory = Config.VmBackendFactory;
		Options.bEmitCoroutineBytecode = true;
		auto Compiled = VeroScriptCompile::CompileSource(
		    "int packaged() { yield false; return 23; } int main() { return 0; }",
		    "coroutine-package.vs", Options);
		Require(Compiled.bSuccess, Compiled.Error.Message);
		FPackageBuildOptions PackageOptions;
		PackageOptions.PackageName = "test.coroutine";
		std::vector<std::uint8_t> Image;
		std::string Error;
		FPackageData Package;
		Require(BuildPackage(*Compiled.Module, PackageOptions, Image, Error), "build coroutine package: " + Error);
		Require(ReadPackage(FByteView(Image), Package, Error), "read coroutine package: " + Error);
		Require(Session.LoadPackage(Package, "coroutine-package").bSuccess, "load packaged suspension bytecode");
		FCoroutineHandle Packaged;
		Step = Session.StartCoroutine("packaged", {}, Packaged);
		Require(Step.State == ECoroutineState::Yielded && Step.Value.Read() &&
		    !std::get<bool>(*Step.Value.Read()), "packaged coroutine yields a false value");
		Step = Session.ResumeCoroutine(Packaged);
		Require(Step.State == ECoroutineState::Completed && Step.Value.Read() &&
		    std::get<std::int32_t>(*Step.Value.Read()) == 23, "packaged coroutine resumes normally");
		Step.Value.Reset();
		Session.Clear();
		Require(Session.LoadSource(
		            "void block_cleanup() { try { yield; } finally { while (true) {} } }",
		            "coroutine-cleanup.vs").bSuccess,
		    "load a coroutine with unbounded cleanup");
		FCoroutineHandle Unbounded;
		Require(Session.StartCoroutine("block_cleanup", {}, Unbounded).State == ECoroutineState::Yielded,
		    "park before unbounded cleanup");
		Step = Session.CancelCoroutine(Unbounded);
		Require(Step.State == ECoroutineState::Cancelled &&
		    Step.Execution.Error.MessageId == "diag.execution_cancelled_by_host" &&
		    Session.RequiresReset() && Step.Execution.Diagnostics.size() > 1,
		    "bounded cleanup preserves the cancellation and requires a reset");
		Session.Clear();
		Require(!Session.RequiresReset() && !Session.IsLoaded(),
		    "clear releases an exhausted coroutine's execution state");
		Require(Session.LoadSource("void delayed() { yield; }", "coroutine-delayed.vs").bSuccess &&
		        Session.SetDebugBridge(std::make_shared<FSlowStart>()),
		    "load a coroutine with a synchronous start hook");
		Session.SetExecutionLimits({0, 50});
		FCoroutineHandle Delayed;
		Step = Session.StartCoroutine("delayed", {}, Delayed);
		Require(Step.State == ECoroutineState::Failed &&
		        Step.Execution.Error.MessageId == "diag.execution_time_limit_exceeded" && !Session.RequiresReset(),
		    "the relative deadline includes time spent preparing a coroutine");
	}
}

int main(int Argc, char** Argv)
{
	try
	{
		std::shared_ptr<const VeroScript::IJitBackendFactory> Factory;
		std::shared_ptr<const VeroScript::IVmBackendFactory> VmFactory;
		for (int Index = 1; Index < Argc; Index += 2)
		{
			Require(Index + 1 < Argc, "missing backend file");
			std::string Error;
			const std::string_view Kind = Argv[Index];
			const std::string_view Path = Argv[Index + 1];
			if (Kind == "--jit")
			{
				Factory = VeroScript::LoadJitBackend(Path, Error);
				Require(!!Factory, Error);
			}
			else
			{
				Require(Kind == "--vm", "unknown backend option");
				VmFactory = VeroScript::LoadVmBackend(Path, Error);
				Require(!!VmFactory, Error);
			}
		}
		Check(VeroScript::EExecutionBackend::Vm, Factory, VmFactory);
		Check(VeroScript::EExecutionBackend::Mixed, Factory, VmFactory);
		if (Factory)
		{
			Check(VeroScript::EExecutionBackend::Jit, Factory, VmFactory);
		}
		return 0;
	}
	catch (const std::exception& Error)
	{
		std::cerr << Error.what() << '\n';
		return 1;
	}
}
