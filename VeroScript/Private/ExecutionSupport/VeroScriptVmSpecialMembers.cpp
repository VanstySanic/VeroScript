// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptVm.h"
#include "NativeSupport/VeroScriptHostValueServices.h"
#include "VeroScriptRuntime.h"
#include "VeroScriptModuleMeta.h"
#include "VeroScriptHostBinding.h"
#include "VeroScriptVmNativeLeaves.h"

#include <algorithm>
#include <unordered_map>

namespace VeroScript
{
	struct FLanguageCopyPlan
	{
		enum class EHooks : std::uint8_t
		{
			Unknown,
			None,
			Required
		};

		FLanguageCopyPlan(const FBytecodeModule& InModule, const std::uint64_t InGeneration,
		    std::weak_ptr<const FBytecodeModule> InOwner = {})
		    : Module(&InModule), Generation(InGeneration), Owner(std::move(InOwner)),
		      Hooks(InModule.Types.size(), EHooks::Unknown)
		{
		}

		const FBytecodeModule* const Module;
		const std::uint64_t Generation;
		const std::weak_ptr<const FBytecodeModule> Owner;
		std::vector<EHooks> Hooks;
	};

	bool VeroScriptVm::DetermineLanguageCopyHooks(const std::uint16_t TypeIndex, bool& bRequiresHooks)
	{
		using EHooks = FLanguageCopyPlan::EHooks;
		const auto& Module = *ActiveModule;
		if (!LanguageCopyPlan || LanguageCopyPlan->Module != &Module || LanguageCopyPlan->Generation != ProgramGeneration)
		{
			if (JitProgramOwner.get() == &Module && JitProgramOwner.use_count() != 0)
			{
				auto& Retained = VmExecutionDomain->LanguageCopyPlan;
				if (!Retained || Retained->Module != &Module || Retained->Generation != ProgramGeneration ||
				    Retained->Owner.owner_before(JitProgramOwner) || JitProgramOwner.owner_before(Retained->Owner))
				{
					Retained = std::make_shared<FLanguageCopyPlan>(Module, ProgramGeneration, JitProgramOwner);
				}
				LanguageCopyPlan = Retained;
			}
			else
			{
				LanguageCopyPlan = std::make_shared<FLanguageCopyPlan>(Module, ProgramGeneration);
			}
		}
		const auto Known = LanguageCopyPlan->Hooks[TypeIndex];
		if (Known != EHooks::Unknown)
		{
			bRequiresHooks = Known == EHooks::Required;
			return true;
		}

		// Charge only the reachable declarations and keep traversal state local.
		// A governance callback may reenter or interrupt this copy at any check.
		const auto Plan = LanguageCopyPlan;
		std::vector<std::uint16_t> Pending{TypeIndex};
		std::vector<bool> Visited(Module.Types.size());
		Visited[TypeIndex] = true;
		struct FFieldDependency
		{
			std::uint16_t TypeIndex = 0xFFFF;
			bool bInterface = false;
		};
		std::unordered_map<std::string_view, FFieldDependency> FieldDependencies;
		const auto RequiresDependencyHooks = [&](const std::uint16_t Index)
		{
			const auto State = Plan->Hooks[Index];
			if (State == EHooks::Unknown && !Visited[Index])
			{
				Visited[Index] = true;
				Pending.push_back(Index);
			}
			return State == EHooks::Required;
		};
		bRequiresHooks = false;
		for (std::size_t I = 0; I < Pending.size() && !bRequiresHooks; ++I)
		{
			if (!ChargeExecutionWork(1)) return false;
			const auto Index = Pending[I];
			const auto& Type = Module.Types[Index];
			if (Type.CopyConstructorIndex != 0xFFFF || Plan->Hooks[Index] == EHooks::Required)
			{
				bRequiresHooks = true;
				break;
			}
			if (Plan->Hooks[Index] == EHooks::None)
			{
				continue;
			}
			for (const auto Base : Type.BaseTypeIndices)
			{
				if (!ChargeExecutionWork(1)) return false;
				bRequiresHooks = RequiresDependencyHooks(Base);
				if (bRequiresHooks)
				{
					break;
				}
			}
			if (bRequiresHooks)
			{
				break;
			}
			for (const auto& Field : Type.Fields)
			{
				if (!ChargeExecutionWork(1)) return false;
				const auto [Entry, bAdded] = FieldDependencies.try_emplace(Field.TypeName);
				auto& Dependency = Entry->second;
				if (bAdded)
				{
					std::string Name = Field.TypeName, Element;
					std::uint32_t Length = 0;
					while (Runtime::ParseNativeArrayType(Name, Element, Length))
					{
						Name.swap(Element);
					}
					std::uint16_t Interface = 0xFFFF;
					Dependency.bInterface = ModuleMeta::FindInterfaceIndex(Module, Name, Interface);
					if (!Dependency.bInterface)
					{
						(void)ModuleMeta::FindTypeIndex(Module, Name, Dependency.TypeIndex);
					}
				}
				bRequiresHooks = Dependency.bInterface ||
				    (Dependency.TypeIndex != 0xFFFF && RequiresDependencyHooks(Dependency.TypeIndex));
				if (bRequiresHooks)
				{
					break;
				}
			}
		}
		if (bRequiresHooks)
		{
			Plan->Hooks[TypeIndex] = EHooks::Required;
		}
		else
		{
			// All visited declarations are hook-free only after the search finishes.
			// Encountering a cycle alone cannot establish that property.
			for (const auto Index : Pending)
			{
				Plan->Hooks[Index] = EHooks::None;
			}
		}
		return true;
	}

	bool VeroScriptVm::CopyConstructFields(const FObjectHandle& Target,
	    const FObjectHandle& Source, const std::uint16_t TypeIndex,
	    const FSourceLocation& Location)
	{
		if (!ActiveModule || TypeIndex >= ActiveModule->Types.size() || !Target || !Source)
		{
			ReportError("invalid copy construction target", Location);
			return false;
		}
		const auto& Type = ActiveModule->Types[TypeIndex];
		if (Target->Fields.size() < Type.Fields.size() || Source->Fields.size() < Type.Fields.size())
		{
			ReportError("copy construction layout mismatch", Location);
			return false;
		}
		for (const auto Base : Type.BaseTypeIndices)
		{
			const auto CompletedBefore = Target->GetCompletedCopyBases().size();
			const auto Ctor = ActiveModule->Types[Base].CopyConstructorIndex;
			if (Ctor != 0xFFFF)
			{
				const auto Depth = Frames.size(), Stack = OperandStack.size();
				FValue Argument = Source;
				if (!CallFunctionAt(Ctor, &Argument, 1, Target, false) || !JitFinishNestedCall(Depth, Stack))
				{
					return false;
				}
				if (bExitRequested) return false;
				(void)Pop();
			}
			else if (!CopyConstructFields(Target, Source, Base, Location))
			{
				return false;
			}
			Target->EditCompletedCopyBases().resize(CompletedBefore);
			Target->EditCompletedCopyBases().push_back(Base);
		}
		if (Type.BaseTypeIndices.empty() && Source->GetHostBase())
		{
			FValue Cloned;
			if (!CopyLanguageValue(FValue{Source->GetHostBase()}, Cloned, Location, true))
			{
				return false;
			}
			const auto* Host = std::get_if<FHostObjectHandle>(&Cloned);
			if (!Host || !*Host)
			{
				ReportError("host base copy failed", Location);
				return false;
			}
			Target->SetHostBase(*Host);
			Target->GetHostBase()->ScriptOwner = Target;
		}
		for (std::size_t I = Type.OwnFieldStartIndex; I < Type.Fields.size(); ++I)
		{
			if (!ChargeExecutionWork(1)) return false;
			// Retain the source owner and reacquire the slot after every user call.
			// A representation snapshot here is a root, never a language copy.
			const FValue SourceValue = FThisFieldRef{Source, static_cast<std::uint16_t>(I)};
			FValue Copy;
			const auto* Empty = std::get_if<std::int32_t>(&Source->Fields.at(I));
			const bool Uninitialized = Empty && *Empty == 0 && std::any_of(Type.Fields[I].DeclMeta.begin(), Type.Fields[I].DeclMeta.end(), [](const auto& Entry)
			{
				return Entry.first == UninitializedPayloadMetaKey;
			});
			if (Uninitialized || Runtime::IsReferenceTypeName(Type.Fields[I].DeclaredTypeName))
			{
				Copy = Source->Fields.at(I);
			}
			else if (!CopyLanguageValue(SourceValue, Copy, Location, true, Type.Fields[I].TypeName))
			{
				return false;
			}
			Target->Fields.at(I) = std::move(Copy);
		}
		return !bHasError && !bHasPendingScriptException;
	}

	bool VeroScriptVm::CopyLanguageValue(const FValue& Value, FValue& Out,
	    const FSourceLocation& Location, const bool bAllowExplicit, const std::string_view DeclaredType)
	{
		// Direct class values retain the handle without cloning subobjects or
		// installing host copy callbacks. Resolve indirect and variant views below.
		if (LanguageCopyDepth < 128 && DeclaredType != "variant" && DeclaredType.find('<') == std::string_view::npos)
		{
			if (const auto* Handle = std::get_if<FObjectHandle>(&Value);
			    Handle && (!*Handle || (*Handle)->Kind == EScriptObjectKind::Class) &&
			    (DeclaredType.empty() || ValueMatchesElementType(Value, std::string(DeclaredType), Location)))
			{
				FValue Copy{*Handle};
				Out = std::move(Copy);
				return true;
			}
		}

		const Runtime::FHostValueServicesScope HostServices(this, this, this, this,
		    [](IScriptCallInvoker* Invoker)
		{
			auto& Vm = *static_cast<VeroScriptVm*>(Invoker);
			if (Vm.bHasError || Vm.bHasPendingScriptException || Vm.bExitRequested) return false;
			if (Vm.ExecutionCleanup) return Vm.CheckExecutionCleanup();
			if (Vm.RejectExecutionReuse()) return false;
			// Native clone boundaries poll the active limits without reentering
			// through the external execution hook during value preparation.
			return ExecutionDetail::PollCancellationAndDeadline(Vm.ExecutionGovernance, Vm.ExecutionControl,
			    Vm.ExternalExecutionDeadline, [&](EExecutionInterruption Reason)
			{
				return Vm.ExecutionInterrupted(Reason);
			});
		});
		// Sealed numeric value copies have no script hooks or nested language
		// roots. Preserve distinct wrapper identities without a generic graph copy.
		if (LanguageCopyDepth < 128)
		{
			if (const auto* Host = std::get_if<FHostObjectHandle>(&Value); Host && *Host && Numerics::IsTypeName((*Host)->TypeName) && (DeclaredType.empty() || DeclaredType == (*Host)->TypeName) && HostObjectMatchesType(*Host, (*Host)->TypeName))
			{
				FNumericError Failure;
				bool Handled = false;
				if (!Numerics::TryCopyValue(Value, Out, Failure, Handled))
				{
					ReportError("failed to clone value", Location);
					return false;
				}
				if (Handled) return true;
			}
		}
		// Primitive copies need neither type-table lookup nor a recursive copy
		// context. Keep a snapshot before replacing Out, which may own Value.
		if (LanguageCopyDepth < 128 &&
		    (DeclaredType.empty() || Runtime::IsPrimitiveValueTypeName(DeclaredType)) &&
		    (Runtime::IsNumericValue(Value) || std::holds_alternative<bool>(Value) ||
		        std::holds_alternative<std::string>(Value) || std::holds_alternative<std::u16string>(Value)))
		{
			FValue Copy = Value;
			Out = std::move(Copy);
			return true;
		}
		// Native container entries describe pair<K,V> using its public spelling;
		// script type descriptors use the ordinary length-encoded generic identity.
		if (ActiveModule && !DeclaredType.empty() && FindTypeIndex(std::string(DeclaredType)) == 0xFFFF)
		{
			std::string First, Second;
			if (Runtime::ParsePairType(DeclaredType, First, Second))
			{
				const auto Mangled = "pair#" + std::to_string(First.size()) + ":" + First + std::to_string(Second.size()) + ":" + Second;
				const auto Pair = FindTypeIndex(Mangled);
				if (Pair != 0xFFFF) return CopyLanguageValue(Value, Out, Location, bAllowExplicit, ActiveModule->Types[Pair].Name);
			}
		}
		if (LanguageCopyDepth >= 128)
		{
			ReportError("value copy nesting exceeds the runtime limit", Location);
			return false;
		}
		struct FDepthScope
		{
			std::uint32_t& Depth;
			explicit FDepthScope(std::uint32_t& D) : Depth(D)
			{
				++Depth;
			}
			~FDepthScope()
			{
				--Depth;
			}
		} Scope(LanguageCopyDepth);
		FValue Root = Value;
		const auto* Storage = ResolveRefStorage(Root);
		if (!Storage) return false;
		const bool Borrowed = Storage != &Root;
		const void* ArrayIdentity = std::holds_alternative<FNativeArray>(*Storage)
		    ? static_cast<const void*>(&std::get<FNativeArray>(*Storage).Storage())
		    : nullptr;
		const FValue Stable = Borrowed ? *Storage : std::move(Root);
		// Script enum constants can retain their source spelling while the copy
		// view is the module-qualified identity. Use the active declaration to
		// validate that relationship, as variant boxing and checked casts do.
		const auto* Enum = std::get_if<FEnumValue>(&Stable);
		bool EnumMatches = false;
		if (Enum && ActiveModule)
		{
			for (const auto& Declaration : ActiveModule->Enums)
			{
				if (Declaration.bScoped && Declaration.Name == DeclaredType && ModuleMeta::TypeNameMatches(Declaration.Name, Enum->TypeName))
				{
					EnumMatches = true;
					break;
				}
			}
		}
		if (!DeclaredType.empty() && !Runtime::IsPrimitiveValueTypeName(DeclaredType) && !EnumMatches && !ValueMatchesElementType(Stable, std::string(DeclaredType), Location))
		{
			if (const auto* Callable = std::get_if<FFunctionHandle>(&Stable); Callable && *Callable &&
			    ((*Callable)->ProgramOwner != ProgramOwner || (*Callable)->ProgramGeneration != ProgramGeneration))
			{
				if (!bHasError)
				{
					ReportError("cannot copy a callable from a foreign or stale program", Location);
				}
				return false;
			}
			std::string Actual;
			if (const auto* Object = std::get_if<FObjectHandle>(&Stable); Object && *Object)
			{
				Actual = (*Object)->GetTypeName();
			}
			else if (const auto* Host = std::get_if<FHostObjectHandle>(&Stable); Host && *Host)
			{
				Actual = (*Host)->TypeName;
			}
			if (!bHasError)
			{
				ReportError("value does not match its copy view: " + std::string(DeclaredType) + " (actual " + Actual + ")", Location);
			}
			return false;
		}
		if (const auto* Host = std::get_if<FHostObjectHandle>(&Stable); Host && *Host && !(*Host)->CloneCallback && ActiveNatives && FindActiveNativeIndexByName(MakeHostCloneNativeName((*Host)->TypeName)) != 0xFFFF)
		{
			FValue Copy = Stable;
			if (!JitCloneStruct(Copy)) return false;
			Out = std::move(Copy);
			return true;
		}
		if (const auto* Handle = std::get_if<FObjectHandle>(&Stable);
		    Handle && *Handle && (*Handle)->Kind == EScriptObjectKind::Struct)
		{
			const auto Source = *Handle;
			const auto ActualIndex = ResolveObjectTypeIndex(*Source);
			const auto ViewIndex = DeclaredType.empty() ? ActualIndex : FindTypeIndex(std::string(DeclaredType));
			const auto TypeIndex = ViewIndex == 0xFFFF ? ActualIndex : ViewIndex;
			if (!ActiveModule || Source->bDestroyed || TypeIndex >= ActiveModule->Types.size() || ActualIndex >= ActiveModule->Types.size() || Source->Fields.size() != ActiveModule->Types[ActualIndex].Fields.size())
			{
				ReportError("copy source does not match the active program layout", Location);
				return false;
			}
			if (Source->RuntimeTypeModule && Source->RuntimeTypeModule != ActiveModule && (!Source->ProgramOwner || Source->ProgramOwner != ProgramOwner))
			{
				ReportError(Source->GetDescriptorData().ReflectionOwnerType.empty() ? "cannot copy a value from a different program layout"
				                                                                    : "foreign reflection descriptor belongs to another program",
				    Location);
				return false;
			}
			if (!IsActiveObjectTypeAssignableTo(Source->GetTypeName(), ActiveModule->Types[TypeIndex].Name))
			{
				ReportError("incompatible copy construction view", Location);
				return false;
			}
			// Host arguments can reach this boundary before the callee's first
			// instruction. Poll even for a cached plan before any copy callback.
			if (!CheckExecutionGovernance()) return false;
			const auto Ctor = ActiveModule->Types[TypeIndex].CopyConstructorIndex;
			if (Ctor == 0xFFFF && TypeIndex == ActualIndex)
			{
				bool bRequiresHooks = false;
				if (!DetermineLanguageCopyHooks(TypeIndex, bRequiresHooks)) return false;
				if (!bRequiresHooks)
				{
					if (Runtime::TryCloneValue(Stable, Out)) return true;
					if (!bHasPendingScriptException && !bExitRequested)
					{
						ReportError("failed to clone value", Location);
					}
					return false;
				}
			}
			if (Ctor != 0xFFFF)
			{
				const auto& Function = ActiveModule->Functions.at(Ctor);
				if (Function.bDeleted || !Function.UnavailableReason.empty() || (!bAllowExplicit && (Function.bExplicitCopy || (Frames.empty() && Function.Access != EMemberAccess::Public))))
				{
					ReportError("copy constructor is deleted, explicit, or unavailable: " + Source->GetTypeName(), Location);
					return false;
				}
			}
			// Handwritten constructors follow ordinary initialization. Defaulted and
			// implicit copies allocate only storage, without default initializer effects.
			FObjectHandle Target;
			if (Ctor == 0xFFFF || ActiveModule->Functions[Ctor].bDefaulted)
			{
				// Descriptor identity and other core metadata are representation state.
				// Preserve them while allocating empty language subobjects.
				Target = std::make_shared<FScriptObject>(*Source);
				Target->SetTypeName(ActiveModule->Types[TypeIndex].Name);
				Target->RuntimeTypeGeneration = ProgramGeneration;
				Target->ProgramOwner = ProgramOwner;
				Target->RuntimeTypeModule = ActiveModule;
				Target->RuntimeTypeIndex = TypeIndex;
				Target->MutationOrigin = {};
				Target->ClearCompletedCopyBases();
				Target->Fields.assign(ActiveModule->Types[TypeIndex].Fields.size(), FValue{std::int32_t{0}});
				Target->SetHostBase({});
				Target->bConstructionIncomplete = true;
				Target->bDestroying = Target->bDestroyed = false;
				Target->MutationVersion = 0;
			}
			else
			{
				Target = CreateObject(TypeIndex, Location, true);
			}
			if (!Target) return false;
			bool Ok;
			if (Ctor != 0xFFFF)
			{
				const auto Depth = Frames.size(), Stack = OperandStack.size();
				FValue Argument = Source;
				Ok = CallFunctionAt(Ctor, &Argument, 1, Target, false) && JitFinishNestedCall(Depth, Stack);
				// Exit removes every runtime frame and has no ordinary return sentinel.
				if (bExitRequested) return false;
				if (Ok)
				{
					(void)Pop();
				}
			}
			else
			{
				Ok = CopyConstructFields(Target, Source, TypeIndex, Location);
			}
			if (!Ok)
			{
				Target->bConstructionIncomplete = true;
				(void)DestroyObject(Target, Location);
				return false;
			}
			Target->bConstructionIncomplete = false;
			Target->bHostDefaultStorage = false;
			Target->ClearCompletedCopyBases();
			Out = std::move(Target);
			return true;
		}
		if (const auto* Array = std::get_if<FNativeArray>(&Stable))
		{
			std::string ExpectedElement = Array->ElementTypeName();
			std::uint32_t DeclaredLength = 0;
			const bool TypedArray = !DeclaredType.empty() && Runtime::ParseNativeArrayType(DeclaredType, ExpectedElement, DeclaredLength);
			if (TypedArray && DeclaredLength != Array->Length())
			{
				ReportError("incompatible array copy view", Location);
				return false;
			}
			FNativeArray Copy;
			Copy.TypeName() = TypedArray ? std::string(DeclaredType) : Array->TypeName();
			Copy.ElementTypeName() = ExpectedElement;
			Copy.Length() = Array->Length();
			Copy.Storage().Elements.reserve(Array->Storage().Elements.size());
			for (std::size_t I = 0; I < Array->Storage().Elements.size(); ++I)
			{
				const FNativeArray* CurrentArray = Array;
				if (Borrowed)
				{
					const auto* Current = ResolveRefStorage(Root);
					CurrentArray = Current ? std::get_if<FNativeArray>(Current) : nullptr;
					if (!CurrentArray || &CurrentArray->Storage() != ArrayIdentity || CurrentArray->Storage().Elements.size() != Array->Storage().Elements.size())
					{
						ReportError("array copy source changed during a callback", Location);
						(void)ReleaseValueList(Copy.Storage().Elements, Location);
						return false;
					}
				}
				const FValue Element = CurrentArray->Storage().Elements[I];
				FValue Cloned;
				if (!ChargeExecutionWork(1) || !CopyLanguageValue(Element, Cloned, Location, bAllowExplicit, Copy.ElementTypeName()))
				{
					(void)ReleaseValueList(Copy.Storage().Elements, Location);
					return false;
				}
				Copy.Storage().Elements.push_back(std::move(Cloned));
			}
			Out = std::move(Copy);
			return true;
		}
		if (!Runtime::TryCloneValue(Stable, Out))
		{
			if (!bHasPendingScriptException && !bExitRequested)
			{
				ReportError("failed to clone value", Location);
			}
			return false;
		}
		return true;
	}
}
