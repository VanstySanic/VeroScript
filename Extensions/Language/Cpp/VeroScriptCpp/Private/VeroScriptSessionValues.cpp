// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptSession.h"
#include "VeroScriptContainerOrigin.h"
#include "VeroScriptValueGraphInternal.h"
#include "VeroScriptVm.h"
#include "VeroScriptVariant.h"
#include "VeroScriptHotReloadInternal.h"
#include "VeroScriptRuntime.h"
#include "VeroScriptHost.h"
#include "VeroScriptModuleMeta.h"
#include "VeroScriptEngineInternal.h"
#include "ExecutionSupport/VeroScriptExecutionCleanup.h"
#include <algorithm>
#include <sstream>

namespace VeroScript
{
	bool VeroScriptSession::ObserveContainerField(const FObjectHandle& Object, const std::string_view FieldName,
	    std::string& Error)
	{
		if (std::this_thread::get_id() != OwnerThreadId || bRunning || PendingHotReloadRollback || RequiresReset() ||
		    !Module || !Object || Object->ProgramOwner != ProgramOwner || Object->bDestroyed ||
		    Object->bDestroying || Object->bConstructionIncomplete)
		{
			Error = "observing a container requires a live object and an idle session owner";
			return false;
		}
		std::uint16_t Type = 0;
		if (ModuleMeta::FindTypeIndex(*Module, Object->GetTypeName(), Type) &&
		    Module->Types[Type].Name == Object->GetTypeName() && Module->Types[Type].Fields.size() == Object->Fields.size())
		{
			const auto& Fields = Module->Types[Type].Fields;
			for (std::size_t Index = 0; Index < Fields.size() && Index < Object->Fields.size(); ++Index)
			{
				if (Fields[Index].Name != FieldName)
				{
					continue;
				}
				const auto* Value = UnwrapClosureReferenceCell(&Object->Fields[Index]);
				if (auto* Origin = Value ? SharedContainerOrigin(*Value) : nullptr)
				{
					if (const auto PreviousOwner = Origin->Object.lock(); Origin->bObservedIdentity && PreviousOwner &&
					    (PreviousOwner != Object || Origin->FieldIndex != Index))
					{
						Error = "container already has an observed field owner";
						return false;
					}
					*Origin = {Object, static_cast<std::uint16_t>(Index), false, true};
					Error.clear();
					return true;
				}
				break;
			}
		}
		Error = "field does not contain an observable shared container";
		return false;
	}

	bool VeroScriptSession::RemapHostKeyIdentity(const FHostObjectHandle& Current,
	    const FHostObjectHandle& Replacement, std::string& Error)
	{
		if (std::this_thread::get_id() != OwnerThreadId || bRunning || bCompiling || bCleaningUp ||
		    PendingHotReloadRollback || HasActiveCoroutines() || RequiresReset() || !Module)
		{
			Error = "host key remapping requires an idle session owner";
			return false;
		}
		return RemapHostKeyIdentities({{Current, Replacement}}, Error);
	}

	bool VeroScriptSession::RemapHostKeyIdentities(const std::vector<FReloadHostKeyReplacement>& Replacements,
	    std::string& Error)
	{
		Error.clear();
		struct FRemapScope
		{
			bool& Running;
			explicit FRemapScope(bool& Flag) : Running(Flag) { Running = true; }
			~FRemapScope() { Running = false; }
		} Scope(bRunning);
		std::unordered_map<FHostObjectHandle, FHostObjectHandle, FHostObjectKeyHash, FHostObjectKeyEqual> Keys;
		for (const auto& [Current, Replacement] : Replacements)
		{
			const auto* Type = Current ? EffectiveBindings().FindType(Current->TypeName) : nullptr;
			if (!Type || !Replacement || Current->TypeId != Type->Id.Value || Current->TypeId != Replacement->TypeId ||
			    Current->TypeName != Replacement->TypeName ||
			    Current->GenericTemplateId != Replacement->GenericTemplateId ||
			    Current->GenericTypeArguments != Replacement->GenericTypeArguments ||
			    Current->ProviderIdentity.owner_before(Replacement->ProviderIdentity) ||
			    Replacement->ProviderIdentity.owner_before(Current->ProviderIdentity) ||
			    Current->HashCallback != Replacement->HashCallback ||
			    Current->HashUserData != Replacement->HashUserData ||
			    Current->EqualsCallback != Replacement->EqualsCallback ||
			    Current->EqualsUserData != Replacement->EqualsUserData ||
			    !HostObjectMatchesType(Current, Type->Name) || !HostObjectMatchesType(Replacement, Type->Name))
			{
				Error = "host key replacement must use the same registered type and key protocol";
				return false;
			}
			if (Current->ProviderIdentity &&
			    (Current->ProviderIdentity.owner_before(Type->ProviderIdentity) ||
			        Type->ProviderIdentity.owner_before(Current->ProviderIdentity)))
			{
				Error = "host key belongs to a different binding provider";
				return false;
			}
			if (Current != Replacement && !Keys.emplace(Current, Replacement).second)
			{
				Error = "host key replacement contains duplicate source keys";
				return false;
			}
		}
		if (Keys.empty()) return true;
		const auto RejectCollision = [&](const FHostObjectHandle& Current, const FHostObjectHandle& Replacement)
		{
			const FHostObjectKeyHash Hash;
			Error = "host key remapping conflicts for " + (Current ? Current->TypeName : std::string("null")) +
			    " (old hash " + std::to_string(Hash(Current)) +
			    ", new hash " + std::to_string(Hash(Replacement)) + ")";
			return false;
		};
		const auto Select = [&](const FHostObjectHandle& Key) -> const FHostObjectHandle&
		{
			const auto Found = Keys.find(Key);
			return Found == Keys.end() ? Key : Found->second;
		};
		const auto Replaces = [&](const FHostObjectHandle& Key) { return Select(Key) != Key; };
		std::vector<std::function<void()>> Publish;
		const auto PrepareMap = [&](const auto& Map)
		{
			auto& Entries = Map->HostEntries;
			if (std::none_of(Entries.begin(), Entries.end(), [&](const auto& Entry) { return Replaces(Entry.first); }))
			{
				return true;
			}
			std::decay_t<decltype(Entries)> Rebuilt;
			Rebuilt.reserve(Entries.size());
			for (const auto& Entry : Entries)
			{
				const auto& Key = Select(Entry.first);
				if (!Rebuilt.emplace(Key, Entry.second).second) return RejectCollision(Entry.first, Key);
			}
			if constexpr (std::is_same_v<std::decay_t<decltype(Map)>, FOrderedMapHandle>)
			{
				auto Order = Map->HostKeyOrder;
				for (auto& Key : Order)
				{
					Key = Select(Key);
				}
				Publish.emplace_back([Map, Rebuilt = std::move(Rebuilt), Order = std::move(Order)]() mutable
				{
					Map->HostEntries.swap(Rebuilt);
					Map->HostKeyOrder.swap(Order);
				});
			}
			else
			{
				Publish.emplace_back([Map, Rebuilt = std::move(Rebuilt)]() mutable
				{
					Map->HostEntries.swap(Rebuilt);
				});
			}
			return true;
		};
		std::unordered_set<const void*> Indexed;
		const auto Visit = [&](const FValue& Value, const void* Identity) -> bool
		{
			if (!Identity || (!std::holds_alternative<FMapHandle>(Value) &&
			    !std::holds_alternative<FOrderedMapHandle>(Value) && !std::holds_alternative<FSetHandle>(Value)) ||
			    !Indexed.insert(Identity).second)
			{
				return true;
			}
			if (const auto* Map = std::get_if<FMapHandle>(&Value)) return PrepareMap(*Map);
			if (const auto* Map = std::get_if<FOrderedMapHandle>(&Value)) return PrepareMap(*Map);
			const auto& Set = std::get<FSetHandle>(Value);
			auto& Elements = Set->HostElements;
			if (std::none_of(Elements.begin(), Elements.end(), Replaces)) return true;
			std::decay_t<decltype(Elements)> Rebuilt;
			Rebuilt.reserve(Elements.size());
			for (const auto& Element : Elements)
			{
				const auto& Key = Select(Element);
				if (!Rebuilt.insert(Key).second) return RejectCollision(Element, Key);
			}
			Publish.emplace_back([Set, Rebuilt = std::move(Rebuilt)]() mutable
			{
				Set->HostElements.swap(Rebuilt);
			});
			return true;
		};
		const bool bPreparing = PendingHotReloadRollback && PendingHotReloadRollback->bDeferPublication;
		auto Roots = bPreparing ? HotReloadState->ExternalRoots : ValueRoots->SnapshotLiveValues();
		if (HotReloadState)
		{
			Roots.insert(Roots.end(), HotReloadState->Globals.begin(), HotReloadState->Globals.end());
		}
		if (!bPreparing)
		{
			const std::lock_guard<std::mutex> Lock(RetainedCallableMutex);
			for (const auto& Entry : RetainedCallables)
			{
				Roots.emplace_back(Entry.second.Callable);
			}
		}
		std::unordered_set<const void*> Seen;
		for (const auto& Root : Roots)
		{
			if (!ValueGraphInternal::Visit(Root, Visit, Seen))
			{
				if (Error.empty())
				{
					Error = "host key remapping value graph exceeds the traversal limit";
				}
				return false;
			}
		}
		// No callbacks or fallible checks follow the first swap.
		for (const auto& Apply : Publish)
		{
			Apply();
		}
		return true;
	}

	VeroScriptSession::FWeakSlotScope::FWeakSlotScope(
	    VeroScriptVm& InVm, FHotReloadState* State, VeroScriptVm* InActiveVm)
	    : Vm(InVm), ActiveVm(InActiveVm)
	{
		if (ActiveVm)
		{
			Vm.WeakTargets.swap(ActiveVm->WeakTargets);
		}
		else if (State)
		{
			if (!State->WeakReferences)
			{
				State->WeakReferences = std::make_shared<std::vector<VeroScriptVm::FWeakTarget>>();
			}
			Persistent = State->WeakReferences;
			Vm.WeakTargets.swap(*std::static_pointer_cast<std::vector<VeroScriptVm::FWeakTarget>>(Persistent));
		}
	}
	VeroScriptSession::FWeakSlotScope::~FWeakSlotScope()
	{
		if (ActiveVm)
		{
			Vm.WeakTargets.swap(ActiveVm->WeakTargets);
		}
		else if (Persistent)
		{
			Vm.WeakTargets.swap(*std::static_pointer_cast<std::vector<VeroScriptVm::FWeakTarget>>(Persistent));
		}
	}
	VeroScriptSession::FValueOperationScope::FValueOperationScope(VeroScriptVm& InVm, FHotReloadState* InState)
	    : Vm(InVm), State(InState), WeakSlots(InVm, InState)
	{
		// Copy/assignment hooks can call script. Borrow the complete persistent
		// storage without running module initialization again.
		if (State)
		{
			Vm.Globals.swap(State->Globals);
			Vm.LocalStatics.swap(State->LocalStatics);
		}
	}
	VeroScriptSession::FValueOperationScope::~FValueOperationScope()
	{
		if (State)
		{
			Vm.LocalStatics.swap(State->LocalStatics);
			Vm.Globals.swap(State->Globals);
		}
	}
	VeroScriptSession::FValueSafePoint::FValueSafePoint(VeroScriptSession& In,
	    const std::vector<FValue>* InArguments, const FValue* InReturn, const FObjectHandle* InObject)
	    : Session(In), Arguments(InArguments), Return(InReturn), Object(InObject), Previous(In.ActiveValueSafePoint)
	{
		if (Session.PendingHotReloadRollback)
		{
			PendingReloadOperation = Session.ReloadStatus.OperationId;
		}
		if (!Previous && !Session.bRunning && !Session.bCleaningUp)
		{
			Session.ActiveExecutionCleanup.reset();
		}
		Session.ActiveValueSafePoint = this;
		try
		{
			if (!Session.DrainValueRoots(Error) && Error.empty())
			{
				Error = "external value cleanup failed";
			}
		}
		catch (...)
		{
			Session.ActiveValueSafePoint = Previous;
			throw;
		}
	}
	VeroScriptSession::FValueSafePoint::~FValueSafePoint() noexcept
	{
		if (!bFinished)
		{
			try
			{
				std::string Failure;
				Session.DrainValueRoots(Failure);
			}
			catch (...)
			{
			}
		}
		Session.ActiveValueSafePoint = Previous;
	}
	FRunResult VeroScriptSession::FValueSafePoint::Finish(FRunResult Result)
	{
		bFinished = true;
		const bool bDrained = Ready() && Session.DrainValueRoots(Error);
		if (!bDrained && (Result.bSuccess || Result.Error.Message.empty()))
		{
			Result.bSuccess = false;
			Result.ExitCode = 1;
			Result.bExitRequested = false;
			Result.Error = {};
			if (Session.ActiveExecutionCleanup)
			{
				Result.Error = Session.ActiveExecutionCleanup->Primary;
			}
			else
			{
				Result.Error.Message = Error.empty() ? "external value cleanup failed" : Error;
				Result.Error.Location.FileLabel = "<value-cleanup>";
			}
			Result.Diagnostics = {Result.Error};
			FHostStreamBridge Bridge(Session.Host);
			EngineInternal::WriteError(Bridge.ErrorStream(), Result.Error);
		}
		if (Session.ActiveExecutionCleanup)
		{
			const auto Append = [&](const FScriptError& Diagnostic)
			{
				if (std::none_of(Result.Diagnostics.begin(), Result.Diagnostics.end(), [&](const FScriptError& Existing)
				{
					return Existing.MessageId == Diagnostic.MessageId && Existing.Message == Diagnostic.Message;
				}))
				{
					Result.Diagnostics.push_back(Diagnostic);
				}
			};
			Append(Session.ActiveExecutionCleanup->Primary);
			for (const auto& Diagnostic : Session.ActiveExecutionCleanup->Diagnostics)
			{
				Append(Diagnostic);
			}
			if (Session.RequiresReset())
			{
				Append(MakeDiagnostic("diag.execution_state_reset_required"));
			}
		}
		if (PendingReloadOperation != 0 && PendingReloadOperation == Session.ReloadStatus.OperationId &&
		    Session.ReloadStatus.State == EReloadState::Applied && !Result.bSuccess)
		{
			Session.ReloadStatus.State = Session.RequiresReset() ? EReloadState::ResetRequired : EReloadState::AppliedWithErrors;
		}
		return Result;
	}
	bool VeroScriptSession::RetainValue(const FValue& Value, FValueRoot& Output, std::string& Error)
	{
		return RetainValueImpl(Value, Output, Error, false);
	}

	bool VeroScriptSession::RetainMigratableValue(const FValue& Value, FValueRoot& Output, std::string& Error)
	{
		return RetainValueImpl(Value, Output, Error, true);
	}

	bool VeroScriptSession::RetainValueImpl(const FValue& Value, FValueRoot& Output, std::string& Error, const bool Migratable)
	{
		if (HasPreparedReload() || (PendingHotReloadRollback && ValueRequiresOwner(Value)))
		{
			Error = "cannot export module values before replacement initialization commits";
			return false;
		}
		if (bCleaningUp && ValueRequiresOwner(Value))
		{
			Error = "cannot export module values during final graph cleanup";
			return false;
		}
		if (!VisitValueGraph(Value, [&](const FValue& V, const void*)
		{
			if (const auto* H = std::get_if<FObjectHandle>(&V); H && *H)
			{
				return (*H)->ProgramOwner == ProgramOwner && !(*H)->bDestroyed && !(*H)->bDestroying;
			}
			if (const auto* H = std::get_if<FFunctionHandle>(&V); H && *H)
			{
				return (*H)->ProgramOwner == ProgramOwner && (*H)->ProgramGeneration == ProgramGeneration;
			}
			if (Variant::IsVariant(V)) return Variant::ValidateSource(V, ProgramOwner, ProgramGeneration, Error);
			return true;
		}))
		{
			if (Error.empty())
			{
				Error = "cannot retain a foreign, destroyed or excessively nested value";
			}
			return false;
		}
		return Migratable ? ValueRoots->RetainForMigration(Value, Output, Error) : ValueRoots->Retain(Value, Output, Error);
	}

	bool VeroScriptSession::DrainValueRoots(std::string& Error)
	{
		if (bRunning || HasPreparedReload()) return true;
		return ValueRoots->Drain([this, &Error](auto& Values, const auto& Keep)
		{
			return CleanValueRoots(Values, Keep, &Error);
		}, Error);
	}

	bool VeroScriptSession::MakeVariant(std::string_view TypeName, const FValue& Payload, FValue& Output, std::string& Error)
	{
		if (HasPreparedReload())
		{
			Error = MakePreparedReloadResult().Error.Message;
			return false;
		}
		if (!ValueRoots->IsOpen() || !ValueRoots->IsOwnerThread())
		{
			Error = "variant session is closed or accessed from another thread";
			return false;
		}
		const bool WasRunning = bRunning;
		bRunning = true;
		struct FRestore
		{
			bool& Flag;
			bool Old;
			~FRestore()
			{
				Flag = Old;
			}
		} Restore{bRunning, WasRunning};
		// Callback boxing must not lease globals away from an active execution.
		// Idle value copies use the same persistent context as assignment hooks.
		const auto PinnedModule = Module;
		FValueRoot Staging;
		if (!ValueRoots->Reserve(Staging, Error)) return false;
		FBytecodeModule Empty;
		FHostStreamBridge Bridge(Host);
		VeroScriptVm Vm(Bridge.OutputStream(), InputStreamOrCin(), Bridge.ErrorStream(), VmExecutionDomain, ProgramOwner);
		if (!ConfigureExecutionVm(Vm))
		{
			Error = Vm.GetError().Message;
			return false;
		}
		FValueOperationScope ValueScope(Vm, WasRunning ? nullptr : HotReloadState.get());
		FValue Prepared;
		if (!Vm.MakeVariant(PinnedModule ? *PinnedModule : Empty, TypeName, Payload, Prepared, &EffectiveBindings().GetNativeFunctions()))
		{
			Error = Vm.GetError().Message;
			return false;
		}
		const bool Dependent = ValueRequiresOwner(Prepared);
		FValue BoxCopy = Prepared; // box handle only; no payload clone or allocation
		if (!ValueRoots->CommitReserved(Staging, Prepared, Error)) return false;
		if (Dependent && !ValueRoots->IsOpen())
		{
			Error = "value owner closed while boxing";
			return false;
		}
		Output = std::move(BoxCopy);
		return true;
	}

	bool VeroScriptSession::CleanValueRoots(std::vector<FValue>& Values, const std::vector<FValue>& Keep,
	    std::string* Error, std::vector<FValue>* ActiveGlobals, VeroScriptVm* ActiveVm) const
	{
		if (!Module)
		{
			Values.clear();
			return true;
		}
		const bool WasRunning = bRunning;
		bRunning = true;
		const bool WasCleaning = bCleaningUp;
		bCleaningUp = true;
		struct FRestore
		{
			bool& Flag;
			bool Old;
			~FRestore()
			{
				Flag = Old;
			}
		} Restore{bRunning, WasRunning};
		FRestore CleanupRestore{bCleaningUp, WasCleaning};
		std::vector<FValue> Live = Keep;
		AppendRollbackKeepValues(Live);
		CollectCoroutineRoots(Live);
		// An exported wrapper can retire inside a callback while the current
		// call still uses its arguments/receiver or is returning the same graph.
		// Keep those borrowed values until the caller can register its result.
		for (auto* Scope = ActiveValueSafePoint; Scope; Scope = Scope->Previous)
		{
			if (Scope->Arguments)
			{
				Live.insert(Live.end(), Scope->Arguments->begin(), Scope->Arguments->end());
			}
			if (Scope->Return)
			{
				Live.push_back(*Scope->Return);
			}
			if (Scope->Object && *Scope->Object)
			{
				Live.emplace_back(*Scope->Object);
			}
		}
		if (ActiveGlobals && HotReloadState)
		{
			Live.insert(Live.end(), HotReloadState->Globals.begin(), HotReloadState->Globals.end());
		}
		{
			std::lock_guard<std::mutex> Lock(RetainedCallableMutex);
			for (const auto& Entry : RetainedCallables)
			{
				Live.emplace_back(Entry.second.Callable);
			}
		}
		FHostStreamBridge Bridge(Host);
		VeroScriptVm Vm(Bridge.OutputStream(), InputStreamOrCin(), Bridge.ErrorStream(), VmExecutionDomain, ProgramOwner);
		if (!ConfigureExecutionVm(Vm))
		{
			if (Error && Error->empty())
			{
				*Error = Vm.GetError().Message;
			}
			return false;
		}
		if (ActiveVm && ActiveVm->ExecutionCleanup)
		{
			Vm.ExecutionCleanup = ActiveVm->ExecutionCleanup;
			Vm.bBorrowedExecutionCleanup = true;
		}
		Vm.bNativeRetentionAllowed = false;
		Vm.NativeValueRoots.reset();
		Vm.NativeRootCleanup = {};
		const FWeakSlotScope WeakSlots(Vm, HotReloadState.get(), ActiveVm);
		if (ActiveVm)
		{
			auto Limits = ActiveVm->ExecutionLimits;
			if (Limits.MaxInstructions)
			{
				Limits.MaxInstructions = ActiveVm->ExecutionGovernance.ExecutedInstructions < Limits.MaxInstructions
				    ? Limits.MaxInstructions - ActiveVm->ExecutionGovernance.ExecutedInstructions
				    : 1;
			}
			Vm.SetExecutionLimits(Limits);
			Vm.SetExecutionDeadline(std::min(ActiveVm->ExternalExecutionDeadline, ActiveVm->ExecutionGovernance.Deadline));
			Vm.SetExecutionCheck(ActiveVm->ExternalExecutionCheck);
		}
		FHotReloadState Current;
		if (ActiveGlobals)
		{
			Current.Globals.resize(ActiveGlobals->size());
			for (std::size_t I = 0; I < ActiveGlobals->size(); ++I)
			{
				Current.Globals[I].swap((*ActiveGlobals)[I]);
			}
			if (ActiveVm)
			{
				Current.LocalStatics.swap(ActiveVm->LocalStatics);
			}
		}
		struct FRestoreStorage
		{
			std::vector<FValue>* Active;
			std::vector<FValue>& Values;
			std::shared_ptr<FLocalStaticState>* ActiveStatics;
			std::shared_ptr<FLocalStaticState>& Statics;
			~FRestoreStorage()
			{
				if (Active)
				{
					for (std::size_t I = 0; I < Active->size(); ++I)
					{
						(*Active)[I] = std::move(Values[I]);
					}
				}
				if (ActiveStatics)
				{
					ActiveStatics->swap(Statics);
				}
			}
		} RestoreStorage{ActiveGlobals, Current.Globals, ActiveGlobals && ActiveVm ? &ActiveVm->LocalStatics : nullptr,
		    Current.LocalStatics};
		const bool Ok = Vm.DiscardExternalValues(*Module, Values, Live, &EffectiveBindings().GetNativeFunctions(),
		    ActiveGlobals ? &Current : HotReloadState.get());
		if (ActiveVm && Vm.ExecutionCleanup)
		{
			ActiveVm->ExecutionCleanup = Vm.ExecutionCleanup;
			if (!Ok)
			{
				ActiveVm->bHasError = true;
				ActiveVm->Error = Vm.GetError();
			}
		}
		if (!Ok && Error && Error->empty())
		{
			*Error = Vm.GetError().Message;
		}
		if (ActiveVm && !ActiveVm->ExecutionGovernance.Charge(Vm.GetExecutedInstructionCount(), ActiveVm->ExecutionLimits.MaxInstructions))
		{
			if (!ActiveVm->bHasError)
			{
				ActiveVm->ReportError("execution instruction limit exceeded");
			}
			return false;
		}
		return Ok;
	}

	void VeroScriptSession::AppendRollbackKeepValues(std::vector<FValue>& Keep) const
	{
		if (!PendingHotReloadRollback) return;
		const auto& Rollback = *PendingHotReloadRollback;
		// The live graph is mutated in place during replacement initialization.
		// Old values removed from it still belong to the undo journal and must
		// survive any forced graph cleanup until rollback has restored them.
		const auto Append = [&Keep](const auto& Values)
		{
			Keep.insert(Keep.end(), Values.begin(), Values.end());
		};
		Append(Rollback.PreviousState.Globals);
		Append(Rollback.PreviousState.ExternalRoots);
		Append(Rollback.RetiredRoots);
		for (const auto& Undo : Rollback.Objects)
		{
			Append(Undo.Fields);
		}
		for (const auto& Undo : Rollback.Functions)
		{
			Append(Undo.Captures);
			if (Undo.CapturedThis)
			{
				Keep.emplace_back(Undo.CapturedThis);
			}
		}
		for (const auto& Undo : Rollback.DynamicArrays)
		{
			Append(Undo.Value.Elements);
		}
		for (const auto& Undo : Rollback.Queues)
		{
			Append(Undo.Value.Elements);
		}
		for (const auto& Undo : Rollback.Stacks)
		{
			Append(Undo.Value.Elements);
		}
		for (const auto& Undo : Rollback.Deques)
		{
			Append(Undo.Value.Elements);
		}
		const auto AppendEntries = [&Keep](const auto& Entries)
		{
			for (const auto& Entry : Entries)
			{
				Keep.push_back(Entry.second);
			}
		};
		const auto AppendMap = [&AppendEntries, &Keep](const auto& Map)
		{
			AppendEntries(Map.IntEntries);
			AppendEntries(Map.UIntEntries);
			AppendEntries(Map.Int64Entries);
			AppendEntries(Map.UInt64Entries);
			AppendEntries(Map.StrEntries);
			AppendEntries(Map.WStrEntries);
			AppendEntries(Map.EnumEntries);
			AppendEntries(Map.HostEntries);
			if (Map.ObjectEntries)
			{
				for (const auto& Entry : *Map.ObjectEntries)
				{
					Keep.emplace_back(Entry.first);
				}
				AppendEntries(*Map.ObjectEntries);
			}
			if (Map.StructEntries)
			{
				for (const auto& Bucket : Map.StructEntries->Buckets)
				{
					for (const auto& Entry : Bucket.second)
					{
						if (!Entry) continue;
						if (Entry->Key) Keep.emplace_back(Entry->Key);
						if (Entry->ValueCell) Keep.push_back(Entry->ValueCell->Value);
					}
				}
			}
		};
		for (const auto& Undo : Rollback.Maps)
		{
			AppendMap(Undo.Value);
		}
		for (const auto& Undo : Rollback.OrderedMaps)
		{
			AppendMap(Undo.Value);
		}
		for (const auto& Undo : Rollback.Sets)
		{
			if (Undo.Value.ObjectElements)
			{
				for (const auto& Key : *Undo.Value.ObjectElements)
				{
					Keep.emplace_back(Key);
				}
			}
			if (Undo.Value.StructElements)
			{
				for (const auto& Bucket : Undo.Value.StructElements->Buckets)
				{
					for (const auto& Key : Bucket.second)
					{
						if (Key) Keep.emplace_back(Key);
					}
				}
			}
		}
	}

	bool VeroScriptSession::PrepareValueRootReplacement(std::string& Error, const bool AllowMigration,
	    const bool bPreserveGeneration)
	{
		if (!DrainValueRoots(Error) || ValueRoots->HasExternalRoots(!AllowMigration)) return false;
		return bPreserveGeneration || (ValueRoots->InvalidateGeneration(Error) && DrainValueRoots(Error));
	}

	bool VeroScriptSession::CollectPreparedReloadIdentities(std::unordered_set<const void*>& Keep,
	    const bool bAfterCandidateCleanup) const
	{
		std::unordered_set<const void*> Seen;
		const auto Record = [&](const FValue& Value, const void* Identity)
		{
			if (bAfterCandidateCleanup)
			{
				// Cleanup cannot leave a destroyed receiver in the published graph.
				const auto* Object = std::get_if<FObjectHandle>(&Value);
				if (Object && *Object && ((*Object)->bDestroyed || (*Object)->bDestroying)) return false;
			}
			if (Identity)
			{
				Keep.insert(Identity);
			}
			return true;
		};
		const auto Collect = [&](const auto& Values)
		{
			return std::all_of(Values.begin(), Values.end(), [&](const FValue& Value)
			{
				return ValueGraphInternal::Visit(Value, Record, Seen);
			});
		};
		if (!HotReloadState || !Collect(HotReloadState->Globals) ||
		    !(bAfterCandidateCleanup ? Collect(ValueRoots->SnapshotLiveValues()) : Collect(HotReloadState->ExternalRoots)))
		{
			return false;
		}
		const std::lock_guard<std::mutex> Lock(RetainedCallableMutex);
		for (const auto& Entry : RetainedCallables)
		{
			if (Entry.second.Generation == ProgramGeneration &&
			    !ValueGraphInternal::Visit(FValue{Entry.second.Callable}, Record, Seen))
			{
				return false;
			}
		}
		return true;
	}

	bool VeroScriptSession::SettleMigratableRoots(const bool Applied, std::string& Error, const bool bDeferOldCleanup)
	{
		auto* Values = Applied && HotReloadState ? &HotReloadState->ExternalRoots : nullptr;
		auto* Retired = Applied && bDeferOldCleanup ? &PendingHotReloadRollback->RetiredRoots : nullptr;
		if (!ValueRoots->CompleteMigration(PendingMigratableRoots, Values, Retired, Error))
		{
			bExecutionResetRequired = true;
			return false;
		}
		PendingMigratableRoots.clear();
		if (HotReloadState)
		{
			if (Applied && !bDeferOldCleanup && !HotReloadState->ExternalRoots.empty())
			{
				const auto Live = ValueRoots->SnapshotLiveValues();
				if (!CleanValueRoots(HotReloadState->ExternalRoots, Live, &Error))
				{
					bExecutionResetRequired = true;
					return false;
				}
			}
			HotReloadState->ExternalRoots.clear();
		}
		return true;
	}
}
