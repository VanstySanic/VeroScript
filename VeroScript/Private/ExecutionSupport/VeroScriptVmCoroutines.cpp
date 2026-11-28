// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptVm.h"
#include "VeroScriptCoroutineInternal.h"
#include "VeroScriptDebugger.h"
#include "VeroScriptHotReloadInternal.h"
#include "VeroScriptStandardLibraryServices.h"

namespace VeroScript
{
	std::shared_ptr<const std::vector<std::uint8_t>> FCoroutineExecution::BuildSuspensionIndex(const FBytecodeModule& Module)
	{
		// Indirect calls have no single proven target. Keep their callers in
		// resumable frames, and continue compiling independently proven callees.
		std::vector<std::vector<std::size_t>> Callers(Module.Functions.size());
		std::vector<std::size_t> Work;
		auto Suspension = std::make_shared<std::vector<std::uint8_t>>(Module.Functions.size());
		const auto Mark = [&](std::size_t Index)
		{
			if ((*Suspension)[Index]) return;
			(*Suspension)[Index] = 1;
			Work.push_back(Index);
		};
		for (std::size_t Index = 0; Index < Module.Functions.size(); ++Index)
		{
			const auto& Code = Module.Functions[Index].Code;
			for (std::size_t Ip = 0; Ip < Code.size();)
			{
				const auto Op = static_cast<EOpcode>(Code[Ip]);
				const auto Size = Bytecode::InstructionSize(Op);
				if (!Size || Size > Code.size() - Ip)
				{
					Mark(Index);
					break;
				}
				if (Op == EOpcode::SuspendYield || Op == EOpcode::SuspendAwait ||
				    Op == EOpcode::CallMethod || Op == EOpcode::CallIndirect)
				{
					Mark(Index);
				}
				if (Op == EOpcode::Call || Op == EOpcode::CallBoundMethod)
				{
					const auto Target = Bytecode::ReadU16LE(Code.data() + Ip + 1);
					if (Target < Callers.size())
					{
						Callers[Target].push_back(Index);
					}
				}
				Ip += Size;
			}
		}
		for (std::size_t Position = 0; Position < Work.size(); ++Position)
		{
			for (const auto Caller : Callers[Work[Position]])
			{
				Mark(Caller);
			}
		}
		return Suspension;
	}

	FCoroutineExecution::~FCoroutineExecution()
	{
		ReleaseWait();
	}

	void FCoroutineExecution::ReleaseWait() noexcept
	{
		if (Task)
		{
			Task->Waiting = false;
		}
		Task.reset();
		Channel.reset();
	}

	bool VeroScriptVm::MaySuspend(const std::uint16_t Function) const noexcept
	{
		const auto& Index = *Coroutine->SuspendableFunctions;
		return Function >= Index.size() || Index[Function] != 0;
	}

	bool VeroScriptVm::StartCoroutineExecution(const FBytecodeModule& Module,
	    const std::uint16_t Function, const std::vector<FValue>& Arguments,
	    FHotReloadState& State, const std::vector<FNativeFunction>& Natives, FValue& Return,
	    std::shared_ptr<const std::vector<std::uint8_t>> SuspensionIndex)
	{
		if (Function >= Module.Functions.size() || BytecodeFunctionHasRefParams(Module.Functions[Function]))
		{
			ReportError("coroutine entries require value parameters");
			return false;
		}
		Coroutine = std::make_unique<FCoroutineExecution>(std::move(SuspensionIndex), Function);
		SetPreferredJitFunction(Function);
		return ExecuteResolvedFreeFunction(Module, Function, Arguments, &State, &Natives,
		    &Return, nullptr, nullptr);
	}

	void VeroScriptVm::ParkCoroutine(FHotReloadState& State)
	{
		State.LocalStatics = LocalStatics;
		CaptureHotReloadState(State, *ActiveModule, Globals, ProgramGeneration, JitProgramOwner);
		if (Debugger)
		{
			Debugger->DetachVm();
		}
		bNativeRootExecutionActive = false;
	}

	bool VeroScriptVm::SuspendCoroutine(const EOpcode Opcode, const std::uint16_t Operand)
	{
		if (!Coroutine)
		{
			ReportErrorId("diag.coroutine_requires_driver");
			return false;
		}
		if (!Coroutine->bEnabled || VmEntryDepth != 1 || ActiveJitCallDepth || StopFrameDepth ||
		    NativeValueScope || ObjectLifetimeScope || LanguageCopyDepth || ExecutionCleanup ||
		    Frames.empty() || bHotReloadModuleInitializing || bDemandGlobalInitializing)
		{
			ReportErrorId("diag.coroutine_invalid_context");
			return false;
		}
		for (const auto& Frame : Frames)
		{
			if (!Frame.Function || Frame.Function->bConstexpr || Frame.bExpressionEval || !Frame.FinallyContinuations.empty() ||
			    (Frame.ThisObject && (Frame.ThisObject->bConstructionIncomplete || Frame.ThisObject->bDestroying)))
			{
				ReportErrorId("diag.coroutine_invalid_context");
				return false;
			}
			for (const auto& Initializer : Frame.Function->LocalStaticInitializers)
			{
				if (Frame.InstructionPointer > Initializer.BeginOffset &&
				    Frame.InstructionPointer <= Initializer.EndOffset)
				{
					ReportErrorId("diag.coroutine_invalid_context");
					return false;
				}
			}
		}
		if (Opcode == EOpcode::SuspendYield)
		{
			if (Operand > 1)
			{
				ReportErrorId("diag.coroutine_invalid_yield");
				return false;
			}
			if (Operand != 0)
			{
				FValue Value = Pop();
				const auto* Storage = ResolveRefStorage(Value);
				if (bHasError || !Storage)
				{
					if (!bHasError)
					{
						ReportErrorId("diag.coroutine_invalid_yield");
					}
					(void)ReleaseValue(Value, {});
					return false;
				}
				Coroutine->Yielded = Storage == &Value ? std::move(Value) : *Storage;
				if (!ReleaseValue(Value, {}) || bExitRequested || bHasPendingScriptException) return false;
			}
			Coroutine->bYieldHasValue = Operand != 0;
			bCoroutineSuspended = true;
			return true;
		}

		FValue Value = Pop();
		const auto* Storage = ResolveRefStorage(Value);
		const auto* Object = Storage ? std::get_if<FObjectHandle>(Storage) : nullptr;
		StandardLibrary::FTaskLayout Layout;
		if (bHasError || !Object || !*Object || Operand >= ActiveModule->StringPool.size() ||
		    !StandardLibrary::ResolveTaskLayout(*ActiveModule, (*Object)->GetTypeName(), Layout) ||
		    Layout.Id >= (*Object)->Fields.size() || Layout.Result >= (*Object)->Fields.size())
		{
			if (!bHasError)
			{
				ReportErrorId("diag.coroutine_invalid_await");
			}
			(void)ReleaseValue(Value, {});
			return false;
		}
		const FValue& ResultChannel = (*Object)->Fields[Layout.Result];
		auto Task = ResolveTypedTask((*Object)->Fields[Layout.Id], ResultChannel);
		if (!Task || Task->Status != Concurrent::FTypedTaskState::EStatus::Active ||
		    Task->Waiting || !NativeElementTypeNamesEqual(ActiveModule->StringPool[Operand], Task->ElementType))
		{
			if (!bHasError)
			{
				ReportErrorId("diag.coroutine_invalid_await");
			}
			(void)ReleaseValue(Value, {});
			return false;
		}
		Coroutine->Channel = std::get<FChannelHandle>(ResultChannel);
		Task->Waiting = true;
		Coroutine->Task = std::move(Task);
		if (!ReleaseValue(Value, {}) || bExitRequested || bHasPendingScriptException) return false;
		return PollCoroutineTask();
	}

	bool VeroScriptVm::PollCoroutineTask()
	{
		if (!Coroutine->Task) return true;
		using EStatus = Concurrent::FTypedTaskState::EStatus;
		auto& Task = *Coroutine->Task;
		if (Task.Status != EStatus::Active)
		{
			ReportErrorId("diag.stdlib_task", {}, {"awaited task is no longer active"});
			Coroutine->ReleaseWait();
			return false;
		}
		bool bTaskSuccess = false;
		std::string Error;
		if (!Task.Ticket.TryGetResult(bTaskSuccess, Error))
		{
			bCoroutineSuspended = true;
			return true;
		}
		FValue Result;
		bool bLimitExceeded = false;
		if (bTaskSuccess && Coroutine->Channel->ConsumeTaskResult(
		        Result, StandardLibraryLimits.MaxTextBytes, bLimitExceeded))
		{
			Task.Status = EStatus::Consumed;
			Coroutine->ReleaseWait();
			Push(std::move(Result));
			return !bHasError;
		}
		if (bLimitExceeded)
		{
			ReportStandardLibraryResult({StandardLibrary::EServiceStatus::LimitExceeded, 0});
		}
		else
		{
			Task.Status = EStatus::Failed;
			ReportErrorId("diag.stdlib_task", {}, {Error.empty()
			        ? "task finished without exactly one result" : std::move(Error)});
		}
		Coroutine->ReleaseWait();
		return false;
	}
}
