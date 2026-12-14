// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptBytecode.h"
#include "VeroScriptBytecodeRemap.h"

#include <cstddef>
#include <cstdint>
#include <list>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace VeroScript
{
	inline constexpr std::uint32_t EmissionProofFormatVersion = 3;
	inline constexpr std::string_view EmissionProofDomain = "proof:v3";
	inline constexpr std::string_view SharedPureInstanceDomain = "shared-pure-instance:v1";

	enum class ECaptureSideEffectCategory : std::uint8_t
	{
		GenericInstantiation = 0,
		ImplicitSpecialMember,
		GenericStaticField,
		Closure,
		Unclassified,
	};

	struct FCaptureSideEffectRejectionEvent
	{
		std::uint64_t TransactionId = 0;
		std::string SourceFunctionName;
		ECaptureSideEffectCategory PrimaryCategory = ECaptureSideEffectCategory::Unclassified;
		std::string CanonicalInstanceKey;
		std::vector<std::string> TriggeredKeys;
		std::size_t ReclaimableBytes = 0;
		std::uint64_t ReclaimableDurationUs = 0;
	};

	struct FSharedSideEffectItemSummary
	{
		ECaptureSideEffectCategory PrimaryCategory = ECaptureSideEffectCategory::Unclassified;
		std::string CanonicalInstanceKey;
		std::vector<std::string> Callers;
		std::size_t RejectionEvents = 0;
		std::size_t ReclaimableBytes = 0;
		std::uint64_t ReclaimableDurationUs = 0;
	};

	struct FSharedInstanceDependencyEdge
	{
		std::string CanonicalKey;
		std::string LinkageName;
		std::uint16_t OldFunctionIndex = 0;
		std::uint64_t NodeProofDigest = 0;
	};

	struct FEmissionReplayStats
	{
		std::size_t EmittedFunctions = 0;
		std::size_t ReusedFunctions = 0;
		std::size_t RelocatedIndices = 0;
		std::size_t ReplayedSideEffects = 0;
		std::size_t FallbackQuery = 0;
		std::size_t FallbackTypeOrLayout = 0;
		std::size_t FallbackPool = 0;
		std::size_t FallbackSideEffect = 0;
		std::size_t FallbackRollback = 0;

		// INC-06: granular miss/capture/replay breakdown
		std::size_t MissNotWritten = 0;
		std::size_t MissEvicted = 0;
		std::size_t CaptureRejectSideEffect = 0;
		std::size_t CaptureRejectPool = 0;
		std::size_t ReplayRejectHost = 0;
		std::size_t ReplayRejectFunctionIdentity = 0;
		std::size_t ReplayRejectSymbol = 0;
		std::size_t ReplayRejectLayout = 0;
		std::size_t ReplayRejectPool = 0;
		std::size_t ReplayRejectSideEffect = 0;
		std::size_t ReplayRejectRollback = 0;

		// UP-01: layered emission proof & precomputation breakdown
		std::size_t SurfaceProofHits = 0;
		std::size_t SurfaceProofFallbacks = 0;
		std::size_t PerFunctionProofHits = 0;
		std::size_t PrecomputedProofHits = 0;
		std::size_t PrecomputedProofStaleRecalculations = 0;

		// REPLAY-01 Phase 1: exact primary-reason breakdown of CaptureRejectSideEffect
		// Invariant: sum of the 5 category counters == CaptureRejectSideEffect.
		std::size_t CaptureRejectGenericInstantiation = 0;
		std::size_t CaptureRejectImplicitSpecialMember = 0;
		std::size_t CaptureRejectGenericStaticField = 0;
		std::size_t CaptureRejectClosure = 0;
		std::size_t CaptureRejectUnclassified = 0;
		std::size_t CaptureRejectUniqueItems = 0;
		std::size_t CaptureRejectReclaimableBytes = 0;
		std::uint64_t CaptureRejectReclaimableDurationUs = 0;

		// REPLAY-01 Phase 2: memory-only module-owned pure shared instance telemetry
		std::size_t CapturedSharedPureInstances = 0;
		std::size_t ReusedSharedPureInstances = 0;
		std::size_t MaterializedSharedPureInstances = 0;
		std::size_t SharedPureInstanceRejectCycle = 0;
		std::size_t SharedPureInstanceRejectImpure = 0;
		std::size_t SharedPureInstanceRollbacks = 0;
	};

	struct FRelocatableFunctionRecord
	{
		struct FConstantEntry
		{
			std::uint16_t OldIndex = 0;
			FBytecodeConstant Constant;
			std::string StrValue;
			std::u16string WStrValue;
		};

		struct FTypeRef
		{
			std::uint16_t OldIndex = 0;
			std::string TypeName;
			std::uint64_t LayoutFingerprint = 0;
		};

		struct FFunctionRef
		{
			std::uint16_t OldIndex = 0;
			std::string LinkageName;
			std::string ClosureTypeName;
			std::vector<std::uint8_t> ParamFlags;
			bool bIsMethod = false;
			bool bIsVirtual = false;
			bool bIsConstMethod = false;
			bool bIsNestedClosure = false;
		};

		struct FGlobalRef
		{
			std::uint16_t OldIndex = 0;
			std::string GlobalName;
			std::string TypeName;
			bool bConst = false;
			bool bLocalStatic = false;
		};

		struct FNativeRef
		{
			std::uint16_t OldIndex = 0;
			FBytecodeNativeReference Reference;
		};

		struct FLocalStaticSideEffect
		{
			std::uint16_t OldSlot = 0;
			std::string GlobalName;
			std::string TypeName;
			FBytecodeGlobalMeta Metadata;
		};

		struct FNestedClosureSideEffect
		{
			std::uint16_t OldIndex = 0;
			FBytecodeFunction Function;
			std::string OwnedLocationFileLabel;
		};

		std::string LinkageName;
		std::string ModulePath;
		std::string ClosureTypeName;
		std::string OwnerTypeName;
		std::string OwnedLocationFileLabel;
		std::string OwnedFunctionLocationFileLabel;
		FSourceLocation Location = {};
		std::uint32_t ProofFormatVersion = EmissionProofFormatVersion;
		std::uint64_t ProgramSurfaceDigest = 0;
		std::uint64_t ParameterScopeDigest = 0;
		std::uint64_t BodySemanticHash = 0;
		std::uint64_t HostFingerprint = 0;
		std::uint64_t SymbolProofDigest = 0;
		std::uint64_t OwnerLayoutFingerprint = 0;
		std::uint64_t RelativeLocationDigest = 0;
		std::uint64_t ConstexprWorkConsumed = 0;
		bool bAllowLocationShift = false;
		bool bIsMethod = false;
		bool bIsVirtual = false;
		bool bIsConstMethod = false;
		bool bConstexpr = false;
		bool bReturnsVoid = false;
		bool bReturnsRef = false;
		bool bAllowImplicitZeroReturn = false;

		FBytecodeFunction Function;

		std::vector<std::pair<std::uint16_t, std::string>> Strings;
		std::vector<std::pair<std::uint16_t, std::u16string>> WStrings;
		std::vector<FConstantEntry> Constants;
		std::vector<FTypeRef> Types;
		std::vector<FFunctionRef> Functions;
		std::vector<FGlobalRef> Globals;
		std::vector<FNativeRef> Natives;
		std::vector<std::pair<std::uint16_t, std::string>> DebugFiles;
		std::vector<FExternalDependency> RequiredExternalDependencies;

		std::vector<FLocalStaticSideEffect> LocalStatics;
		std::vector<FNestedClosureSideEffect> NestedClosures;

		// REPLAY-01 Phase 2: module-owned shared pure instance dependency edges (memory-only; never written to VSIC v3).
		std::vector<FSharedInstanceDependencyEdge> SharedInstanceDependencies;
		bool bUsesMemoryOnlySharedInstances = false;

		std::size_t Weight = 0;
	};

	struct FSharedPureInstanceNode
	{
		std::string CanonicalKey;
		std::string LinkageName;
		std::string OwnerModulePath;
		std::string BaseTemplateLinkageName;
		std::vector<std::string> TemplateParamNames;
		std::string RawReturnType;
		std::vector<std::string> RawParamTypes;
		std::string RequiresConditionSource;
		std::vector<std::pair<std::string, std::string>> ActiveTypeBindings;

		std::string OwnedLocationFileLabel;
		std::string OwnedFunctionLocationFileLabel;
		FSourceLocation Location = {};
		std::uint32_t ProofFormatVersion = EmissionProofFormatVersion;
		std::uint64_t NodeProofDigest = 0;
		std::uint64_t HostFingerprint = 0;
		std::uint64_t ModuleVisibilityDigest = 0;
		std::uint64_t ParameterScopeDigest = 0;
		std::uint64_t BodySemanticHash = 0;
		std::uint64_t SymbolProofDigest = 0;
		std::uint64_t RelativeLocationDigest = 0;
		std::uint64_t ConstexprWorkConsumed = 0;
		bool bAllowLocationShift = false;
		bool bConstexpr = false;
		bool bAllowImplicitZeroReturn = false;
		bool bEmitCoroutineBytecode = false;

		FBytecodeFunction Function;

		std::vector<std::pair<std::uint16_t, std::string>> Strings;
		std::vector<std::pair<std::uint16_t, std::u16string>> WStrings;
		std::vector<FRelocatableFunctionRecord::FConstantEntry> Constants;
		std::vector<FRelocatableFunctionRecord::FTypeRef> Types;
		std::vector<FRelocatableFunctionRecord::FFunctionRef> Functions;
		std::vector<FRelocatableFunctionRecord::FGlobalRef> Globals;
		std::vector<FRelocatableFunctionRecord::FNativeRef> Natives;
		std::vector<std::pair<std::uint16_t, std::string>> DebugFiles;
		std::vector<FExternalDependency> RequiredExternalDependencies;
		std::vector<FSharedInstanceDependencyEdge> SharedInstanceDependencies;

		std::size_t Weight = 0;
	};

	std::size_t EstimateRelocatableFunctionRecordWeight(const FRelocatableFunctionRecord& Rec) noexcept;
	std::size_t EstimateSharedPureInstanceNodeWeight(const FSharedPureInstanceNode& Node) noexcept;

	struct FEmissionCommitStats
	{
		std::size_t Evictions = 0;
		std::size_t NotWrittenTooLarge = 0;
	};

	class FCompileEmissionCache final
	{
	public:
		struct FBatchLookupResult
		{
			std::shared_ptr<const FRelocatableFunctionRecord> Record;
			bool bWasEvicted = false;
		};

		explicit FCompileEmissionCache(
		    std::size_t InMaxEntries = 512,
		    std::size_t InMaxBytes = 16u * 1024u * 1024u,
		    std::size_t InMaxSingleEntryBytes = 0);

		std::shared_ptr<const FRelocatableFunctionRecord> Find(
		    const std::string& LinkageName,
		    bool* OutWasEvicted = nullptr);
		void FindBatch(
		    const std::vector<std::string>& LinkageNames,
		    std::vector<FBatchLookupResult>& OutResults);
		std::vector<std::shared_ptr<const FRelocatableFunctionRecord>> GetRecordsForModule(const std::string& ModulePath) const;
		FEmissionCommitStats CommitBatch(std::vector<std::shared_ptr<const FRelocatableFunctionRecord>> Records);
		void Clear();

		// REPLAY-01 Phase 2: memory-only module-owned shared pure instance node store.
		std::shared_ptr<const FSharedPureInstanceNode> FindSharedPureInstance(const std::string& CanonicalKey) const;
		std::shared_ptr<const FSharedPureInstanceNode> FindSharedPureInstanceByLinkage(const std::string& LinkageName) const;
		void CommitSharedPureInstances(
		    std::vector<std::shared_ptr<const FSharedPureInstanceNode>> Nodes,
		    const std::vector<std::shared_ptr<const FRelocatableFunctionRecord>>& CallerRecords);
		std::vector<std::string> GetSharedPureInstanceCallers(const std::string& CanonicalKey) const;
		std::size_t GetSharedPureInstanceCount() const;

		std::size_t GetMemoryBytes() const;
		std::size_t GetPeakMemoryBytes() const;
		std::size_t GetEvictions() const;
		std::size_t GetNotWrittenTooLarge() const;

	private:
		std::size_t MaxEntries = 512;
		std::size_t MaxBytes = 16u * 1024u * 1024u;
		std::size_t MaxSingleEntryBytes = 0;
		mutable std::mutex Mutex;
		std::list<std::shared_ptr<const FRelocatableFunctionRecord>> Lru;
		std::unordered_map<std::string, std::list<std::shared_ptr<const FRelocatableFunctionRecord>>::iterator> Index;
		std::unordered_map<std::string, std::uint8_t> EvictedKeys;
		std::size_t CurrentBytes = 0;
		std::size_t PeakBytes = 0;
		std::size_t Evictions = 0;
		std::size_t NotWrittenTooLarge = 0;

		// REPLAY-01 Phase 2: memory-only module-owned pure instance nodes & reverse caller index.
		std::unordered_map<std::string, std::shared_ptr<const FSharedPureInstanceNode>> SharedPureInstancesByKey;
		std::unordered_map<std::string, std::string> SharedPureInstanceKeyByLinkage;
		std::unordered_map<std::string, std::vector<std::string>> SharedPureInstanceCallers;
		std::unordered_map<std::string, std::vector<std::string>> CallerSharedDependencies;
	};

	class FCompileEmissionScope final
	{
	public:
		struct FSideEffectRegistration
		{
			enum class EKind : std::uint8_t
			{
				Function = 0,
				Global,
				Type,
				MethodBinding,
				Coroutine,
			};

			EKind Kind = EKind::Function;
			ECaptureSideEffectCategory Category = ECaptureSideEffectCategory::Unclassified;
			std::string CanonicalKey;
			std::uint16_t SlotIndex = 0;
		};

		struct FActiveEmissionTransaction
		{
			bool bActive = false;
			std::uint64_t TransactionId = 0;
			std::string SourceFunctionName;
			std::uint16_t SourceFunctionIndex = 0;
			std::vector<FSideEffectRegistration> Registrations;
			std::vector<std::shared_ptr<const FSharedPureInstanceNode>> CapturedPureNodes;
			std::unordered_set<std::string> RejectedPureLinkageNames;

			void Reset()
			{
				bActive = false;
				TransactionId = 0;
				SourceFunctionName.clear();
				SourceFunctionIndex = 0;
				Registrations.clear();
				CapturedPureNodes.clear();
				RejectedPureLinkageNames.clear();
			}
		};

		explicit FCompileEmissionScope(
		    std::shared_ptr<FCompileEmissionCache> InCache,
		    bool bInRecordIdentities = false,
		    bool bInEnableSharedPureInstancePrototype = true);
		~FCompileEmissionScope();
		FCompileEmissionScope(const FCompileEmissionScope&) = delete;
		FCompileEmissionScope& operator=(const FCompileEmissionScope&) = delete;

		static thread_local FCompileEmissionScope* Current;

		std::shared_ptr<FCompileEmissionCache> Cache;
		FEmissionReplayStats Stats;
		std::vector<std::shared_ptr<const FRelocatableFunctionRecord>> PendingRecords;
		std::vector<FExternalDependency> PendingExternalDependencies;
		std::size_t ReplayAttempts = 0;
		bool bRecordIdentities = false;
		bool bEnableSharedPureInstancePrototype = true;
		std::vector<std::string> ReusedFunctionNames;
		std::vector<std::string> EmittedFunctionNames;

		// REPLAY-01 Phase 1 & 2 transaction and telemetry state.
		FActiveEmissionTransaction ActiveTransaction;
		std::uint64_t NextTransactionId = 1;
		std::vector<FCaptureSideEffectRejectionEvent> CaptureRejectionEvents;
		std::unordered_map<std::string, FSharedSideEffectItemSummary> CaptureRejectionSummaries;
		std::unordered_map<std::string, std::shared_ptr<const FSharedPureInstanceNode>> ModuleOwnedPureInstances;
		std::vector<std::shared_ptr<const FSharedPureInstanceNode>> PendingSharedPureNodes;

		void RecordSideEffectRegistration(
		    FSideEffectRegistration::EKind Kind,
		    ECaptureSideEffectCategory Category,
		    std::string CanonicalKey,
		    std::uint16_t SlotIndex);

		// INC-06: reusable scratch remap buffers & incremental pool indices (zero per-function heap churn).
		BytecodeRemap::FIndexMaps ScratchRemapMaps;
		const FBytecodeModule* IndexedModulePtr = nullptr;
		std::size_t IndexedNativeRefCount = 0;
		std::unordered_map<std::string, std::vector<std::uint16_t>> ModuleNativeRefIndexByName;
		std::size_t IndexedDebugFileCount = 0;
		std::unordered_map<std::string, std::uint16_t> ModuleDebugFileIndex;

		// UP-01: batch-prefetched cache hints populated before method/function emission.
		std::vector<FCompileEmissionCache::FBatchLookupResult> PrefetchedHintsByIndex;
		std::unordered_map<std::string, FCompileEmissionCache::FBatchLookupResult> PrefetchedHints;

	private:
		FCompileEmissionScope* Previous = nullptr;
	};

	// Test-only fault injection scope for verifying atomic rollback on mid-batch relocation failure.
	class FCompileEmissionFaultScope final
	{
	public:
		explicit FCompileEmissionFaultScope(std::size_t InFailAtReplayOrdinal);
		~FCompileEmissionFaultScope();
		FCompileEmissionFaultScope(const FCompileEmissionFaultScope&) = delete;
		FCompileEmissionFaultScope& operator=(const FCompileEmissionFaultScope&) = delete;

		static thread_local std::size_t ActiveFailAtReplayOrdinal;

	private:
		std::size_t Previous = 0;
	};
}
