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
#include <vector>

namespace VeroScript
{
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

		std::size_t Weight = 0;
	};

	struct FEmissionCommitStats
	{
		std::size_t Evictions = 0;
		std::size_t NotWrittenTooLarge = 0;
	};

	class FCompileEmissionCache final
	{
	public:
		explicit FCompileEmissionCache(
		    std::size_t InMaxEntries = 512,
		    std::size_t InMaxBytes = 16u * 1024u * 1024u,
		    std::size_t InMaxSingleEntryBytes = 0);

		std::shared_ptr<const FRelocatableFunctionRecord> Find(
		    const std::string& LinkageName,
		    bool* OutWasEvicted = nullptr);
		std::vector<std::shared_ptr<const FRelocatableFunctionRecord>> GetRecordsForModule(const std::string& ModulePath) const;
		FEmissionCommitStats CommitBatch(std::vector<std::shared_ptr<const FRelocatableFunctionRecord>> Records);
		void Clear();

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
	};

	class FCompileEmissionScope final
	{
	public:
		explicit FCompileEmissionScope(
		    std::shared_ptr<FCompileEmissionCache> InCache,
		    bool bInRecordIdentities = false);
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
		std::vector<std::string> ReusedFunctionNames;
		std::vector<std::string> EmittedFunctionNames;

		// INC-06: reusable scratch remap buffers & incremental pool indices (zero per-function heap churn).
		BytecodeRemap::FIndexMaps ScratchRemapMaps;
		const FBytecodeModule* IndexedModulePtr = nullptr;
		std::size_t IndexedNativeRefCount = 0;
		std::unordered_map<std::string, std::vector<std::uint16_t>> ModuleNativeRefIndexByName;
		std::size_t IndexedDebugFileCount = 0;
		std::unordered_map<std::string, std::uint16_t> ModuleDebugFileIndex;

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
