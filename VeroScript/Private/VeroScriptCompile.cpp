// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptCompile.h"
#include "VeroScriptAnalysisControl.h"
#include "VeroScriptModuleAnalysis.h"
#include "VeroScriptModuleAnalysisInternal.h"
#include "VeroScriptJitBuild.h"
#include "ConstantEvaluation/VeroScriptConstantRequest.h"
#include "ModuleSupport/VeroScriptCompileInputTracking.h"
#include "Processing/VeroScriptProcessingSession.h"

#include "VeroScriptAst.h"
#include "VeroScriptCompiler.h"
#include "Compiler/VeroScriptDiskIncrementalCache.h"
#include "Compiler/VeroScriptEmissionCache.h"
#include "VeroScriptDiagnostics.h"
#include "VeroScriptModuleLoader.h"
#include "VeroScriptModuleEnvironment.h"
#include "VeroScriptPath.h"

#include <list>
#include <mutex>
#include <unordered_set>
#include <algorithm>
#include <chrono>
#include <optional>

namespace VeroScript
{
	namespace
	{
		struct FReuseSessionState
		{
			struct FCachedPrepared
			{
				std::string Key;
				std::shared_ptr<const FPreparedProgram> Prepared;
				std::vector<FScriptError> Diagnostics;
				FCompileInputSnapshot InputSnapshot;
			};

			explicit FReuseSessionState(const FCompileReuseSessionOptions& InOptions)
			    : SessionOptions(InOptions),
			      AnalysisSession(std::make_shared<FModuleAnalysisSession>(
			          FModuleAnalysisSessionOptions{
			              InOptions.MaxDeferredFragments,
			              InOptions.MaxDeferredFragmentBytes,
			              InOptions.MaxDeferredSingleEntryBytes})),
			      EmissionCache(std::make_shared<FCompileEmissionCache>(
			          InOptions.MaxEmissionEntries,
			          InOptions.MaxEmissionBytes,
			          InOptions.MaxEmissionSingleEntryBytes)),
			      MaxPreparedEntries(InOptions.MaxPreparedEntries ? InOptions.MaxPreparedEntries : 1)
			{
			}

			FCompileReuseSessionOptions SessionOptions;
			std::shared_ptr<FModuleAnalysisSession> AnalysisSession;
			std::shared_ptr<FCompileEmissionCache> EmissionCache;
			std::string LoadedDiskCacheDir;
			std::size_t MaxPreparedEntries = 32;
			mutable std::mutex Mutex;
			std::uint64_t Generation = 0;
			std::list<std::shared_ptr<const FCachedPrepared>> Lru;
			std::unordered_map<std::string, std::list<std::shared_ptr<const FCachedPrepared>>::iterator> Index;
			FCompileReuseStatistics Stats;
			std::vector<std::string> LastReusedFunctionNames;
			std::vector<std::string> LastEmittedFunctionNames;
		};
	}

	struct FCompileReuseSession::FImpl
	{
		explicit FImpl(const FCompileReuseSessionOptions& InOptions)
		    : State(InOptions)
		{
		}

		FReuseSessionState State;
	};

	FCompileReuseSession::FCompileReuseSession(std::size_t MaxPreparedEntries)
	{
		FCompileReuseSessionOptions Options;
		Options.MaxPreparedEntries = MaxPreparedEntries;
		Impl = std::make_unique<FImpl>(Options);
	}

	FCompileReuseSession::FCompileReuseSession(const FCompileReuseSessionOptions& Options)
	    : Impl(std::make_unique<FImpl>(Options))
	{
	}

	FCompileReuseSession::~FCompileReuseSession() = default;

	FCompileReuseStatistics FCompileReuseSession::GetStatistics() const
	{
		std::lock_guard<std::mutex> Lock(Impl->State.Mutex);
		return Impl->State.Stats;
	}

	void FCompileReuseSession::ResetStatistics()
	{
		std::lock_guard<std::mutex> Lock(Impl->State.Mutex);
		Impl->State.Stats = {};
	}

	void FCompileReuseSession::Clear()
	{
		std::lock_guard<std::mutex> Lock(Impl->State.Mutex);
		++Impl->State.Generation;
		Impl->State.Lru.clear();
		Impl->State.Index.clear();
		Impl->State.AnalysisSession = std::make_shared<FModuleAnalysisSession>(
		    FModuleAnalysisSessionOptions{
		        Impl->State.SessionOptions.MaxDeferredFragments,
		        Impl->State.SessionOptions.MaxDeferredFragmentBytes,
		        Impl->State.SessionOptions.MaxDeferredSingleEntryBytes});
		Impl->State.LoadedDiskCacheDir.clear();
		Impl->State.LastReusedFunctionNames.clear();
		Impl->State.LastEmittedFunctionNames.clear();
		if (Impl->State.EmissionCache)
		{
			Impl->State.EmissionCache->Clear();
		}
	}

	std::vector<std::string> FCompileReuseSession::GetLastReusedFunctionNames() const
	{
		std::lock_guard<std::mutex> Lock(Impl->State.Mutex);
		return Impl->State.LastReusedFunctionNames;
	}

	std::vector<std::string> FCompileReuseSession::GetLastEmittedFunctionNames() const
	{
		std::lock_guard<std::mutex> Lock(Impl->State.Mutex);
		return Impl->State.LastEmittedFunctionNames;
	}

	namespace
	{
		FCompileResult Fail(std::vector<FScriptError> Diagnostics)
		{
			FCompileResult Result;
			if (Diagnostics.empty())
			{
				Diagnostics.push_back(MakeDiagnostic("diag.compile_failed"));
			}
			const auto Primary = std::find_if(Diagnostics.begin(), Diagnostics.end(),
			    [](const auto& E)
			{
				return E.Severity == ECompileDiagnosticSeverity::Error;
			});
			Result.Error = Primary == Diagnostics.end() ? Diagnostics.front() : *Primary;
			Result.Diagnostics = std::move(Diagnostics);
			return Result;
		}

		FCompileResult Fail(FScriptError Error)
		{
			return Fail(std::vector<FScriptError>{std::move(Error)});
		}

		void ApplyOverlays(VeroScriptModuleLoader& Loader, const FCompileOptions& Options)
		{
			for (const FSourceOverlay& Overlay : Options.SourceOverlays)
			{
				Loader.SetSourceOverlay(Overlay.Path, Overlay.Source);
			}
		}

		void ApplyDefines(VeroScriptModuleLoader& Loader, const FCompileOptions& Options)
		{
			std::vector<std::string> Defines;
			Defines.reserve(Options.Defines.size());
			for (const std::string_view Define : Options.Defines)
			{
				if (!Define.empty())
				{
					Defines.emplace_back(Define);
				}
			}
			Loader.SetDefines(std::move(Defines));
			Loader.SetPredefinedMacros(Options.PredefinedMacros);
		}

		void ApplyHostTypeNames(VeroScriptModuleLoader& Loader, const IHostBindingCatalog* Bindings)
		{
			if (!Bindings)
			{
				return;
			}
			std::unordered_set<std::string> TypeNames;
			for (const FHostTypeDesc& Type : Bindings->GetTypes())
			{
				if (!Type.Name.empty())
				{
					TypeNames.insert(Type.Name);
				}
			}
			for (const FHostTypeAliasDesc& Alias : Bindings->GetTypeAliases())
			{
				if (!Alias.Name.empty())
				{
					TypeNames.insert(Alias.Name);
				}
			}
			for (const FGenericHostTypeTemplateDesc& Template :
			    Bindings->GetGenericTypeTemplates())
			{
				if (!Template.Name.empty())
				{
					TypeNames.insert(Template.Name);
				}
			}
			if (!TypeNames.empty())
			{
				Loader.SetHostTypeNames(std::move(TypeNames));
			}
		}

		FCompileResult FailFromLoader(
		    VeroScriptModuleLoader& Loader,
		    const std::string_view FallbackMessageId)
		{
			std::vector<FScriptError> Diagnostics = Loader.GetDiagnostics();
			if (Diagnostics.empty())
			{
				if (Loader.HasError())
				{
					Diagnostics.push_back(Loader.GetError());
				}
				else
				{
					Diagnostics.push_back(MakeDiagnostic(FallbackMessageId));
				}
			}
			return Fail(std::move(Diagnostics));
		}

		const std::vector<FNativeFunction>* ResolveNatives(const FCompileOptions& Options)
		{
			if (Options.Bindings)
			{
				return &Options.Bindings->GetNativeFunctions();
			}
			return Options.Natives;
		}

		std::string BuildPreparedCacheKey(
		    const std::string& BaseFingerprint,
		    const FCompileOptions& Options,
		    const FConstantEvaluationLimits& EffectiveLimits,
		    std::uint64_t ModuleResolutionFingerprint,
		    const std::optional<FCompileInputSnapshot>& Snapshot)
		{
			std::string Key;
			Key.reserve(BaseFingerprint.size() + 256);
			Key += "vs-prep-v1|";
			Key += VEROSCRIPT_CORE_IMPLEMENTATION_ID;
			Key += '|';
			Key += BaseFingerprint;
			Key += "|res:";
			Key += std::to_string(ModuleResolutionFingerprint);
			Key += "|lim:";
			Key += std::to_string(EffectiveLimits.MaxWork);
			Key += ',';
			Key += std::to_string(EffectiveLimits.MaxCallDepth);
			Key += ',';
			Key += std::to_string(EffectiveLimits.MaxExpressionDepth);
			Key += ',';
			Key += std::to_string(EffectiveLimits.MaxMemoryBytes);
			Key += ',';
			Key += std::to_string(EffectiveLimits.MaxCacheBytes);
			Key += "|env:";
			if (Options.ModuleEnvironment)
			{
				Key += Options.ModuleEnvironment->GetCompileFingerprint();
			}
			Key += "|proc:";
			if (Options.CompileProcessing.Registry)
			{
				Key += Options.CompileProcessing.Registry->GetFingerprint();
			}
			Key += ':';
			Key += Options.CompileProcessing.ImplementationFingerprint;
			Key += ':';
			Key += std::to_string(Options.CompileProcessing.MaxOperations);
			Key += ',';
			Key += std::to_string(Options.CompileProcessing.MaxSourceBytes);
			Key += "|ann:";
			Key += std::to_string(Options.AnnotationProcessing.MaxOperations);
			Key += ',';
			Key += std::to_string(Options.AnnotationProcessing.MaxSourceBytes);
			Key += ',';
			Key += std::to_string(Options.AnnotationProcessing.MaxProcessorsPerAnnotation);
			Key += "|opts:";
			Key += Options.bAllowCircularImports ? '1' : '0';
			Key += Options.bAllowProjectWideAccess ? '1' : '0';
			Key += Options.bBuildPreprocessLineMaps ? '1' : '0';
			Key += Options.bEmitCoroutineBytecode ? '1' : '0';
			Key += Options.bUseEnvironmentImplicitImports ? '1' : '0';
			for (const auto V : Options.Defines)
			{
				Key += "|D:";
				Key += V;
			}
			for (const auto& M : Options.PredefinedMacros)
			{
				Key += "|M:";
				Key += M.Name;
				Key += '=';
				Key += M.Body;
				Key += M.bVariadic ? ":1" : ":0";
				for (const auto& P : M.Parameters)
				{
					Key += ',';
					Key += P;
				}
			}
			if (Snapshot)
			{
				for (const auto& File : Snapshot->Files)
				{
					Key += "|f:";
					Key += File.PhysicalPath;
					Key += '=';
					Key += File.Sha256;
				}
				for (const auto& Res : Snapshot->Resolutions)
				{
					Key += "|r:";
					Key += Res.RequestedPath;
					Key += '=';
					Key += Res.PhysicalPath;
				}
			}
			return Key;
		}

		FCompileResult CompileProgram(
		    std::unique_ptr<FProgram> Program,
		    const FCompileOptions& Options,
		    const std::vector<FNativeFunction>* Natives,
		    const IHostBindingCatalog* Bindings, const FConstantEvaluationLimits& Limits,
		    const bool bInspect, const bool bEmitCoroutineBytecode,
		    std::uint64_t ModuleResolutionFingerprint,
		    const std::optional<FCompileInputSnapshot>& PreSnapshot,
		    CompileInputs::FTrackingScope* ActiveTracking,
		    FReuseSessionState* ReuseImpl,
		    const std::vector<std::string>& LoadedModulePaths,
		    FCompileReuseStatistics& CallStats)
		{
			if (Natives)
			{
				std::unordered_set<std::string> Signatures;
				for (const FNativeFunction& Native : *Natives)
				{
					if (!Signatures.insert(std::to_string(Native.Name.size()) + ':' + Native.Name + NativeParameterSignature(Native)).second)
					{
						return Fail(MakeDiagnostic("diag.registernative_duplicate_name", {}, {Native.Name}));
					}
					if (!NativeParamFlagsAreValid(Native))
					{
						return Fail(MakeDiagnostic(
						    "diag.invalid_native_parameter_flags",
						    {},
						    {Native.Name}));
					}
					if (!NativeFunctionContainerMetadataIsValid(Native))
					{
						return Fail(MakeDiagnostic(
						    "diag.invalid_native_container_metadata",
						    {},
						    {Native.Name}));
					}
				}
			}
			const auto EffectiveLimits = CurrentConstantEvaluationRequest() ? CurrentConstantEvaluationRequest()->Limits : Limits;
			Program->ConstantEvaluationLimits = EffectiveLimits;

			std::shared_ptr<const FPreparedProgram> Prepared;
			std::vector<FScriptError> PrepDiagnostics;
			std::string CacheKey;
			bool bCanCachePrepared = false;
			std::uint64_t PrepareGeneration = 0;
			if (ReuseImpl && PreSnapshot && PreSnapshot->bComplete &&
			    !Program->bDeclarationsPrepared &&
			    !Program->ScriptCompileExtensionTask &&
			    !Options.AnnotationProcessing.Registry &&
			    Options.SourceOverlays.empty() &&
			    !Options.CompileProcessing.PrepareSource &&
			    (!Options.CompileProcessing.ReadDependency || Options.ModuleEnvironment != nullptr) &&
			    !Options.AnnotationProcessing.ReadDependency &&
			    Options.CompileProcessing.InitialDependencies.empty() &&
			    Options.CompileProcessing.bCacheable &&
			    Options.ScriptCompileExtensions.Roots.empty() &&
			    EffectiveLimits.MaxWork && EffectiveLimits.MaxCallDepth &&
			    EffectiveLimits.MaxExpressionDepth && EffectiveLimits.MaxMemoryBytes)
			{
				std::string InputFp;
				if (!VeroScriptProgramPreparation::TryGetCacheInputFingerprint(*Program, Options.AnnotationProcessing, InputFp, Natives, Bindings))
				{
					InputFp = "env-entry|" + Program->EntryModulePath + "|b:" +
					    (Bindings ? std::to_string(Bindings->GetRevision()) : "0") +
					    "|n:" + (Natives ? std::to_string(Natives->size()) : "0");
				}
				CacheKey = BuildPreparedCacheKey(InputFp, Options, EffectiveLimits, ModuleResolutionFingerprint, PreSnapshot);
				bCanCachePrepared = true;
				std::shared_ptr<const FReuseSessionState::FCachedPrepared> Candidate;
				{
					std::lock_guard<std::mutex> Lock(ReuseImpl->Mutex);
					PrepareGeneration = ReuseImpl->Generation;
					const auto It = ReuseImpl->Index.find(CacheKey);
					if (It != ReuseImpl->Index.end())
					{
						Candidate = *It->second;
					}
				}
				if (Candidate)
				{
					bool bCandidateValid = false;
					{
						CompileInputs::FTrackingSuspendScope SuspendTracking;
						bCandidateValid = Candidate->Prepared && Candidate->Prepared->IsCacheable() &&
						    Candidate->Prepared->MatchesHost(Natives, Bindings) &&
						    Candidate->Prepared->MatchesProcessing(Options.CompileProcessing, Bindings) &&
						    Candidate->Prepared->MatchesDependencies(Options.CompileProcessing) &&
						    Candidate->InputSnapshot.HasGenerationPhaseProof() &&
						    Candidate->InputSnapshot.AreInputsCurrent();
					}
					bool bAcceptedHit = false;
					{
						std::lock_guard<std::mutex> Lock(ReuseImpl->Mutex);
						if (ReuseImpl->Generation == PrepareGeneration)
						{
							const auto It = ReuseImpl->Index.find(CacheKey);
							if (It != ReuseImpl->Index.end() && *It->second == Candidate)
							{
								if (bCandidateValid)
								{
									Prepared = Candidate->Prepared;
									PrepDiagnostics = Candidate->Diagnostics;
									ReuseImpl->Lru.splice(ReuseImpl->Lru.begin(), ReuseImpl->Lru, It->second);
									++CallStats.ReusedPreparedPrograms;
									bAcceptedHit = true;
								}
								else
								{
									ReuseImpl->Lru.erase(It->second);
									ReuseImpl->Index.erase(It);
								}
							}
						}
						else
						{
							PrepareGeneration = ReuseImpl->Generation;
						}
					}
					if (bAcceptedHit && ActiveTracking)
					{
						ActiveTracking->Merge(Candidate->InputSnapshot);
					}
				}
			}

			if (!Prepared)
			{
				const auto PrepStart = std::chrono::steady_clock::now();
				auto ProcSession = Program->CompileProcessingSession;
				auto Preparation = VeroScriptProgramPreparation::Prepare(std::move(Program), Options.AnnotationProcessing, Natives, Bindings);
				CallStats.DeclarationProcessingDurationUs += static_cast<std::uint64_t>(
				    std::chrono::duration_cast<std::chrono::microseconds>(
				        std::chrono::steady_clock::now() - PrepStart)
				        .count());
				++CallStats.PreparedPrograms;
				if (ProcSession)
				{
					CallStats.RebuiltMetadataGroups += ProcSession->RebuiltMetadataGroups;
					CallStats.ReusedMetadataGroups += ProcSession->ReusedMetadataGroups;
					CallStats.ReusedOutlinePrimitives += ProcSession->ReusedOutlinePrimitives;
					CallStats.ReusedProcessorPhases += ProcSession->ReusedProcessorPhases;
					CallStats.ParseSubStageDurationUs += ProcSession->ParseSubStageDurationUs;
					CallStats.TypePrepSubStageDurationUs += ProcSession->TypePrepSubStageDurationUs;
					CallStats.MetadataSubStageDurationUs += ProcSession->MetadataSubStageDurationUs;
				}
				if (!Preparation.Succeeded()) return Fail(std::move(Preparation.Diagnostics));
				Prepared = std::move(Preparation.Prepared);
				PrepDiagnostics = std::move(Preparation.Diagnostics);
				const bool bCancelled = ActiveAnalysisControl && ActiveAnalysisControl->ShouldCancel && ActiveAnalysisControl->ShouldCancel();
				if (ReuseImpl && bCanCachePrepared && Prepared && Prepared->IsCacheable() && !bCancelled && ActiveTracking)
				{
					auto FullSnapshot = ActiveTracking->SnapshotView(true, ModuleResolutionFingerprint, true);
					if (FullSnapshot.HasGenerationPhaseProof())
					{
						auto CachedEntry = std::make_shared<FReuseSessionState::FCachedPrepared>(
						    FReuseSessionState::FCachedPrepared{CacheKey, Prepared, PrepDiagnostics, std::move(FullSnapshot)});
						std::lock_guard<std::mutex> Lock(ReuseImpl->Mutex);
						if (ReuseImpl->Generation == PrepareGeneration)
						{
							const auto Existing = ReuseImpl->Index.find(CacheKey);
							if (Existing != ReuseImpl->Index.end())
							{
								ReuseImpl->Lru.erase(Existing->second);
								ReuseImpl->Index.erase(Existing);
							}
							while (ReuseImpl->Lru.size() >= ReuseImpl->MaxPreparedEntries)
							{
								ReuseImpl->Index.erase(ReuseImpl->Lru.back()->Key);
								ReuseImpl->Lru.pop_back();
								++CallStats.CacheEvictions;
							}
							ReuseImpl->Lru.push_front(std::move(CachedEntry));
							ReuseImpl->Index.emplace(CacheKey, ReuseImpl->Lru.begin());
						}
					}
				}
			}

			VeroScriptCompiler Compiler;
			Compiler.SetEmitCoroutineBytecode(bEmitCoroutineBytecode);
			Compiler.SetMaxParallelCompileThreads(Options.MaxParallelCompileThreads);
			std::unique_ptr<FBytecodeModule> Module;
			std::optional<FCompileEmissionScope> EmissionScope;
			std::uint64_t EmitGeneration = 0;
			const bool bDiskCacheEligible = !bInspect &&
			    !Options.IncrementalCacheDirectory.empty() &&
			    Options.CompileProcessing.bCacheable &&
			    Prepared && Prepared->IsCacheable() &&
			    PrepDiagnostics.empty();
			std::shared_ptr<FCompileEmissionCache> ActiveEmissionCache;
			bool bShouldLoadFromDisk = false;
			if (!bInspect && ReuseImpl)
			{
				std::lock_guard<std::mutex> Lock(ReuseImpl->Mutex);
				EmitGeneration = ReuseImpl->Generation;
				ActiveEmissionCache = ReuseImpl->EmissionCache;
				if (bDiskCacheEligible && ReuseImpl->LoadedDiskCacheDir != Options.IncrementalCacheDirectory)
				{
					bShouldLoadFromDisk = true;
				}
			}
			else if (bDiskCacheEligible)
			{
				ActiveEmissionCache = std::make_shared<FCompileEmissionCache>();
				bShouldLoadFromDisk = true;
			}
			if (bDiskCacheEligible && ActiveEmissionCache && bShouldLoadFromDisk)
			{
				const auto ArchiveLoadStart = std::chrono::steady_clock::now();
				DiskIncrementalCache::FDiskCacheStats DiskLoadStats;
				DiskIncrementalCache::LoadModulesIntoCache(
				    Options.IncrementalCacheDirectory,
				    LoadedModulePaths,
				    *ActiveEmissionCache,
				    Options.MaxParallelCompileThreads,
				    DiskLoadStats);
				CallStats.ArchiveDurationUs += static_cast<std::uint64_t>(
				    std::chrono::duration_cast<std::chrono::microseconds>(
				        std::chrono::steady_clock::now() - ArchiveLoadStart)
				        .count());
				CallStats.DiskCacheHits += DiskLoadStats.Hits;
				CallStats.DiskCacheMisses += DiskLoadStats.Misses;
				CallStats.DiskCacheInvalidations += DiskLoadStats.Invalidations;
				if (ReuseImpl)
				{
					std::lock_guard<std::mutex> Lock(ReuseImpl->Mutex);
					if (ReuseImpl->Generation == EmitGeneration)
					{
						ReuseImpl->LoadedDiskCacheDir = Options.IncrementalCacheDirectory;
					}
				}
			}
			const bool bRecordIdentities = ReuseImpl && ReuseImpl->SessionOptions.bRecordFunctionReuseIdentities;
			if (ActiveEmissionCache)
			{
				EmissionScope.emplace(ActiveEmissionCache, bRecordIdentities);
			}
			const auto EmitStart = std::chrono::steady_clock::now();
			const bool Success = bInspect
			    ? Compiler.InspectPrepared(*Prepared, Natives, Bindings)
			    : bool(Module = Compiler.CompilePrepared(*Prepared, Natives, Bindings));
			CallStats.EmitDurationUs += static_cast<std::uint64_t>(
			    std::chrono::duration_cast<std::chrono::microseconds>(
			        std::chrono::steady_clock::now() - EmitStart)
			        .count());
			CallStats.ParallelCompiledFunctions += Compiler.GetParallelCompiledFunctions();
			CallStats.SkippedLazyFunctionBodies += Compiler.GetSkippedLazyFunctionBodies();
			if (EmissionScope)
			{
				CallStats.EmittedFunctions += EmissionScope->Stats.EmittedFunctions;
				CallStats.ReusedFunctions += EmissionScope->Stats.ReusedFunctions;
				CallStats.RelocatedIndices += EmissionScope->Stats.RelocatedIndices;
				CallStats.ReplayedSideEffects += EmissionScope->Stats.ReplayedSideEffects;
				CallStats.FallbackQuery += EmissionScope->Stats.FallbackQuery;
				CallStats.FallbackTypeOrLayout += EmissionScope->Stats.FallbackTypeOrLayout;
				CallStats.FallbackPool += EmissionScope->Stats.FallbackPool;
				CallStats.FallbackSideEffect += EmissionScope->Stats.FallbackSideEffect;
				CallStats.FallbackRollback += EmissionScope->Stats.FallbackRollback;
				CallStats.EmissionCacheMissNotWritten += EmissionScope->Stats.MissNotWritten;
				CallStats.EmissionCacheMissEvicted += EmissionScope->Stats.MissEvicted;
				CallStats.CaptureRejectSideEffect += EmissionScope->Stats.CaptureRejectSideEffect;
				CallStats.CaptureRejectPool += EmissionScope->Stats.CaptureRejectPool;
				CallStats.ReplayRejectHost += EmissionScope->Stats.ReplayRejectHost;
				CallStats.ReplayRejectFunctionIdentity += EmissionScope->Stats.ReplayRejectFunctionIdentity;
				CallStats.ReplayRejectSymbol += EmissionScope->Stats.ReplayRejectSymbol;
				CallStats.ReplayRejectLayout += EmissionScope->Stats.ReplayRejectLayout;
				CallStats.ReplayRejectPool += EmissionScope->Stats.ReplayRejectPool;
				CallStats.ReplayRejectSideEffect += EmissionScope->Stats.ReplayRejectSideEffect;
				CallStats.ReplayRejectRollback += EmissionScope->Stats.ReplayRejectRollback;
				if (ReuseImpl && bRecordIdentities)
				{
					std::lock_guard<std::mutex> Lock(ReuseImpl->Mutex);
					ReuseImpl->LastReusedFunctionNames = std::move(EmissionScope->ReusedFunctionNames);
					ReuseImpl->LastEmittedFunctionNames = std::move(EmissionScope->EmittedFunctionNames);
				}
				const bool bCancelled = ActiveAnalysisControl && ActiveAnalysisControl->ShouldCancel && ActiveAnalysisControl->ShouldCancel();
				if (Success && !Compiler.HasError() && !bCancelled && !EmissionScope->PendingRecords.empty())
				{
					auto PendingForDisk = bDiskCacheEligible && Compiler.GetDiagnostics().empty() && PrepDiagnostics.empty()
					    ? EmissionScope->PendingRecords
					    : std::vector<std::shared_ptr<const FRelocatableFunctionRecord>>{};
					FEmissionCommitStats CommitStats;
					if (ReuseImpl)
					{
						std::lock_guard<std::mutex> Lock(ReuseImpl->Mutex);
						if (ReuseImpl->Generation == EmitGeneration && ReuseImpl->EmissionCache)
						{
							CommitStats = ReuseImpl->EmissionCache->CommitBatch(std::move(EmissionScope->PendingRecords));
						}
					}
					else if (ActiveEmissionCache)
					{
						CommitStats = ActiveEmissionCache->CommitBatch(std::move(EmissionScope->PendingRecords));
					}
					CallStats.EmissionCacheEvictions += CommitStats.Evictions;
					CallStats.EmissionCacheNotWrittenTooLarge += CommitStats.NotWrittenTooLarge;
					if (!PendingForDisk.empty() && ActiveEmissionCache)
					{
						const auto ArchiveSaveStart = std::chrono::steady_clock::now();
						DiskIncrementalCache::FDiskCacheStats DiskSaveStats;
						DiskIncrementalCache::SaveRecordsToDisk(
						    Options.IncrementalCacheDirectory,
						    PendingForDisk,
						    *ActiveEmissionCache,
						    Options.IncrementalCacheMaxBytes,
						    DiskSaveStats);
						CallStats.ArchiveDurationUs += static_cast<std::uint64_t>(
						    std::chrono::duration_cast<std::chrono::microseconds>(
						        std::chrono::steady_clock::now() - ArchiveSaveStart)
						        .count());
						CallStats.DiskCacheWrites += DiskSaveStats.Writes;
					}
				}
			}
			if (!Success || Compiler.HasError())
			{
				std::vector<FScriptError> Diagnostics = Compiler.GetDiagnostics();
				if (Diagnostics.empty())
				{
					Diagnostics.push_back(Compiler.GetError());
				}
				Diagnostics.insert(Diagnostics.begin(), PrepDiagnostics.begin(), PrepDiagnostics.end());
				return Fail(std::move(Diagnostics));
			}
			if (!bInspect && Module)
			{
				++CallStats.EmittedModules;
			}
			FCompileResult Result;
			Result.bSuccess = true;
			Result.Module = std::move(Module);
			Result.PreparedProgram = std::move(Prepared);
			Result.Diagnostics = std::move(PrepDiagnostics);
			return Result;
		}
		FCompileResult CompileInput(const std::optional<std::string_view> Source,
		    const std::string_view Path, const FCompileOptions& Options, const bool bInspect,
		    FReuseSessionState* ReuseImpl,
		    const CompileInputs::FLibraryReadScope::FObserver* RecordLibrary = nullptr)
		try
		{
			const auto EndToEndStart = std::chrono::steady_clock::now();
			FConstantEvaluationRequestScope ConstantRequest(Options.ConstantEvaluationLimits);
			if (Options.ModuleEnvironment && Options.CompileProcessing.ModuleEnvironment != Options.ModuleEnvironment)
			{
				auto Effective = Options;
				std::string Failure;
				if (!Options.ModuleEnvironment->Apply(Effective, Failure))
				{
					FScriptError E;
					E.Message = Failure;
					return Fail(std::move(E));
				}
				return CompileInput(Source, Path, Effective, bInspect, ReuseImpl, RecordLibrary);
			}
			std::optional<FModuleAnalysisScope> AnalysisScope;
			if (ReuseImpl)
			{
				std::shared_ptr<FModuleAnalysisSession> AnalysisSession;
				{
					std::lock_guard<std::mutex> Lock(ReuseImpl->Mutex);
					AnalysisSession = ReuseImpl->AnalysisSession;
				}
				AnalysisScope.emplace(std::move(AnalysisSession));
			}
			CompileInputs::FTrackingScope Tracking(Options.bTrackInputSnapshot || ReuseImpl != nullptr);
			auto* const Inputs = CompileInputs::FTrackingScope::Current();
			if (Inputs)
			{
				if (Source)
				{
					Inputs->Supplied(Path, *Source);
				}
				if (Options.bTrackInputSnapshot && Options.CompileProcessing.PrepareSource)
				{
					Inputs->Incomplete("external source preparation callback");
				}
				if (Options.AnnotationProcessing.ReadDependency ||
				    (Options.CompileProcessing.ReadDependency && !Options.ModuleEnvironment))
				{
					Inputs->Incomplete("external compile dependency reader");
				}
				if (!Options.CompileProcessing.InitialDependencies.empty())
				{
					Inputs->Incomplete("pre-supplied compile dependencies");
				}
			}
			VeroScriptModuleLoader Loader(Source ? std::string_view{} : Path,
			    Options.ModuleEnvironment, Options.bUseEnvironmentImplicitImports);
			auto Processing = Options.CompileProcessing;
			if (Options.Bindings)
			{
				for (auto Definition : GetAnnotationDefinitions(*Options.Bindings))
				{
					Processing.AnnotationDefinitions.push_back(std::move(Definition));
				}
			}

			Loader.SetScriptCompileExtensions(Options.ScriptCompileExtensions);
			Loader.SetCompileProcessing(std::move(Processing));
			Loader.SetBuildPreprocessLineMaps(Options.bBuildPreprocessLineMaps);
			for (const std::string_view StdlibPath : Options.StdlibSearchPaths)
			{
				Loader.AddStdlibSearchRoot(std::string(StdlibPath));
			}
			for (const std::string_view ImportPath : Options.ImportPaths)
			{
				Loader.AddImportPath(std::string(ImportPath));
			}
			for (const std::string_view ImplicitImportPath : Options.ImplicitImportPaths)
			{
				Loader.AddImplicitImportPath(std::string(ImplicitImportPath));
			}
			Loader.SetAllowCircularImports(Options.bAllowCircularImports);
			Loader.SetAllowProjectWideAccess(Options.bAllowProjectWideAccess);
			Loader.SetMaxParallelCompileThreads(Options.MaxParallelCompileThreads);
			ApplyOverlays(Loader, Options);
			ApplyDefines(Loader, Options);
			ApplyHostTypeNames(Loader, Options.Bindings);
			const auto LoadStart = std::chrono::steady_clock::now();
			auto Program = [&]
			{
				if (RecordLibrary)
				{
					CompileInputs::FLibraryReadScope Reads(Loader, *RecordLibrary);
					return Loader.LoadSourceModule(*Source, Path);
				}
				return Source ? Loader.LoadSourceModule(*Source, Path) : Loader.LoadMainModule();
			}();
			const std::uint64_t LoadDurationUs = static_cast<std::uint64_t>(
			    std::chrono::duration_cast<std::chrono::microseconds>(
			        std::chrono::steady_clock::now() - LoadStart)
			        .count());
			if (Loader.HasError() || !Program)
			{
				auto Result = FailFromLoader(Loader, Source ? "diag.failed_to_load_source_module" : "diag.failed_to_load_module");
				if (Inputs == &Tracking && Options.bTrackInputSnapshot)
				{
					Result.InputSnapshot = Tracking.Finish(false, Loader.GetModuleResolutionFingerprint(), false);
				}
				return Result;
			}
			FCompileReuseStatistics CallStats;
			CallStats.LoadDurationUs = LoadDurationUs;
			const auto& LoadStats = Loader.GetAnalysisStatistics();
			CallStats.PreprocessedModules = LoadStats.PreprocessedModules;
			CallStats.ReusedPreprocessedModules = LoadStats.ReusedPreprocessedModules;
			CallStats.ParsedModules = LoadStats.ParsedModules;
			CallStats.ReusedParsedModules = LoadStats.ReusedParsedModules;
			CallStats.ParallelCompiledModules = Loader.GetParallelCompiledModules();
			std::vector<std::string> LoadedPathsList(Loader.GetLoadedModulePaths().begin(), Loader.GetLoadedModulePaths().end());
			std::sort(LoadedPathsList.begin(), LoadedPathsList.end());
			std::optional<FCompileInputSnapshot> PreSnapshot;
			if (Inputs == &Tracking)
			{
				PreSnapshot = Tracking.SnapshotView(true, Loader.GetModuleResolutionFingerprint(), false);
			}
			auto Result = CompileProgram(std::move(Program), Options, ResolveNatives(Options),
			    Options.Bindings, Options.ConstantEvaluationLimits, bInspect, Options.bEmitCoroutineBytecode,
			    Loader.GetModuleResolutionFingerprint(), PreSnapshot,
			    Inputs == &Tracking ? &Tracking : nullptr, ReuseImpl, LoadedPathsList, CallStats);
			std::optional<FCompileInputSnapshot> FinishedSnapshot;
			if (Inputs == &Tracking)
			{
				FinishedSnapshot = Tracking.Finish(Result.bSuccess, Loader.GetModuleResolutionFingerprint(), true);
			}
			if (ReuseImpl)
			{
				const auto DefStats = ModuleAnalysisInternal::ConsumeActiveDeferredStats();
				CallStats.ParsedDeferredFragments += DefStats.ParsedFragments;
				CallStats.ReusedDeferredFragments += DefStats.ReusedFragments;
				CallStats.DeferredCacheMissNotWritten += DefStats.MissNotWritten;
				CallStats.DeferredCacheMissEvicted += DefStats.MissEvicted;
				CallStats.DeferredCacheProofFailed += DefStats.ProofFailed;
				CallStats.DeferredCacheCloneFailed += DefStats.CloneFailed;
				CallStats.DeferredCacheNotWrittenTooLarge += DefStats.NotWrittenTooLarge;
				CallStats.DeferredCacheNotWrittenIncompleteProof += DefStats.NotWrittenIncompleteProof;
				CallStats.DeferredCacheEvictions += DefStats.Evictions;
				std::size_t CurMem = 0, PeakMem = 0;
				ModuleAnalysisInternal::GetActiveSessionMemory(CurMem, PeakMem);
				std::size_t EmitCur = 0, EmitPeak = 0;
				{
					std::lock_guard<std::mutex> Lock(ReuseImpl->Mutex);
					if (ReuseImpl->EmissionCache)
					{
						EmitCur = ReuseImpl->EmissionCache->GetMemoryBytes();
						EmitPeak = ReuseImpl->EmissionCache->GetPeakMemoryBytes();
					}
				}
				CallStats.CacheMemoryBytes = CurMem + EmitCur;
				CallStats.PeakCacheMemoryBytes = PeakMem + EmitPeak;
			}
			CallStats.EndToEndDurationUs = static_cast<std::uint64_t>(
			    std::chrono::duration_cast<std::chrono::microseconds>(
			        std::chrono::steady_clock::now() - EndToEndStart)
			        .count());
			Result.ReuseStatistics = CallStats;
			if (ReuseImpl)
			{
				std::lock_guard<std::mutex> Lock(ReuseImpl->Mutex);
				ReuseImpl->Stats.PreprocessedModules += CallStats.PreprocessedModules;
				ReuseImpl->Stats.ReusedPreprocessedModules += CallStats.ReusedPreprocessedModules;
				ReuseImpl->Stats.ParsedModules += CallStats.ParsedModules;
				ReuseImpl->Stats.ReusedParsedModules += CallStats.ReusedParsedModules;
				ReuseImpl->Stats.PreparedPrograms += CallStats.PreparedPrograms;
				ReuseImpl->Stats.ReusedPreparedPrograms += CallStats.ReusedPreparedPrograms;
				ReuseImpl->Stats.EmittedModules += CallStats.EmittedModules;
				ReuseImpl->Stats.CacheEvictions += CallStats.CacheEvictions;
				ReuseImpl->Stats.ParsedDeferredFragments += CallStats.ParsedDeferredFragments;
				ReuseImpl->Stats.ReusedDeferredFragments += CallStats.ReusedDeferredFragments;
				ReuseImpl->Stats.RebuiltMetadataGroups += CallStats.RebuiltMetadataGroups;
				ReuseImpl->Stats.ReusedMetadataGroups += CallStats.ReusedMetadataGroups;
				ReuseImpl->Stats.ReusedOutlinePrimitives += CallStats.ReusedOutlinePrimitives;
				ReuseImpl->Stats.ReusedProcessorPhases += CallStats.ReusedProcessorPhases;
				ReuseImpl->Stats.EmittedFunctions += CallStats.EmittedFunctions;
				ReuseImpl->Stats.ReusedFunctions += CallStats.ReusedFunctions;
				ReuseImpl->Stats.RelocatedIndices += CallStats.RelocatedIndices;
				ReuseImpl->Stats.ReplayedSideEffects += CallStats.ReplayedSideEffects;
				ReuseImpl->Stats.FallbackQuery += CallStats.FallbackQuery;
				ReuseImpl->Stats.FallbackTypeOrLayout += CallStats.FallbackTypeOrLayout;
				ReuseImpl->Stats.FallbackPool += CallStats.FallbackPool;
				ReuseImpl->Stats.FallbackSideEffect += CallStats.FallbackSideEffect;
				ReuseImpl->Stats.FallbackRollback += CallStats.FallbackRollback;
				ReuseImpl->Stats.ParallelCompiledModules += CallStats.ParallelCompiledModules;
				ReuseImpl->Stats.ParallelCompiledFunctions += CallStats.ParallelCompiledFunctions;
				ReuseImpl->Stats.DiskCacheHits += CallStats.DiskCacheHits;
				ReuseImpl->Stats.DiskCacheMisses += CallStats.DiskCacheMisses;
				ReuseImpl->Stats.DiskCacheWrites += CallStats.DiskCacheWrites;
				ReuseImpl->Stats.DiskCacheInvalidations += CallStats.DiskCacheInvalidations;
				ReuseImpl->Stats.SkippedLazyFunctionBodies += CallStats.SkippedLazyFunctionBodies;
				ReuseImpl->Stats.LoadDurationUs += CallStats.LoadDurationUs;
				ReuseImpl->Stats.DeclarationProcessingDurationUs += CallStats.DeclarationProcessingDurationUs;
				ReuseImpl->Stats.EmitDurationUs += CallStats.EmitDurationUs;
				ReuseImpl->Stats.ArchiveDurationUs += CallStats.ArchiveDurationUs;
				ReuseImpl->Stats.EndToEndDurationUs += CallStats.EndToEndDurationUs;
				ReuseImpl->Stats.ParseSubStageDurationUs += CallStats.ParseSubStageDurationUs;
				ReuseImpl->Stats.TypePrepSubStageDurationUs += CallStats.TypePrepSubStageDurationUs;
				ReuseImpl->Stats.MetadataSubStageDurationUs += CallStats.MetadataSubStageDurationUs;
				ReuseImpl->Stats.DeferredCacheMissNotWritten += CallStats.DeferredCacheMissNotWritten;
				ReuseImpl->Stats.DeferredCacheMissEvicted += CallStats.DeferredCacheMissEvicted;
				ReuseImpl->Stats.DeferredCacheProofFailed += CallStats.DeferredCacheProofFailed;
				ReuseImpl->Stats.DeferredCacheCloneFailed += CallStats.DeferredCacheCloneFailed;
				ReuseImpl->Stats.DeferredCacheNotWrittenTooLarge += CallStats.DeferredCacheNotWrittenTooLarge;
				ReuseImpl->Stats.DeferredCacheNotWrittenIncompleteProof += CallStats.DeferredCacheNotWrittenIncompleteProof;
				ReuseImpl->Stats.DeferredCacheEvictions += CallStats.DeferredCacheEvictions;
				ReuseImpl->Stats.EmissionCacheMissNotWritten += CallStats.EmissionCacheMissNotWritten;
				ReuseImpl->Stats.EmissionCacheMissEvicted += CallStats.EmissionCacheMissEvicted;
				ReuseImpl->Stats.EmissionCacheNotWrittenTooLarge += CallStats.EmissionCacheNotWrittenTooLarge;
				ReuseImpl->Stats.EmissionCacheEvictions += CallStats.EmissionCacheEvictions;
				ReuseImpl->Stats.CaptureRejectSideEffect += CallStats.CaptureRejectSideEffect;
				ReuseImpl->Stats.CaptureRejectPool += CallStats.CaptureRejectPool;
				ReuseImpl->Stats.ReplayRejectHost += CallStats.ReplayRejectHost;
				ReuseImpl->Stats.ReplayRejectFunctionIdentity += CallStats.ReplayRejectFunctionIdentity;
				ReuseImpl->Stats.ReplayRejectSymbol += CallStats.ReplayRejectSymbol;
				ReuseImpl->Stats.ReplayRejectLayout += CallStats.ReplayRejectLayout;
				ReuseImpl->Stats.ReplayRejectPool += CallStats.ReplayRejectPool;
				ReuseImpl->Stats.ReplayRejectSideEffect += CallStats.ReplayRejectSideEffect;
				ReuseImpl->Stats.ReplayRejectRollback += CallStats.ReplayRejectRollback;
				ReuseImpl->Stats.CacheMemoryBytes = CallStats.CacheMemoryBytes;
				if (CallStats.PeakCacheMemoryBytes > ReuseImpl->Stats.PeakCacheMemoryBytes)
				{
					ReuseImpl->Stats.PeakCacheMemoryBytes = CallStats.PeakCacheMemoryBytes;
				}
			}
			Result.LoadedModulePaths.assign(Loader.GetLoadedModulePaths().begin(), Loader.GetLoadedModulePaths().end());
			std::sort(Result.LoadedModulePaths.begin(), Result.LoadedModulePaths.end());
			if (Options.bBuildPreprocessLineMaps)
			{
				for (const auto& LoadedPath : Loader.GetLoadedModulePaths())
				{
					if (const auto Map = Loader.GetPreprocessLineMap(LoadedPath))
					{
						Result.PreprocessLineMaps.emplace(PathUtil::IdentityKey(LoadedPath), *Map);
					}
				}
			}
			if (Options.bTrackInputSnapshot && FinishedSnapshot)
			{
				if (!Result.bSuccess)
				{
					FinishedSnapshot->bCacheable = false;
				}
				Result.InputSnapshot = std::move(FinishedSnapshot);
			}
			if (Result.InputSnapshot && Result.PreparedProgram && !Result.PreparedProgram->IsCacheable())
			{
				Result.InputSnapshot->bCacheable = false;
				Result.InputSnapshot->ReuseFailures.push_back("declaration preparation opted out of reuse");
			}
			return Result;
		}
		catch (const CompileInputs::FInputChanged& Failure)
		{
			FScriptError Error;
			Error.Location = FSourceLocation{Path, 1, 1};
			Error.Message = Failure.what();
			return Fail(std::move(Error));
		}
	}

	FCompileResult CompileInputs::CompileSourceWithLibraryReads(const std::string_view Source,
	    const std::string_view Path, const FCompileOptions& Options, const FLibraryReadScope::FObserver& RecordLibrary)
	{
		return CompileInput(Source, Path, Options, false, nullptr, &RecordLibrary);
	}

	FCompileResult VeroScriptCompile::CompileSource(
	    const std::string_view Source, const std::string_view FileLabel, const FCompileOptions& Options)
	{
		return CompileInput(Source, FileLabel, Options, false, Options.ReuseSession ? &Options.ReuseSession->Impl->State : nullptr);
	}

	FCompileResult VeroScriptCompile::CompileFile(
	    const std::string_view FilePath, const FCompileOptions& Options)
	{
		return CompileInput(std::nullopt, FilePath, Options, false, Options.ReuseSession ? &Options.ReuseSession->Impl->State : nullptr);
	}

	namespace
	{
		FDeclarationInspectionResult MakeDeclarationInspection(FCompileResult Result)
		{
			return {Result.bSuccess, std::move(Result.Error), std::move(Result.Diagnostics),
			    std::move(Result.PreparedProgram), std::move(Result.LoadedModulePaths),
			    std::move(Result.PreprocessLineMaps), std::move(Result.InputSnapshot), std::move(Result.Module),
			    Result.ReuseStatistics};
		}
	}

	const std::vector<FAnnotationDeclarationView>& FDeclarationInspectionResult::GetDeclarations() const noexcept
	{
		static const std::vector<FAnnotationDeclarationView> Empty;
		return PreparedProgram ? PreparedProgram->GetDeclarations() : Empty;
	}

	FDeclarationInspectionResult VeroScriptCompile::InspectFile(
	    const std::string_view FilePath, const FCompileOptions& Options)
	{
		return InspectFile(FilePath, Options, EDeclarationInspectionMode::Declarations);
	}

	FDeclarationInspectionResult VeroScriptCompile::InspectFile(
	    const std::string_view FilePath, const FCompileOptions& Options, const EDeclarationInspectionMode Mode)
	{
		return MakeDeclarationInspection(CompileInput(std::nullopt, FilePath, Options,
		    Mode == EDeclarationInspectionMode::Declarations,
		    Options.ReuseSession ? &Options.ReuseSession->Impl->State : nullptr));
	}

	FDeclarationInspectionResult VeroScriptCompile::InspectSource(
	    const std::string_view Source, const std::string_view FileLabel, const FCompileOptions& Options,
	    const EDeclarationInspectionMode Mode)
	{
		return MakeDeclarationInspection(CompileInput(Source, FileLabel, Options,
		    Mode == EDeclarationInspectionMode::Declarations,
		    Options.ReuseSession ? &Options.ReuseSession->Impl->State : nullptr));
	}
}
