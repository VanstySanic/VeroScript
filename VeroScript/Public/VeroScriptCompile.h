// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptProgramPreparation.h"
#include "VeroScriptCompileInputs.h"
#include "VeroScriptCompileProcessing.h"
#include "VeroScriptScriptCompileExtensions.h"

#include "VeroScriptBytecode.h"
#include "VeroScriptDiagnostics.h"
#include "VeroScriptHostBinding.h"
#include "VeroScriptNative.h"
#include "VeroScriptPreprocessor.h"

#include <memory>
#include <optional>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace VeroScript
{
	struct FCompileExtensionManifest;
	class FModuleEnvironment;

	struct FCompileReuseStatistics
	{
		std::size_t PreprocessedModules = 0;
		std::size_t ReusedPreprocessedModules = 0;
		std::size_t ParsedModules = 0;
		std::size_t ReusedParsedModules = 0;
		std::size_t PreparedPrograms = 0;
		std::size_t ReusedPreparedPrograms = 0;
		std::size_t EmittedModules = 0;
		std::size_t CacheEvictions = 0;

		// CORE-05: deferred fragment reuse
		std::size_t ParsedDeferredFragments = 0;
		std::size_t ReusedDeferredFragments = 0;

		// CORE-06: incremental declaration & source metadata prep
		std::size_t RebuiltMetadataGroups = 0;
		std::size_t ReusedMetadataGroups = 0;
		std::size_t ReusedOutlinePrimitives = 0;
		std::size_t ReusedProcessorPhases = 0;

		// CORE-07 / CORE-08: relocatable function emission replay & fine-grained invalidation
		std::size_t EmittedFunctions = 0;
		std::size_t ReusedFunctions = 0;
		std::size_t RelocatedIndices = 0;
		std::size_t ReplayedSideEffects = 0;

		// CORE-08: categorized fallback counts & cache memory telemetry
		std::size_t FallbackQuery = 0;
		std::size_t FallbackTypeOrLayout = 0;
		std::size_t FallbackPool = 0;
		std::size_t FallbackSideEffect = 0;
		std::size_t FallbackRollback = 0;
		std::size_t CacheMemoryBytes = 0;
		std::size_t PeakCacheMemoryBytes = 0;

		// CORE-09 / CORE-11 / CORE-12: parallel compile, disk incremental cache, lazy body telemetry
		std::size_t ParallelCompiledModules = 0;
		std::size_t ParallelCompiledFunctions = 0;
		std::size_t DiskCacheHits = 0;
		std::size_t DiskCacheMisses = 0;
		std::size_t DiskCacheWrites = 0;
		std::size_t DiskCacheInvalidations = 0;
		std::size_t SkippedLazyFunctionBodies = 0;

		// INC-06: non-overlapping top-level stage timings (microseconds) + EndToEndDurationUs
		// and clearly non-additive nested sub-stage timings.
		std::uint64_t LoadDurationUs = 0;
		std::uint64_t DeclarationProcessingDurationUs = 0;
		std::uint64_t EmitDurationUs = 0;
		std::uint64_t ArchiveDurationUs = 0;
		std::uint64_t EndToEndDurationUs = 0;
		std::uint64_t ParseSubStageDurationUs = 0;
		std::uint64_t TypePrepSubStageDurationUs = 0;
		std::uint64_t MetadataSubStageDurationUs = 0;

		// INC-06: per-run deferred fragment cache outcomes
		std::size_t DeferredCacheMissNotWritten = 0;
		std::size_t DeferredCacheMissEvicted = 0;
		std::size_t DeferredCacheProofFailed = 0;
		std::size_t DeferredCacheCloneFailed = 0;
		std::size_t DeferredCacheNotWrittenTooLarge = 0;
		std::size_t DeferredCacheNotWrittenIncompleteProof = 0;
		std::size_t DeferredCacheEvictions = 0;

		// INC-06: per-run emission cache outcomes & separate capture vs replay rejection reasons
		std::size_t EmissionCacheMissNotWritten = 0;
		std::size_t EmissionCacheMissEvicted = 0;
		std::size_t EmissionCacheNotWrittenTooLarge = 0;
		std::size_t EmissionCacheEvictions = 0;
		std::size_t CaptureRejectSideEffect = 0;
		std::size_t CaptureRejectPool = 0;
		std::size_t ReplayRejectHost = 0;
		std::size_t ReplayRejectFunctionIdentity = 0;
		std::size_t ReplayRejectSymbol = 0;
		std::size_t ReplayRejectLayout = 0;
		std::size_t ReplayRejectPool = 0;
		std::size_t ReplayRejectSideEffect = 0;
		std::size_t ReplayRejectRollback = 0;

		// REPLAY-01 Phase 1: exact primary-reason breakdown of CaptureRejectSideEffect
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

		// UP-04 (J9): generated declaration parse cache telemetry
		std::size_t ParsedGeneratedDeclarations = 0;
		std::size_t ReusedGeneratedDeclarations = 0;
		std::size_t GeneratedDeclCacheProofFailed = 0;
		std::size_t GeneratedDeclCacheEvictions = 0;

		// UP-05 (J17 / J18): body-only incremental program preparation telemetry
		std::size_t IncrementalPreparedHits = 0;
		std::size_t IncrementalPreparedFallbacks = 0;
		std::size_t IncrementalPreparedHostRebinds = 0;
		std::size_t IncrementalPreparedBodiesReplaced = 0;
		EBodyDeltaRejectReason LastIncrementalPreparedRejectReason = EBodyDeltaRejectReason::None;
	};

	struct FCompileReuseSessionOptions
	{
		std::size_t MaxPreparedEntries = 32;
		std::size_t MaxDeferredFragments = 512;
		std::size_t MaxDeferredFragmentBytes = 8u * 1024u * 1024u;
		// 0 uses MaxDeferredFragmentBytes as the single-entry ceiling.
		std::size_t MaxDeferredSingleEntryBytes = 0;
		std::size_t MaxEmissionEntries = 512;
		std::size_t MaxEmissionBytes = 16u * 1024u * 1024u;
		// 0 uses MaxEmissionBytes as the single-entry ceiling.
		std::size_t MaxEmissionSingleEntryBytes = 0;
		// Opt-in per-function reuse identity tracking for benchmark/audit verification.
		bool bRecordFunctionReuseIdentities = false;
		// REPLAY-01 Phase 2: enable memory-only transactional pure shared instance prototype.
		bool bEnableSharedPureInstancePrototype = true;
		// UP-04 (J9): bounded generated declaration parse cache budgets.
		std::size_t MaxGeneratedDeclarations = 512;
		std::size_t MaxGeneratedDeclarationBytes = 8u * 1024u * 1024u;
		std::size_t MaxGeneratedDeclarationSingleEntryBytes = 0;
	};

	// Explicit, opt-in, bounded in-process reuse session shared across consecutive
	// inspections and builds. Stateless calls (without a session) remain unchanged.
	class FCompileReuseSession final
	{
	public:
		explicit FCompileReuseSession(std::size_t MaxPreparedEntries = 32);
		explicit FCompileReuseSession(const FCompileReuseSessionOptions& Options);
		~FCompileReuseSession();
		FCompileReuseSession(const FCompileReuseSession&) = delete;
		FCompileReuseSession& operator=(const FCompileReuseSession&) = delete;

		FCompileReuseStatistics GetStatistics() const;
		void ResetStatistics();
		void Clear();
		std::vector<std::string> GetLastReusedFunctionNames() const;
		std::vector<std::string> GetLastEmittedFunctionNames() const;

	private:
		friend class VeroScriptCompile;
		struct FImpl;
		std::unique_ptr<FImpl> Impl;
	};
	struct FCompileOptions
	{
		std::vector<std::string_view> ImportPaths;
		// `-D` / `#define` initial macros (`NAME` or `NAME=value`).
		std::vector<std::string_view> Defines;
		std::vector<FPredefinedMacro> PredefinedMacros;
		/**
		 * Prefer Bindings when both are set: Bindings->GetNativeFunctions() is used.
		 * Direct Natives remains for callers that only have a function table.
		 */
		const std::vector<FNativeFunction>* Natives = nullptr;
		const IHostBindingCatalog* Bindings = nullptr;
		std::vector<FSourceOverlay> SourceOverlays;
		/**
		 * Modules implicitly imported by every module in this compilation.
		 * These are ordinary imports: only exported declarations are visible and
		 * they are not re-exported. Completed public macro interfaces are available
		 * from the start of consumer source. Providers and their explicit dependencies
		 * establish these interfaces first; macro dependencies between providers
		 * require explicit imports, without implicit cyclic macro evaluation.
		 *
		 * Kept at the end to preserve positional aggregate initialization of the
		 * pre-existing public options.
		 */
		std::vector<std::string_view> ImplicitImportPaths;
		// Permit cyclic explicit/implicit import graphs (resolved in declaration phases).
		bool bAllowCircularImports = true;
		/**
		 * Entry + implicit-import modules may access one another's non-exported
		 * declarations. Project-external modules still require export/import.
		 */
		bool bAllowProjectWideAccess = false;
		// Extra standard-library roots. Kept distinct from ordinary import paths so
		// standard-library visibility, metadata and sibling localization stay intact.
		std::vector<std::string_view> StdlibSearchPaths;
		bool bBuildPreprocessLineMaps = false;
		FAnnotationProcessingOptions AnnotationProcessing;
		FCompileProcessingOptions CompileProcessing;
		FScriptCompileExtensionsOptions ScriptCompileExtensions;
		std::shared_ptr<const FModuleEnvironment> ModuleEnvironment;
		FConstantEvaluationLimits ConstantEvaluationLimits;
		// Bootstrapping a compiler extension keeps its environment's explicit
		// dependencies but does not inherit application implicit imports.
		bool bUseEnvironmentImplicitImports = true;
		bool bTrackInputSnapshot = false;
		// A host emitting suspending code must supply a resumable execution driver.
		bool bEmitCoroutineBytecode = false;
		// Optional explicit in-process reuse session (preprocessing, AST, prepared declarations/types).
		std::shared_ptr<FCompileReuseSession> ReuseSession;
		// CORE-09: Maximum parallel compilation threads (0 = auto bounded to host capacity, 1 = strict single-thread).
		std::size_t MaxParallelCompileThreads = 0;
		// CORE-11: Optional directory for disk-persistent fine-grained incremental compilation cache (opt-in).
		std::string IncrementalCacheDirectory;
		// CORE-11: Configurable maximum disk cache size in bytes (0 = default 64 MiB).
		std::size_t IncrementalCacheMaxBytes = 64u * 1024u * 1024u;
	};

	struct FCompileResult
	{
		bool bSuccess = false;
		FScriptError Error;
		std::vector<FScriptError> Diagnostics;
		std::unique_ptr<FBytecodeModule> Module;
		std::unordered_map<std::string, FPreprocessLineMap> PreprocessLineMaps;
		std::shared_ptr<const FPreparedProgram> PreparedProgram;
		// Exact modules read by the loader, including imported binary libraries.
		std::vector<std::string> LoadedModulePaths;
		// Producer dependencies for a compilation-extension package manifest.
		std::vector<FScriptCompileExtensionRoot> CompileExtensionDependencies;
		std::shared_ptr<const FCompileExtensionManifest> CompileExtensionManifest;
		std::optional<FCompileInputSnapshot> InputSnapshot;
		FCompileReuseStatistics ReuseStatistics;
	};

	enum class EDeclarationInspectionMode : std::uint8_t
	{
		Declarations,
		FullCompile
	};

	// The normal declaration pipeline, including imports and generation.
	struct FDeclarationInspectionResult
	{
		bool bSuccess = false;
		FScriptError Error;
		std::vector<FScriptError> Diagnostics;
		std::shared_ptr<const FPreparedProgram> PreparedProgram;
		std::vector<std::string> LoadedModulePaths;
		std::unordered_map<std::string, FPreprocessLineMap> PreprocessLineMaps;
		std::optional<FCompileInputSnapshot> InputSnapshot;
		// Present only in FullCompile mode, using the same prepared declarations.
		std::shared_ptr<const FBytecodeModule> CompiledModule;
		FCompileReuseStatistics ReuseStatistics;

		const std::vector<FAnnotationDeclarationView>& GetDeclarations() const noexcept;
	};

	/**
	 * Compile source/file to bytecode for tooling (debug, analysis).
	 * Does not execute the script.
	 */
	class VeroScriptCompile
	{
	public:
		static FCompileResult CompileSource(
			std::string_view Source,
			std::string_view FileLabel = "<source>",
			const FCompileOptions& Options = {});

		static FCompileResult CompileFile(
			std::string_view FilePath,
			const FCompileOptions& Options = {});

		static FDeclarationInspectionResult InspectFile(
			std::string_view FilePath,
			const FCompileOptions& Options = {});
		static FDeclarationInspectionResult InspectFile(
			std::string_view FilePath,
			const FCompileOptions& Options,
			EDeclarationInspectionMode Mode);
		static FDeclarationInspectionResult InspectSource(
			std::string_view Source,
			std::string_view FileLabel = "<source>",
			const FCompileOptions& Options = {},
			EDeclarationInspectionMode Mode = EDeclarationInspectionMode::Declarations);
	};
}
