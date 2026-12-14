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
		std::size_t EstimatePreparedMemoryBytes(const FPreparedProgram& Prepared)
		{
			std::size_t Bytes = 4096u;
			const auto& Prog = Prepared.GetProgram();
			for (const auto& Mod : Prog.PackageSourceModules)
			{
				Bytes += Mod.Source.size() * 2u;
			}
			std::size_t CallableCount = Prog.Functions.size();
			for (const auto& S : Prog.Structs)
			{
				CallableCount += S.Methods.size() + S.Constructors.size() + (S.Destructor ? 1u : 0u);
			}
			for (const auto& C : Prog.Classes)
			{
				CallableCount += C.Methods.size() + C.Constructors.size() + (C.Destructor ? 1u : 0u);
			}
			Bytes += CallableCount * 24576u;
			Bytes += Prepared.GetDeclarations().size() * 512u;
			if (Prog.SourceMetadata)
			{
				Bytes += Prog.SourceMetadata->Nodes.size() * 512u;
				for (const auto& Doc : Prog.SourceMetadata->Documents)
				{
					Bytes += Doc.Text.size();
				}
			}
			return Bytes;
		}

		struct FReuseSessionState
		{
			struct FCachedPrepared
			{
				std::string Key;
				std::shared_ptr<const FPreparedProgram> Prepared;
				std::vector<FScriptError> Diagnostics;
				FCompileInputSnapshot InputSnapshot;
				CompileInputs::FSessionInputProof SessionProof;
				std::size_t EstimatedBytes = 0;
			};

			explicit FReuseSessionState(const FCompileReuseSessionOptions& InOptions)
			    : SessionOptions(InOptions),
			      AnalysisSession(std::make_shared<FModuleAnalysisSession>(
			          FModuleAnalysisSessionOptions{
			              InOptions.MaxDeferredFragments,
			              InOptions.MaxDeferredFragmentBytes,
			              InOptions.MaxDeferredSingleEntryBytes,
			              InOptions.MaxGeneratedDeclarations,
			              InOptions.MaxGeneratedDeclarationBytes,
			              InOptions.MaxGeneratedDeclarationSingleEntryBytes})),
			      EmissionCache(std::make_shared<FCompileEmissionCache>(
			          InOptions.MaxEmissionEntries,
			          InOptions.MaxEmissionBytes,
			          InOptions.MaxEmissionSingleEntryBytes)),
			      MaxPreparedEntries(InOptions.MaxPreparedEntries ? InOptions.MaxPreparedEntries : 1),
			      MaxPreparedBytes(std::max<std::size_t>(4u * 1024u * 1024u,
			          (InOptions.MaxEmissionBytes ? InOptions.MaxEmissionBytes : (16u * 1024u * 1024u)) / 2u))
			{
			}

			void InsertPreparedLocked(
			    const std::string& CacheKey,
			    std::shared_ptr<const FCachedPrepared> CachedEntry,
			    FCompileReuseStatistics& CallStats)
			{
				const auto Existing = Index.find(CacheKey);
				if (Existing != Index.end())
				{
					const std::size_t OldBytes = (*Existing->second)->EstimatedBytes;
					TotalPreparedBytes = TotalPreparedBytes >= OldBytes ? (TotalPreparedBytes - OldBytes) : 0u;
					Lru.erase(Existing->second);
					Index.erase(Existing);
				}
				const std::size_t NewBytes = CachedEntry ? CachedEntry->EstimatedBytes : 0u;
				while (Lru.size() >= MaxPreparedEntries ||
				       (!Lru.empty() &&
				        (TotalPreparedBytes > MaxPreparedBytes || NewBytes > MaxPreparedBytes - TotalPreparedBytes)))
				{
					const std::size_t BackBytes = Lru.back()->EstimatedBytes;
					TotalPreparedBytes = TotalPreparedBytes >= BackBytes ? (TotalPreparedBytes - BackBytes) : 0u;
					Index.erase(Lru.back()->Key);
					Lru.pop_back();
					++CallStats.CacheEvictions;
				}
				TotalPreparedBytes += NewBytes;
				Lru.push_front(std::move(CachedEntry));
				Index.emplace(CacheKey, Lru.begin());
			}

			FCompileReuseSessionOptions SessionOptions;
			std::shared_ptr<FModuleAnalysisSession> AnalysisSession;
			std::shared_ptr<FCompileEmissionCache> EmissionCache;
			std::string LoadedDiskCacheDir;
			std::size_t MaxPreparedEntries = 32;
			std::size_t MaxPreparedBytes = 16u * 1024u * 1024u;
			std::size_t TotalPreparedBytes = 0;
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
		Impl->State.TotalPreparedBytes = 0;
		Impl->State.AnalysisSession = std::make_shared<FModuleAnalysisSession>(
		    FModuleAnalysisSessionOptions{
		        Impl->State.SessionOptions.MaxDeferredFragments,
		        Impl->State.SessionOptions.MaxDeferredFragmentBytes,
		        Impl->State.SessionOptions.MaxDeferredSingleEntryBytes,
		        Impl->State.SessionOptions.MaxGeneratedDeclarations,
		        Impl->State.SessionOptions.MaxGeneratedDeclarationBytes,
		        Impl->State.SessionOptions.MaxGeneratedDeclarationSingleEntryBytes});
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

		struct FWinningOverlay
		{
			std::string Key;
			std::string NormalizedPath;
			std::string Sha256;
			std::size_t Size = 0;
		};

		std::vector<FWinningOverlay> ResolveWinningOverlays(const std::vector<FSourceOverlay>& Overlays)
		{
			std::vector<FWinningOverlay> Result;
			std::unordered_map<std::string, std::size_t> IndexByKey;
			for (const FSourceOverlay& Overlay : Overlays)
			{
				std::string Normalized = PathUtil::Normalize(Overlay.Path);
				std::string Key = PathUtil::IdentityKey(Normalized);
				FWinningOverlay Entry{Key, std::move(Normalized), CompileInputs::InputDigest(Overlay.Source), Overlay.Source.size()};
				const auto Existing = IndexByKey.find(Key);
				if (Existing != IndexByKey.end())
				{
					Result[Existing->second] = std::move(Entry);
				}
				else
				{
					IndexByKey.emplace(Key, Result.size());
					Result.push_back(std::move(Entry));
				}
			}
			return Result;
		}

		void AppendFramed(std::string& Out, std::string_view Value)
		{
			Out += '|';
			Out += std::to_string(Value.size());
			Out += ':';
			Out.append(Value);
		}

		void AppendProcessingFingerprint(std::string& Key, const FCompileProcessingOptions& Processing)
		{
			AppendFramed(Key, Processing.Registry ? Processing.Registry->GetFingerprint() : std::string{});
			AppendFramed(Key, Processing.ImplementationFingerprint);
			AppendFramed(Key, Processing.bCacheable ? "1" : "0");
			AppendFramed(Key, std::to_string(static_cast<unsigned>(Processing.CommentRetention)));
			AppendFramed(Key, std::to_string(Processing.MaxOperations));
			AppendFramed(Key, std::to_string(Processing.MaxSourceBytes));
			AppendFramed(Key, std::to_string(Processing.MaxInputBytes));
			AppendFramed(Key, std::to_string(Processing.MaxEvents));
			AppendFramed(Key, std::to_string(Processing.MaxDependencies));
			AppendFramed(Key, std::to_string(Processing.WritableModules.size()));
			for (const auto& Mod : Processing.WritableModules)
			{
				AppendFramed(Key, PathUtil::Normalize(Mod));
			}
			AppendFramed(Key, std::to_string(Processing.AnnotationDefinitions.size()));
			for (const auto& Def : Processing.AnnotationDefinitions)
			{
				AppendFramed(Key, Def.Id);
				AppendFramed(Key, Def.ProviderId);
				AppendFramed(Key, Def.Name);
				AppendFramed(Key, std::to_string(Def.Targets));
				AppendFramed(Key, Def.CaseSensitive ? "1" : "0");
			}
		}

		std::string BuildPreparedCacheKey(
		    const std::string& BaseFingerprint,
		    const FProgram& Program,
		    const std::optional<std::string_view>& InMemorySource,
		    std::string_view EntryPath,
		    const std::vector<FWinningOverlay>& WinningOverlays,
		    const std::vector<std::string>& LoadedModulePaths,
		    const FCompileOptions& Options,
		    const FCompileProcessingOptions& EffectiveProcessing,
		    const FConstantEvaluationLimits& EffectiveLimits,
		    std::uint64_t ModuleResolutionFingerprint,
		    const std::optional<FCompileInputSnapshot>& Snapshot,
		    const std::optional<CompileInputs::FSessionInputProof>& SessionProof)
		{
			std::string Key;
			Key.reserve(BaseFingerprint.size() + 512);
			Key += "vs-prep-v2";
			AppendFramed(Key, VEROSCRIPT_CORE_IMPLEMENTATION_ID);
			AppendFramed(Key, BaseFingerprint);
			AppendFramed(Key, InMemorySource ? "mem" : "file");
			AppendFramed(Key, PathUtil::Normalize(std::string(EntryPath)));
			if (InMemorySource)
			{
				AppendFramed(Key, std::to_string(InMemorySource->size()));
				AppendFramed(Key, CompileInputs::InputDigest(*InMemorySource));
			}
			AppendFramed(Key, std::to_string(WinningOverlays.size()));
			for (const auto& Ov : WinningOverlays)
			{
				AppendFramed(Key, Ov.Key);
				AppendFramed(Key, Ov.NormalizedPath);
				AppendFramed(Key, std::to_string(Ov.Size));
				AppendFramed(Key, Ov.Sha256);
			}
			AppendFramed(Key, std::to_string(LoadedModulePaths.size()));
			for (const auto& ModPath : LoadedModulePaths)
			{
				AppendFramed(Key, ModPath);
			}
			AppendFramed(Key, std::to_string(Program.Imports.size()));
			for (const auto& Imp : Program.Imports)
			{
				AppendFramed(Key, Imp.ImporterModulePath);
				AppendFramed(Key, Imp.ResolvedPath);
				AppendFramed(Key, Imp.bReExport ? "1" : "0");
				AppendFramed(Key, Imp.bImplicit ? "1" : "0");
			}
			AppendFramed(Key, std::to_string(ModuleResolutionFingerprint));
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
			AppendFramed(Key, Options.ModuleEnvironment ? Options.ModuleEnvironment->GetCompileFingerprint() : std::string{});
			Key += "|proc";
			AppendProcessingFingerprint(Key, EffectiveProcessing);
			if (Program.ScriptCompileExtensionTask || !Options.ScriptCompileExtensions.Roots.empty())
			{
				Key += "|ext";
				const auto& Ext = Options.ScriptCompileExtensions;
				AppendFramed(Key, Ext.bAllowSourceImports ? "1" : "0");
				AppendFramed(Key, Ext.bBindingsDeterministic ? "1" : "0");
				AppendFramed(Key, Ext.BindingConfiguration);
				AppendFramed(Key, Ext.VmBackendPath);
				AppendFramed(Key, Ext.bDisableVmBackend ? "1" : "0");
				AppendFramed(Key, std::to_string(Ext.MaxInstructions));
				AppendFramed(Key, std::to_string(Ext.TimeoutMilliseconds));
				AppendFramed(Key, std::to_string(Ext.MaxRoots));
				AppendFramed(Key, std::to_string(Ext.MaxDependencyDepth));
				AppendFramed(Key, std::to_string(Ext.MaxRegistrations));
				AppendFramed(Key, std::to_string(Ext.MaxBridgeBytes));
				AppendFramed(Key, std::to_string(Ext.MaxBridgeValues));
				AppendFramed(Key, std::to_string(Ext.Roots.size()));
				for (const auto& Root : Ext.Roots)
				{
					AppendFramed(Key, Root.Path);
					AppendFramed(Key, Root.RegistrationEntry);
				}
				AppendFramed(Key, std::to_string(Ext.Configuration.size()));
				for (const auto& Entry : Ext.Configuration)
				{
					AppendFramed(Key, Entry.first);
					AppendFramed(Key, Entry.second);
				}
			}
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
			AppendFramed(Key, std::to_string(Options.Defines.size()));
			for (const auto V : Options.Defines)
			{
				AppendFramed(Key, V);
			}
			AppendFramed(Key, std::to_string(Options.PredefinedMacros.size()));
			for (const auto& M : Options.PredefinedMacros)
			{
				AppendFramed(Key, M.Name);
				AppendFramed(Key, M.Body);
				AppendFramed(Key, M.bVariadic ? "1" : "0");
				AppendFramed(Key, std::to_string(M.Parameters.size()));
				for (const auto& P : M.Parameters)
				{
					AppendFramed(Key, P);
				}
			}
			if (Snapshot)
			{
				AppendFramed(Key, std::to_string(Snapshot->Files.size()));
				for (const auto& File : Snapshot->Files)
				{
					AppendFramed(Key, File.PhysicalPath);
					AppendFramed(Key, std::to_string(File.Size));
					AppendFramed(Key, File.Sha256);
				}
				AppendFramed(Key, std::to_string(Snapshot->Resolutions.size()));
				for (const auto& Res : Snapshot->Resolutions)
				{
					AppendFramed(Key, Res.RequestedPath);
					AppendFramed(Key, Res.PhysicalPath);
				}
			}
			if (SessionProof)
			{
				AppendFramed(Key, std::to_string(SessionProof->Supplied.size()));
				for (const auto& Sup : SessionProof->Supplied)
				{
					AppendFramed(Key, Sup.LogicalPath);
					AppendFramed(Key, std::to_string(Sup.Size));
					AppendFramed(Key, Sup.Sha256);
				}
			}
			return Key;
		}

		bool VerifySessionSuppliedInputs(
		    const CompileInputs::FSessionInputProof& SessionProof,
		    const std::optional<std::string_view>& InMemorySource,
		    std::string_view EntryPath,
		    const std::vector<FWinningOverlay>& WinningOverlays)
		{
			if (SessionProof.Supplied.empty())
			{
				return true;
			}
			std::unordered_map<std::string, std::pair<std::string, std::uint64_t>> CurrentSupplied;
			for (const auto& Ov : WinningOverlays)
			{
				CurrentSupplied[Ov.Key] = {Ov.Sha256, Ov.Size};
			}
			if (InMemorySource)
			{
				const std::string NormEntry = PathUtil::Normalize(std::string(EntryPath));
				CurrentSupplied[PathUtil::IdentityKey(NormEntry)] = {
				    CompileInputs::InputDigest(*InMemorySource), InMemorySource->size()};
			}
			for (const auto& Entry : SessionProof.Supplied)
			{
				const auto Key = PathUtil::IdentityKey(Entry.LogicalPath);
				const auto Found = CurrentSupplied.find(Key);
				if (Found == CurrentSupplied.end() ||
				    Found->second.second != Entry.Size ||
				    Found->second.first != Entry.Sha256)
				{
					return false;
				}
			}
			return true;
		}

		FCompileResult CompileProgram(
		    std::unique_ptr<FProgram> Program,
		    const std::optional<std::string_view>& InMemorySource,
		    std::string_view EntryPath,
		    const FCompileOptions& Options,
		    const std::vector<FNativeFunction>* Natives,
		    const IHostBindingCatalog* Bindings, const FConstantEvaluationLimits& Limits,
		    const bool bInspect, const bool bEmitCoroutineBytecode,
		    std::uint64_t ModuleResolutionFingerprint,
		    const std::optional<FCompileInputSnapshot>& PreSnapshot,
		    const std::optional<CompileInputs::FSessionInputProof>& PreSessionProof,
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
			const auto& EffectiveProcessing = Program->ScriptCompileExtensionTask
			    ? Program->ScriptCompileExtensionTask->GetProcessingOptions()
			    : Options.CompileProcessing;
			const bool bHasVerifiableDependencyReader =
			    !Options.CompileProcessing.ReadDependency ||
			    (Options.ModuleEnvironment && Options.ModuleEnvironment->ProvidesDependencyReader(Options.CompileProcessing));
			const bool bExtensionTaskEligible =
			    !Program->ScriptCompileExtensionTask ||
			    (EffectiveProcessing.bCacheable && !EffectiveProcessing.ImplementationFingerprint.empty());
			if (ReuseImpl && PreSnapshot && PreSessionProof && PreSessionProof->bSessionComplete &&
			    !Program->bDeclarationsPrepared &&
			    bExtensionTaskEligible &&
			    !Options.AnnotationProcessing.Registry &&
			    !Options.CompileProcessing.PrepareSource &&
			    bHasVerifiableDependencyReader &&
			    !Options.AnnotationProcessing.ReadDependency &&
			    Options.CompileProcessing.InitialDependencies.empty() &&
			    Options.CompileProcessing.bCacheable &&
			    EffectiveProcessing.bCacheable &&
			    EffectiveLimits.MaxWork && EffectiveLimits.MaxCallDepth &&
			    EffectiveLimits.MaxExpressionDepth && EffectiveLimits.MaxMemoryBytes)
			{
				const auto WinningOverlays = ResolveWinningOverlays(Options.SourceOverlays);
				std::string InputFp;
				if (!VeroScriptProgramPreparation::TryGetCacheInputFingerprint(*Program, Options.AnnotationProcessing, InputFp, Natives, Bindings))
				{
					InputFp = "env-entry|" + Program->EntryModulePath + "|b:" +
					    (Bindings ? std::to_string(Bindings->GetRevision()) : "0") +
					    "|n:" + (Natives ? std::to_string(Natives->size()) : "0");
				}
				CacheKey = BuildPreparedCacheKey(InputFp, *Program, InMemorySource, EntryPath, WinningOverlays,
				    LoadedModulePaths, Options, EffectiveProcessing, EffectiveLimits, ModuleResolutionFingerprint,
				    PreSnapshot, PreSessionProof);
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
						    Candidate->SessionProof.HasSessionGenerationProof(Candidate->InputSnapshot) &&
						    CompileInputs::ArePhysicalInputsCurrent(Candidate->InputSnapshot) &&
						    VerifySessionSuppliedInputs(Candidate->SessionProof, InMemorySource, EntryPath, WinningOverlays);
						if (bCandidateValid)
						{
							if (Program->ScriptCompileExtensionTask)
							{
								bCandidateValid = Program->ScriptCompileExtensionTask->MatchesPreparedProgram(
								    *Candidate->Prepared, Bindings);
							}
							else
							{
								bCandidateValid = Candidate->Prepared->MatchesHost(Natives, Bindings) &&
								    Candidate->Prepared->MatchesProcessing(Options.CompileProcessing, Bindings) &&
								    Candidate->Prepared->MatchesDependencies(Options.CompileProcessing);
							}
						}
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
									const std::size_t EvictedBytes = (*It->second)->EstimatedBytes;
									ReuseImpl->TotalPreparedBytes = ReuseImpl->TotalPreparedBytes >= EvictedBytes
									    ? (ReuseImpl->TotalPreparedBytes - EvictedBytes)
									    : 0u;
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
					if (bAcceptedHit)
					{
						if (Program->ScriptCompileExtensionTask)
						{
							std::vector<FScriptError> CloseDiagnostics;
							const bool bClosed = Program->ScriptCompileExtensionTask->Close(CloseDiagnostics);
							Program->ScriptCompileExtensionTask.reset();
							if (!bClosed)
							{
								PrepDiagnostics.insert(PrepDiagnostics.end(), CloseDiagnostics.begin(), CloseDiagnostics.end());
								return Fail(std::move(PrepDiagnostics));
							}
							PrepDiagnostics.insert(PrepDiagnostics.end(), CloseDiagnostics.begin(), CloseDiagnostics.end());
						}
						if (ActiveTracking)
						{
							ActiveTracking->MergeSession(Candidate->InputSnapshot, Candidate->SessionProof);
						}
					}
				}

				// UP-05 (J17 / J18): On exact vs-prep-v2 miss, attempt shared body-only delta
				// against the most recent clean, cacheable prepared candidate for this entry.
				if (!Prepared)
				{
					std::shared_ptr<const FReuseSessionState::FCachedPrepared> DeltaBase;
					{
						std::lock_guard<std::mutex> Lock(ReuseImpl->Mutex);
						PrepareGeneration = ReuseImpl->Generation;
						for (const auto& Entry : ReuseImpl->Lru)
						{
							if (Entry && Entry->Prepared && Entry->Prepared->IsCacheable() &&
							    Entry->Diagnostics.empty() &&
							    Entry->Prepared->GetProgram().EntryModulePath == Program->EntryModulePath)
							{
								DeltaBase = Entry;
								break;
							}
						}
					}
					if (DeltaBase)
					{
						FBodyOnlyDeltaOptions DeltaOptions;
						DeltaOptions.Annotation = Options.AnnotationProcessing;
						DeltaOptions.Processing = Options.CompileProcessing;
						DeltaOptions.Natives = Natives;
						DeltaOptions.Bindings = Bindings;
						DeltaOptions.bAllowEquivalentHostRebind = true;
						DeltaOptions.bPreviousDiagnosticFree = DeltaBase->Diagnostics.empty();

						FBodyOnlyDeltaResult DeltaResult;
						{
							CompileInputs::FTrackingSuspendScope SuspendTracking;
							DeltaResult = VeroScriptProgramPreparation::TryPrepareBodyOnlyDelta(
							    *DeltaBase->Prepared, *Program, DeltaOptions);
						}
						if (DeltaResult.bApplied && DeltaResult.Preparation.Succeeded())
						{
							const bool bCancelled = ActiveAnalysisControl && ActiveAnalysisControl->ShouldCancel &&
							    ActiveAnalysisControl->ShouldCancel();
							if (bCancelled)
							{
								throw FAnalysisCancelled();
							}
							if (Program->ScriptCompileExtensionTask)
							{
								std::vector<FScriptError> CloseDiagnostics;
								const bool bClosed = Program->ScriptCompileExtensionTask->Close(CloseDiagnostics);
								Program->ScriptCompileExtensionTask.reset();
								if (!bClosed)
								{
									DeltaResult.Preparation.Diagnostics.insert(
									    DeltaResult.Preparation.Diagnostics.end(),
									    CloseDiagnostics.begin(), CloseDiagnostics.end());
									return Fail(std::move(DeltaResult.Preparation.Diagnostics));
								}
								DeltaResult.Preparation.Diagnostics.insert(
								    DeltaResult.Preparation.Diagnostics.end(),
								    CloseDiagnostics.begin(), CloseDiagnostics.end());
							}

							Prepared = std::move(DeltaResult.Preparation.Prepared);
							PrepDiagnostics = std::move(DeltaResult.Preparation.Diagnostics);
							++CallStats.PreparedPrograms;
							++CallStats.IncrementalPreparedHits;
							CallStats.IncrementalPreparedBodiesReplaced += DeltaResult.ReplacedBodies;
							if (DeltaResult.bHostRebound)
							{
								++CallStats.IncrementalPreparedHostRebinds;
							}

							// Update read sets: preserve new load digests/resolutions, merge still-valid
							// generation-phase dependency reads (and their purposes), drop stale old reads.
							if (ActiveTracking)
							{
								FCompileInputSnapshot FilteredPrevPhysical;
								FilteredPrevPhysical.bComplete = true;
								std::unordered_set<std::string> ValidDependencyKeys;
								for (const auto& Dep : Prepared->GetDependencies())
								{
									ValidDependencyKeys.insert(PathUtil::IdentityKey(Dep.Path));
								}
								std::unordered_set<std::string> CurrentLoadedKeys;
								for (const auto& Loaded : LoadedModulePaths)
								{
									CurrentLoadedKeys.insert(PathUtil::IdentityKey(Loaded));
								}
								const auto CurrentView = ActiveTracking->SnapshotView(true, ModuleResolutionFingerprint, false);
								std::unordered_map<std::string, std::string> CurrentFileDigests;
								for (const auto& F : CurrentView.Files)
								{
									CurrentFileDigests.emplace(PathUtil::IdentityKey(F.PhysicalPath), F.Sha256);
								}
								for (const auto& OldFile : DeltaBase->InputSnapshot.Files)
								{
									const std::string OldKey = PathUtil::IdentityKey(OldFile.PhysicalPath);
									const auto CurIt = CurrentFileDigests.find(OldKey);
									if (CurIt != CurrentFileDigests.end())
									{
										// Same file already read in current load: keep new digest, merge purposes only if unchanged.
										if (CurIt->second == OldFile.Sha256)
										{
											FilteredPrevPhysical.Files.push_back(OldFile);
										}
									}
									else if (ValidDependencyKeys.count(OldKey) || CurrentLoadedKeys.count(OldKey))
									{
										// Still-valid generation-phase dependency read.
										FilteredPrevPhysical.Files.push_back(OldFile);
									}
								}
								if (!FilteredPrevPhysical.Files.empty())
								{
									ActiveTracking->Merge(FilteredPrevPhysical);
								}

								auto FullSnapshot = ActiveTracking->SnapshotView(true, ModuleResolutionFingerprint, true);
								auto FullSessionProof = ActiveTracking->SessionProofView(true, ModuleResolutionFingerprint, true);
								if (Prepared && Prepared->IsCacheable() && FullSessionProof.HasSessionGenerationProof(FullSnapshot))
								{
									const std::size_t EstBytes = EstimatePreparedMemoryBytes(*Prepared);
									auto CachedEntry = std::make_shared<FReuseSessionState::FCachedPrepared>(
									    FReuseSessionState::FCachedPrepared{
									        CacheKey, Prepared, PrepDiagnostics, std::move(FullSnapshot), std::move(FullSessionProof), EstBytes});
									std::lock_guard<std::mutex> Lock(ReuseImpl->Mutex);
									if (ReuseImpl->Generation == PrepareGeneration)
									{
										ReuseImpl->InsertPreparedLocked(CacheKey, std::move(CachedEntry), CallStats);
									}
								}
							}
						}
						else
						{
							++CallStats.IncrementalPreparedFallbacks;
							CallStats.LastIncrementalPreparedRejectReason = DeltaResult.RejectReason;
						}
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
					auto FullSessionProof = ActiveTracking->SessionProofView(true, ModuleResolutionFingerprint, true);
					if (FullSessionProof.HasSessionGenerationProof(FullSnapshot))
					{
						const std::size_t EstBytes = EstimatePreparedMemoryBytes(*Prepared);
						auto CachedEntry = std::make_shared<FReuseSessionState::FCachedPrepared>(
						    FReuseSessionState::FCachedPrepared{
						        CacheKey, Prepared, PrepDiagnostics, std::move(FullSnapshot), std::move(FullSessionProof), EstBytes});
						std::lock_guard<std::mutex> Lock(ReuseImpl->Mutex);
						if (ReuseImpl->Generation == PrepareGeneration)
						{
							ReuseImpl->InsertPreparedLocked(CacheKey, std::move(CachedEntry), CallStats);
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
			const bool bEnableSharedPureInstances = !ReuseImpl || ReuseImpl->SessionOptions.bEnableSharedPureInstancePrototype;
			if (ActiveEmissionCache)
			{
				EmissionScope.emplace(ActiveEmissionCache, bRecordIdentities, bEnableSharedPureInstances);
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
				CallStats.CaptureRejectGenericInstantiation += EmissionScope->Stats.CaptureRejectGenericInstantiation;
				CallStats.CaptureRejectImplicitSpecialMember += EmissionScope->Stats.CaptureRejectImplicitSpecialMember;
				CallStats.CaptureRejectGenericStaticField += EmissionScope->Stats.CaptureRejectGenericStaticField;
				CallStats.CaptureRejectClosure += EmissionScope->Stats.CaptureRejectClosure;
				CallStats.CaptureRejectUnclassified += EmissionScope->Stats.CaptureRejectUnclassified;
				CallStats.CaptureRejectUniqueItems += EmissionScope->CaptureRejectionSummaries.size();
				CallStats.CaptureRejectReclaimableBytes += EmissionScope->Stats.CaptureRejectReclaimableBytes;
				CallStats.CaptureRejectReclaimableDurationUs += EmissionScope->Stats.CaptureRejectReclaimableDurationUs;
				CallStats.CapturedSharedPureInstances += EmissionScope->Stats.CapturedSharedPureInstances;
				CallStats.ReusedSharedPureInstances += EmissionScope->Stats.ReusedSharedPureInstances;
				CallStats.MaterializedSharedPureInstances += EmissionScope->Stats.MaterializedSharedPureInstances;
				CallStats.SharedPureInstanceRejectCycle += EmissionScope->Stats.SharedPureInstanceRejectCycle;
				CallStats.SharedPureInstanceRejectImpure += EmissionScope->Stats.SharedPureInstanceRejectImpure;
				CallStats.SharedPureInstanceRollbacks += EmissionScope->Stats.SharedPureInstanceRollbacks;
				if (ReuseImpl && bRecordIdentities)
				{
					std::lock_guard<std::mutex> Lock(ReuseImpl->Mutex);
					ReuseImpl->LastReusedFunctionNames = std::move(EmissionScope->ReusedFunctionNames);
					ReuseImpl->LastEmittedFunctionNames = std::move(EmissionScope->EmittedFunctionNames);
				}
				const bool bCancelled = ActiveAnalysisControl && ActiveAnalysisControl->ShouldCancel && ActiveAnalysisControl->ShouldCancel();
				if (Success && !Compiler.HasError() && !bCancelled &&
				    (!EmissionScope->PendingRecords.empty() || !EmissionScope->PendingSharedPureNodes.empty()))
				{
					std::vector<std::shared_ptr<const FRelocatableFunctionRecord>> PendingForDisk;
					if (bDiskCacheEligible && Compiler.GetDiagnostics().empty() && PrepDiagnostics.empty())
					{
						PendingForDisk.reserve(EmissionScope->PendingRecords.size());
						for (const auto& Rec : EmissionScope->PendingRecords)
						{
							// REPLAY-01: unapproved memory-only shared pure instance records must NEVER enter VSIC v3.
							if (Rec && !Rec->bUsesMemoryOnlySharedInstances)
							{
								PendingForDisk.push_back(Rec);
							}
						}
					}
					FEmissionCommitStats CommitStats;
					if (ReuseImpl)
					{
						std::lock_guard<std::mutex> Lock(ReuseImpl->Mutex);
						if (ReuseImpl->Generation == EmitGeneration && ReuseImpl->EmissionCache)
						{
							ReuseImpl->EmissionCache->CommitSharedPureInstances(
							    std::move(EmissionScope->PendingSharedPureNodes),
							    EmissionScope->PendingRecords);
							CommitStats = ReuseImpl->EmissionCache->CommitBatch(std::move(EmissionScope->PendingRecords));
						}
					}
					else if (ActiveEmissionCache)
					{
						ActiveEmissionCache->CommitSharedPureInstances(
						    std::move(EmissionScope->PendingSharedPureNodes),
						    EmissionScope->PendingRecords);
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
				if (Inputs == &Tracking && Options.CompileProcessing.PrepareSource)
				{
					Inputs->Incomplete("external source preparation callback");
				}
				if (Inputs == &Tracking &&
				    (Options.AnnotationProcessing.ReadDependency ||
				        (Options.CompileProcessing.ReadDependency &&
				            !(Options.ModuleEnvironment && Options.ModuleEnvironment->ProvidesDependencyReader(Options.CompileProcessing)))))
				{
					Inputs->Incomplete("external compile dependency reader");
				}
				if (Inputs == &Tracking && !Options.CompileProcessing.InitialDependencies.empty())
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
			std::optional<CompileInputs::FSessionInputProof> PreSessionProof;
			if (Inputs == &Tracking)
			{
				PreSnapshot = Tracking.SnapshotView(true, Loader.GetModuleResolutionFingerprint(), false);
				PreSessionProof = Tracking.SessionProofView(true, Loader.GetModuleResolutionFingerprint(), false);
			}
			auto Result = CompileProgram(std::move(Program), Source, Path, Options, ResolveNatives(Options),
			    Options.Bindings, Options.ConstantEvaluationLimits, bInspect, Options.bEmitCoroutineBytecode,
			    Loader.GetModuleResolutionFingerprint(), PreSnapshot, PreSessionProof,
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
				CallStats.ParsedGeneratedDeclarations += DefStats.ParsedGeneratedDeclarations;
				CallStats.ReusedGeneratedDeclarations += DefStats.ReusedGeneratedDeclarations;
				CallStats.GeneratedDeclCacheProofFailed += DefStats.GeneratedDeclCacheProofFailed;
				CallStats.GeneratedDeclCacheEvictions += DefStats.GeneratedDeclCacheEvictions;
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
				ReuseImpl->Stats.CaptureRejectGenericInstantiation += CallStats.CaptureRejectGenericInstantiation;
				ReuseImpl->Stats.CaptureRejectImplicitSpecialMember += CallStats.CaptureRejectImplicitSpecialMember;
				ReuseImpl->Stats.CaptureRejectGenericStaticField += CallStats.CaptureRejectGenericStaticField;
				ReuseImpl->Stats.CaptureRejectClosure += CallStats.CaptureRejectClosure;
				ReuseImpl->Stats.CaptureRejectUnclassified += CallStats.CaptureRejectUnclassified;
				ReuseImpl->Stats.CaptureRejectUniqueItems += CallStats.CaptureRejectUniqueItems;
				ReuseImpl->Stats.CaptureRejectReclaimableBytes += CallStats.CaptureRejectReclaimableBytes;
				ReuseImpl->Stats.CaptureRejectReclaimableDurationUs += CallStats.CaptureRejectReclaimableDurationUs;
				ReuseImpl->Stats.CapturedSharedPureInstances += CallStats.CapturedSharedPureInstances;
				ReuseImpl->Stats.ReusedSharedPureInstances += CallStats.ReusedSharedPureInstances;
				ReuseImpl->Stats.MaterializedSharedPureInstances += CallStats.MaterializedSharedPureInstances;
				ReuseImpl->Stats.SharedPureInstanceRejectCycle += CallStats.SharedPureInstanceRejectCycle;
				ReuseImpl->Stats.SharedPureInstanceRejectImpure += CallStats.SharedPureInstanceRejectImpure;
				ReuseImpl->Stats.SharedPureInstanceRollbacks += CallStats.SharedPureInstanceRollbacks;
				ReuseImpl->Stats.ParsedGeneratedDeclarations += CallStats.ParsedGeneratedDeclarations;
				ReuseImpl->Stats.ReusedGeneratedDeclarations += CallStats.ReusedGeneratedDeclarations;
				ReuseImpl->Stats.GeneratedDeclCacheProofFailed += CallStats.GeneratedDeclCacheProofFailed;
				ReuseImpl->Stats.GeneratedDeclCacheEvictions += CallStats.GeneratedDeclCacheEvictions;
				ReuseImpl->Stats.IncrementalPreparedHits += CallStats.IncrementalPreparedHits;
				ReuseImpl->Stats.IncrementalPreparedFallbacks += CallStats.IncrementalPreparedFallbacks;
				ReuseImpl->Stats.IncrementalPreparedHostRebinds += CallStats.IncrementalPreparedHostRebinds;
				ReuseImpl->Stats.IncrementalPreparedBodiesReplaced += CallStats.IncrementalPreparedBodiesReplaced;
				if (CallStats.LastIncrementalPreparedRejectReason != EBodyDeltaRejectReason::None)
				{
					ReuseImpl->Stats.LastIncrementalPreparedRejectReason = CallStats.LastIncrementalPreparedRejectReason;
				}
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
