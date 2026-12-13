// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptBytecode.h"
#include "ExecutionSupport/VeroScriptLocalStaticInternal.h"
#include "VeroScriptHostBinding.h"
#include "VeroScriptReloadMigration.h"
#include "VeroScriptValue.h"

#include <memory>
#include <string>
#include <unordered_set>
#include <vector>

namespace VeroScript
{
	struct FHotReloadLocalStaticSchema
	{
		std::string GlobalName;
		std::uint16_t GlobalSlot = 0;
	};

	struct FHotReloadFunctionSchema
	{
		std::string Name;
		std::string ClosureTypeName;
		std::uint8_t ParamCount = 0;
		std::vector<FBytecodeCapture> Captures;
		std::uint64_t LocalStaticSemanticIdentity = 0;
		std::uint64_t BodyFingerprint = 0;
		std::vector<FHotReloadLocalStaticSchema> LocalStatics;

		static std::uint64_t ComputeBodyFingerprint(const FBytecodeFunction& Function)
		{
			std::uint64_t H = 14695981039346656037ull;
			for (const std::uint8_t Byte : Function.Code)
			{
				H ^= static_cast<std::uint64_t>(Byte);
				H *= 1099511628211ull;
			}
			return H;
		}

		FHotReloadFunctionSchema(const FBytecodeFunction& Function, const FBytecodeModule& Module)
			: Name(Function.Name)
			, ClosureTypeName(Function.ClosureTypeName)
			, ParamCount(Function.ParamCount)
			, Captures(Function.Captures)
			, LocalStaticSemanticIdentity(Function.LocalStaticSemanticIdentity)
			, BodyFingerprint(ComputeBodyFingerprint(Function))
		{
			for (const auto& Initializer : Function.LocalStaticInitializers)
			{
				LocalStatics.push_back({Module.GlobalNames.at(Initializer.GlobalSlot), Initializer.GlobalSlot});
			}
		}
	};

	/**
	 * Runtime state retained by an opt-in hot-reload session.
	 *
	 * Values keep their shared object/container identity between runs. Schema is a
	 * lightweight copy of the module metadata needed to migrate field layouts and
	 * closure function indices after the bytecode module is replaced.
	 */
	struct FHotReloadState
	{
		bool Empty() const
		{
			return Globals.empty() && ExternalRoots.empty();
		}

		void Clear()
		{
			GlobalNames.clear();
			GlobalTypeNames.clear();
			Globals.clear();
			ExternalRoots.clear();
			LocalStatics.reset();
			Types.clear();
			Functions.clear();
			WeakReferences.reset();
			InvalidateCapturedModule();
			ProgramGeneration = 1;
			bNeedsModuleInitialization = true;
			bExecutionResetRequired = false;
		}

		void InvalidateCapturedModule() noexcept
		{
			CapturedModule.reset();
			CapturedModuleAddress = nullptr;
			bCapturedGlobalsInSlotOrder = false;
		}

		bool HasModuleSchema(const FBytecodeModule& Module,
		    const std::shared_ptr<const FBytecodeModule>& Owner, std::uint64_t Generation) const noexcept
		{
			return ProgramGeneration == Generation && Owner.get() == &Module &&
			    !Owner.owner_before(CapturedModule) &&
			    !CapturedModule.owner_before(Owner) && CapturedModuleAddress == &Module;
		}

		bool HasCapturedModule(const FBytecodeModule& Module,
		    const std::shared_ptr<const FBytecodeModule>& Owner, std::uint64_t Generation) const noexcept
		{
			return !bNeedsModuleInitialization && HasModuleSchema(Module, Owner, Generation);
		}

		// Record ownership after the type and function schemas have been populated.
		void RememberModuleSchema(const FBytecodeModule& Module,
		    const std::shared_ptr<const FBytecodeModule>& Owner) noexcept
		{
			if (Owner.get() == &Module && Owner.use_count() != 0)
			{
				CapturedModule = Owner;
				CapturedModuleAddress = &Module;
			}
		}

		std::vector<std::string> GlobalNames;
		std::vector<std::string> GlobalTypeNames;
		std::vector<FValue> Globals;
		// Exact explicitly registered host roots, pinned only until settlement.
		std::vector<FValue> ExternalRoots;
		std::shared_ptr<FLocalStaticState> LocalStatics;
		std::vector<FBytecodeTypeDesc> Types;
		std::vector<FHotReloadFunctionSchema> Functions;
		std::uint64_t ProgramGeneration = 1;

		// New/reloaded modules run global initialization once before state restore.
		bool bNeedsModuleInitialization = true;
		bool bExecutionResetRequired = false;

		// Opaque VM-owned weak slots share the lifetime of persistent script values.
		std::shared_ptr<void> WeakReferences;
		// Identify an immutable, owned generation without keeping obsolete bytecode alive.
		std::weak_ptr<const FBytecodeModule> CapturedModule;
		const FBytecodeModule* CapturedModuleAddress = nullptr;
		bool bCapturedGlobalsInSlotOrder = false;

	};

	struct FHotReloadObjectUndo
	{
		explicit FHotReloadObjectUndo(FScriptObject& InObject) noexcept
			: Object(&InObject)
			, Fields(std::move(InObject.Fields))
			, MutationOrigin(InObject.MutationOrigin)
			, MutationVersion(InObject.MutationVersion)
			, Support(InObject.SupportData)
			, TypeName(InObject.TypeNameIdentity)
			, TypeModule(InObject.RuntimeTypeModule)
			, TypeGeneration(InObject.RuntimeTypeGeneration)
			, TypeIndex(InObject.RuntimeTypeIndex)
			, bDestroying(InObject.bDestroying)
			, bDestroyed(InObject.bDestroyed)
			, bConstructionIncomplete(InObject.bConstructionIncomplete)
			, bHostDefaultStorage(InObject.bHostDefaultStorage)
			, bDetachedPrototype(InObject.bDetachedPrototype)
			, bFilledFromPrototype(InObject.bFilledFromPrototype)
		{
		}

		static void StampType(FScriptObject& Target, std::shared_ptr<const std::string> Name,
		    const FBytecodeModule& Module, const std::uint16_t Index, const std::uint64_t Generation) noexcept
		{
			if (Name)
			{
				Target.TypeNameIdentity = std::move(Name);
			}
			Target.RuntimeTypeModule = &Module;
			Target.RuntimeTypeIndex = Index;
			Target.RuntimeTypeGeneration = Generation;
		}

		void Exchange() noexcept
		{
			using std::swap;
			Object->Fields.swap(Fields);
			swap(Object->MutationOrigin, MutationOrigin);
			swap(Object->MutationVersion, MutationVersion);
			if (const auto& Base = Object->GetHostBase(); Base && (!Support || Base != Support->HostBase))
			{
				if (Base->ScriptOwner.lock().get() == Object)
				{
					Base->ScriptOwner.reset();
				}
			}
			Object->SupportData.swap(Support);
			Object->TypeNameIdentity.swap(TypeName);
			swap(Object->RuntimeTypeModule, TypeModule);
			swap(Object->RuntimeTypeGeneration, TypeGeneration);
			swap(Object->RuntimeTypeIndex, TypeIndex);
			if (const auto& Base = Object->GetHostBase())
			{
				Base->ScriptOwner = Object->weak_from_this();
			}
			swap(Object->bDestroying, bDestroying);
			swap(Object->bDestroyed, bDestroyed);
			swap(Object->bConstructionIncomplete, bConstructionIncomplete);
			swap(Object->bHostDefaultStorage, bHostDefaultStorage);
			swap(Object->bDetachedPrototype, bDetachedPrototype);
			swap(Object->bFilledFromPrototype, bFilledFromPrototype);
		}

		FScriptObject* Object = nullptr;
		std::vector<FValue> Fields;
		FContainerMutationOrigin MutationOrigin;
		std::uint64_t MutationVersion = 0;
		std::shared_ptr<FScriptObjectSupportData> Support;
		std::shared_ptr<const std::string> TypeName;
		const void* TypeModule = nullptr;
		std::uint64_t TypeGeneration = 0;
		std::uint16_t TypeIndex = 0xFFFF;
		bool bDestroying = false;
		bool bDestroyed = false;
		bool bConstructionIncomplete = false;
		bool bHostDefaultStorage = false;
		bool bDetachedPrototype = false;
		bool bFilledFromPrototype = false;
	};

	struct FHotReloadFunctionUndo
	{
		FFunctionValue* Function = nullptr;
		std::uint16_t FunctionIndex = 0;
		std::uint64_t ProgramGeneration = 1;
		std::vector<FValue> Captures;
		std::string Name;
		std::string TypeName;
		FObjectHandle CapturedThis;
	};

	template <typename TValue>
	struct THotReloadHandleUndo
	{
		TValue* Target = nullptr;
		TValue Value;
	};

	/**
	 * Undo journal retained until initialization or explicit reload settlement.
	 * It intentionally shares object handles with PreviousState; object/closure
	 * mutations are restored in place so host-visible script identity is preserved.
	 */
	struct FHotReloadRollback
	{
		bool bDeferPublication = false;
		bool bStateRestored = false;

		bool Empty() const
		{
			return PreviousState.Empty() && Objects.empty() && Functions.empty()
				&& DynamicArrays.empty() && Maps.empty() && Sets.empty()
				&& Queues.empty() && Stacks.empty() && OrderedMaps.empty()
				&& Deques.empty() && RetiredRoots.empty();
		}

		void Clear()
		{
			PreviousState.Clear();
			Objects.clear();
			Functions.clear();
			DynamicArrays.clear();
			Maps.clear();
			Sets.clear();
			Queues.clear();
			Stacks.clear();
			OrderedMaps.clear();
			Deques.clear();
			RetiredRoots.clear();
			RetainedValues.clear();
			RetainedIdentities.clear();
		}

		// Replay the prepared journal without executing script or consuming its budget.
		void RestorePreparedState(FHotReloadState& State) noexcept;
		void ExchangePreparedGraph(const std::unordered_set<const void*>* Kept = nullptr) noexcept;

		FHotReloadState PreviousState;
		std::vector<FHotReloadObjectUndo> Objects;
		std::vector<FHotReloadFunctionUndo> Functions;
		std::vector<THotReloadHandleUndo<FDynamicArray>> DynamicArrays;
		std::vector<THotReloadHandleUndo<FMap>> Maps;
		std::vector<THotReloadHandleUndo<FSet>> Sets;
		std::vector<THotReloadHandleUndo<FQueue>> Queues;
		std::vector<THotReloadHandleUndo<FStack>> Stacks;
		std::vector<THotReloadHandleUndo<FOrderedMap>> OrderedMaps;
		std::vector<THotReloadHandleUndo<FDeque>> Deques;
		// Old values of the selected leases, moved out atomically at publication.
		std::vector<FValue> RetiredRoots;
		// Pin the old graph through candidate destruction, including identities
		// reachable only through a field or container entry the candidate replaces.
		std::vector<FValue> RetainedValues;
		std::unordered_set<const void*> RetainedIdentities;
	};

	/**
	 * Transactionally migrate State to NewModule.
	 *
	 * Existing object and container handles retain identity. Fields are matched by
	 * name, removed fields are released, and new fields receive language defaults.
	 * The function performs a complete validation/planning pass before mutating any
	 * retained object. On failure State remains unchanged.
	 *
	 * HostBindings (optional) lets script-enum-style int fields typed as host enums
	 * migrate and default correctly; host enums are not stored in Module.Enums.
	 */
	bool MigrateHotReloadState(
		FHotReloadState& State,
		const FBytecodeModule& NewModule,
		FHotReloadRollback* OutRollback,
		std::string& OutError,
		const IHostBindingCatalog* HostBindings = nullptr,
		std::uint64_t NewProgramGeneration = 0,
	    std::shared_ptr<const void> ProgramOwner = {},
	    const FReloadMigration* Migration = nullptr,
	    const IHostBindingCatalog* PreviousBindings = nullptr,
	    const std::vector<FValue>& RetiringRoots = {});

	// Build the replacement slots used while restored objects receive cleanup callbacks.
	bool BuildHotReloadFieldSlots(
		const FHotReloadState& PreviousState,
		const FBytecodeModule& Module,
		const FScriptObject& Object,
		std::vector<std::size_t>& PreviousSlots,
		std::size_t& PreviousFieldCount,
		std::string& OutError);

	bool BuildHotReloadCleanupFields(
		const FHotReloadState& PreviousState,
		const FBytecodeModule& Module,
		const FScriptObject& Object,
		std::vector<std::size_t>& PreviousSlots,
		std::vector<FValue>& Fields,
		std::string& OutError,
		const IHostBindingCatalog* HostBindings,
		std::shared_ptr<const void> ProgramOwner);

	bool BuildHotReloadCaptureSlots(
		const FHotReloadFunctionSchema& Previous,
		const FBytecodeFunction& Replacement,
		std::vector<std::size_t>& PreviousSlots,
		const std::string& Path,
		std::string& OutError);

	// Capture module schema and move live global values into State.
	void CaptureHotReloadState(
		FHotReloadState& State,
		const FBytecodeModule& Module,
		std::vector<FValue>& Globals,
		std::uint64_t ProgramGeneration,
		const std::shared_ptr<const FBytecodeModule>& ModuleOwner);
}
