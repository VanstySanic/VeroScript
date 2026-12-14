// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "BuildInternal.h"
#include "VeroScriptExecutable.h"
#include "VeroScriptHostBindingCatalog.h"
#include "VeroScriptJitBuild.h"
#include "VeroScriptVersion.h"
#include "VeroScriptPath.h"
#include <algorithm>
#include <atomic>
#include <functional>

namespace VeroScript::Build
{
	using namespace Detail;
	namespace
	{
		J Merge(J Base, const J& Override)
		{
			for (auto I = Override.begin(); I != Override.end(); ++I)
			{
				if (I.value().is_object() && Base.contains(I.key()) && Base.at(I.key()).is_object())
				{
					Base[I.key()] = Merge(Base[I.key()], I.value());
				}
				else
				{
					Base[I.key()] = I.value();
				}
			}
			return Base;
		}
		void CheckReferences(const J& V, const std::map<std::string, std::map<std::string, FArtifact>>& Outputs)
		{
			for (const auto& Input : ArtifactReferences(V))
			{
				const auto T = Input.at("target").get<std::string>(), O = Input.at("output").get<std::string>();
				if (!Outputs.count(T) || !Outputs.at(T).count(O))
				{
					Fail("artifact-reference", "unknown target or named artifact", T + ":" + O);
				}
				if (Input.contains("path") && Outputs.at(T).at(O).Type != "directory")
				{
					Fail("artifact-member", "only directory outputs can have a member path", T + ":" + O);
				}
			}
		}
		void Type(const J& V, const std::set<std::string>& Kinds,
		    const std::map<std::string, std::map<std::string, FArtifact>>& Outputs)
		{
			if (!V.is_object()) return;
			const auto& A = Outputs.at(V.at("target")).at(V.at("output"));
			if (!Kinds.count(A.Kind) && !(V.contains("path") && Kinds.count("source") && A.Kind == "source-tree"))
			{
				Fail("artifact-kind", "artifact kind is invalid at this input", A.Target + ":" + A.Output);
			}
		}
		void ExistingInput(const J& Input, FBuildPlan::FImpl& P, bool DirectoryCopy)
		{
			if (!Input.is_string()) return;
			const auto Path = Absolute(Input.get<std::string>(), PathUtil::FromUtf8(P.Request.ProjectRoot));
			if (DirectoryCopy && (Under(PathUtil::FromUtf8(P.OutputRoot), Path) || Under(PathUtil::FromUtf8(P.Request.ProjectRoot) / ".veroscript/build", Path)))
			{
				Fail("recursive-input", "directory copy input contains the output or build cache", NativePathText(Path));
			}
			Snapshot(Path, P.Inputs, P.Request.Limits);
		}

		bool IsScanLeaf(const std::string& Value)
		{
			return !Value.empty() && Value != "." && Value != ".." &&
			    Value.find_first_of("/\\*?") == std::string::npos &&
			    std::none_of(Value.begin(), Value.end(), [](unsigned char C)
			    {
				    return C < 32 || C == 127;
			    });
		}

		std::set<std::string> ScanExclusions(const FBuildRequest& Request)
		{
			std::set<std::string> Excluded{".git", ".veroscript"};
			for (const auto& Value : Request.SourceScanExcludedDirectories)
			{
				if (!IsScanLeaf(Value))
				{
					Fail("source-scan-directory", "scan exclusions must be literal directory leaf names", Value);
				}
				#if defined(_WIN32)
				std::string Reason;
				if (!Application::ValidateContentPath(Value, Reason))
				{
					Fail("source-scan-directory", Reason, Value);
				}
				#endif
				Excluded.insert(PathUtil::LexicalIdentityKey(Value));
			}
			return Excluded;
		}

		std::set<std::string> ScanExtensions(const FBuildRequest& Request)
		{
			std::set<std::string> Extensions{".vs", ".vslib"};
			for (auto Value : Request.AdditionalSourceExtensions)
			{
				if (!Value.empty() && Value.front() == '.')
				{
					Value.erase(0, 1);
				}
				if (!IsScanLeaf(Value) || Value.find('.') != std::string::npos || Value.back() == ' ')
				{
					Fail("source-scan-extension", "expected a single source extension, with an optional leading dot", Value);
				}
				#if defined(_WIN32)
				std::string Reason;
				if (!Application::ValidateContentPath("file." + Value, Reason))
				{
					Fail("source-scan-extension", Reason, Value);
				}
				#endif
				Extensions.insert(PathUtil::LexicalIdentityKey("." + Value));
			}
			return Extensions;
		}

		constexpr int BuildCacheRevision = 7;

		std::atomic<std::uint64_t> GVerifyCalls{0};
		std::atomic<std::uint64_t> GVerifyCurrentHits{0};
		std::atomic<std::uint64_t> GVerifyStaleHits{0};
		std::atomic<std::uint64_t> GVerifyReplanFallbacks{0};
		std::atomic<std::uint64_t> GFullPlanCalls{0};

		void AppendTagged(std::string& Out, std::string_view Value)
		{
			Out += std::to_string(Value.size());
			Out.push_back(':');
			Out.append(Value.data(), Value.size());
			Out.push_back(';');
		}

		template<typename T>
		void AppendNumber(std::string& Out, T Value)
		{
			AppendTagged(Out, std::to_string(static_cast<std::uint64_t>(Value)));
		}

		void AppendNativeTableLive(const std::vector<FNativeFunction>& Natives, std::string& Out)
		{
			AppendNumber(Out, Natives.size());
			for (const auto& Native : Natives)
			{
				AppendTagged(Out, Native.Name);
				AppendNumber(Out, reinterpret_cast<std::uintptr_t>(Native.Callback));
				AppendNumber(Out, reinterpret_cast<std::uintptr_t>(Native.UserData));
				AppendNumber(Out, reinterpret_cast<std::uintptr_t>(Native.CallbackOwner.get()));
				AppendNumber(Out, Native.ReturnType);
				AppendNumber(Out, Native.ParamTypes.size());
				for (const auto ParamType : Native.ParamTypes)
				{
					AppendNumber(Out, ParamType);
				}
				AppendNumber(Out, Native.ParamFlags.size());
				for (const auto Flag : Native.ParamFlags)
				{
					AppendNumber(Out, Flag);
				}
			}
		}

		void AppendCatalogLive(const IHostBindingCatalog* Catalog, std::string& Out,
		    std::string* OutCatalogSha256 = nullptr)
		{
			if (!Catalog)
			{
				if (OutCatalogSha256) OutCatalogSha256->clear();
				AppendTagged(Out, "null");
				return;
			}
			AppendTagged(Out, "catalog");
			AppendNumber(Out, reinterpret_cast<std::uintptr_t>(Catalog));
			AppendNumber(Out, Catalog->GetRevision());
			AppendNumber(Out, Catalog->IsRuntimeSnapshot() ? 1u : 0u);
			std::string CatalogSha256;
			if (!ComputeBindingCatalogSha256(*Catalog, CatalogSha256))
			{
				Fail("binding-catalog", "cannot fingerprint the build binding catalog");
			}
			AppendTagged(Out, CatalogSha256);
			if (OutCatalogSha256)
			{
				*OutCatalogSha256 = std::move(CatalogSha256);
			}
			AppendNativeTableLive(Catalog->GetNativeFunctions(), Out);
			const auto& Types = Catalog->GetTypes();
			AppendNumber(Out, Types.size());
			for (const auto& Type : Types)
			{
				AppendTagged(Out, Type.Name);
				AppendNumber(Out, reinterpret_cast<std::uintptr_t>(Type.ModuleOwner.get()));
				AppendNumber(Out, reinterpret_cast<std::uintptr_t>(Type.ProviderIdentity.get()));
				AppendNumber(Out, reinterpret_cast<std::uintptr_t>(Type.CloneCallback));
				AppendNumber(Out, reinterpret_cast<std::uintptr_t>(Type.CloneUserData));
				AppendNumber(Out, reinterpret_cast<std::uintptr_t>(Type.EqualsCallback));
				AppendNumber(Out, reinterpret_cast<std::uintptr_t>(Type.EqualsUserData));
				AppendNumber(Out, reinterpret_cast<std::uintptr_t>(Type.HashCallback));
				AppendNumber(Out, reinterpret_cast<std::uintptr_t>(Type.HashUserData));
				AppendNumber(Out, reinterpret_cast<std::uintptr_t>(Type.SubclassFactory));
				AppendNumber(Out, reinterpret_cast<std::uintptr_t>(Type.SubclassFactoryUserData));
				AppendNumber(Out, Type.Members.size());
				for (const auto& Member : Type.Members)
				{
					AppendTagged(Out, Member.Name);
					AppendNumber(Out, Member.Kind);
					AppendNumber(Out, reinterpret_cast<std::uintptr_t>(Member.Callback));
					AppendNumber(Out, reinterpret_cast<std::uintptr_t>(Member.UserData));
					AppendNumber(Out, reinterpret_cast<std::uintptr_t>(Member.CallbackOwner.get()));
				}
			}
			const auto& Templates = Catalog->GetGenericTypeTemplates();
			AppendNumber(Out, Templates.size());
			for (const auto& Template : Templates)
			{
				AppendTagged(Out, Template.Name);
				AppendNumber(Out, reinterpret_cast<std::uintptr_t>(Template.ModuleOwner.get()));
				AppendNumber(Out, reinterpret_cast<std::uintptr_t>(Template.ProviderIdentity.get()));
				AppendNumber(Out, reinterpret_cast<std::uintptr_t>(Template.Instantiate));
				AppendNumber(Out, reinterpret_cast<std::uintptr_t>(Template.UserData));
			}
		}

		std::set<std::string> ScanSearchRoots(
		    const std::vector<fs::path>& SearchRoots,
		    const std::string& ProjectRoot,
		    const fs::path& Output,
		    const std::set<std::string>& ExcludedDirectories,
		    const std::set<std::string>& SourceExtensions,
		    const std::function<void()>& CheckCancelled)
		{
			std::set<std::string> ScannedFiles;
			std::set<std::string> ScannedDirectories;
			const auto SkipDirectory = [&](const fs::path& Path)
			{
				return ExcludedDirectories.count(PathUtil::LexicalIdentityKey(NativePathText(Path.filename()))) ||
				    Under(Path, Output) || !ScannedDirectories.insert(PhysicalIdentity(Path)).second;
			};
			for (const auto& SearchRoot : SearchRoots)
			{
				if (CheckCancelled)
				{
					CheckCancelled();
				}
				Physical(SearchRoot);
				if (PathUtil::Equal(NativePathText(SearchRoot), ProjectRoot))
				{
					if (!ScannedDirectories.insert(PhysicalIdentity(SearchRoot)).second)
					{
						continue;
					}
				}
				else if (SkipDirectory(SearchRoot))
				{
					continue;
				}
				for (auto I = fs::recursive_directory_iterator(TreePath(SearchRoot)); I != fs::recursive_directory_iterator(); ++I)
				{
					if (CheckCancelled)
					{
						CheckCancelled();
					}
					const auto& Path = I->path();
					if (I->is_symlink() || (I->is_directory() && SkipDirectory(Path)))
					{
						I.disable_recursion_pending();
					}
					else if (I->is_regular_file() && SourceExtensions.count(PathUtil::LexicalIdentityKey(NativePathText(Path.extension()))))
					{
						#if defined(_WIN32)
						// Keep the same input spelling as explicitly resolved paths.
						const auto Input = PathUtil::FromUtf8(PathUtil::ToUtf8(Path));
						#else
						const auto& Input = Path;
						#endif
						ScannedFiles.insert(NativePathText(Input));
					}
				}
			}
			return ScannedFiles;
		}

		J MakeCommonBuildKeyFields(int CacheRevision, const FBuildRequest& Request, const FBuildPlan::FImpl& P,
		    const FServices& Services, const J& HostCompile)
		{
			return J{
			    {"cacheRevision", CacheRevision},
			    {"profile", Request.Profile},
			    {"platform", P.Platform},
			    {"packageWriter", {bool(Services.WriteModulePackage), Services.bModulePackageWriterDeterministic}},
			    {"environment", Services.Identity},
			    {"core", VEROSCRIPT_CORE_IMPLEMENTATION_ID},
			    {"compilePaths", {P.ImportPaths, P.StdlibPaths, P.Defines, P.ImplicitImports}},
			    {"moduleEnvironment", Services.Compile.ModuleEnvironment ? Services.Compile.ModuleEnvironment->GetCompileFingerprint() : ""},
			    {"circular", Services.Compile.bAllowCircularImports},
			    {"projectAccess", Services.Compile.bAllowProjectWideAccess},
			    {"hostCompile", HostCompile},
			};
		}
	}
	namespace Detail
	{
		struct FPlanAccess
		{
			static const FBuildPlan::FImpl& Impl(const FBuildPlan& Plan) noexcept
			{
				return *Plan.Impl;
			}
		};

		bool operator==(const FNormalizedPlanInputs& Left, const FNormalizedPlanInputs& Right) noexcept
		{
			return Left.ProjectRoot == Right.ProjectRoot &&
			    Left.BuildFile == Right.BuildFile &&
			    Left.ExplicitOutputDirectory == Right.ExplicitOutputDirectory &&
			    Left.bExplicitOutputDirectory == Right.bExplicitOutputDirectory &&
			    Left.Profile == Right.Profile &&
			    Left.RequestedTargets == Right.RequestedTargets &&
			    Left.bExplicitTargets == Right.bExplicitTargets &&
			    Left.ExcludedDirectories == Right.ExcludedDirectories &&
			    Left.SourceExtensions == Right.SourceExtensions &&
			    Left.LimitsDigest == Right.LimitsDigest &&
			    Left.ServicesDigest == Right.ServicesDigest &&
			    Left.LiveBindingProof == Right.LiveBindingProof;
		}

		bool operator!=(const FNormalizedPlanInputs& Left, const FNormalizedPlanInputs& Right) noexcept
		{
			return !(Left == Right);
		}

		std::string ComputeLiveHostBindingProofImpl(const FServices& Services,
		    std::string* OutCompileBindingsCatalogSha256 = nullptr)
		{
			std::string Buffer;
			Buffer.reserve(256);
			AppendTagged(Buffer, "live-host-binding-proof-v1");
			AppendCatalogLive(Services.Compile.Bindings, Buffer, OutCompileBindingsCatalogSha256);
			AppendNumber(Buffer, reinterpret_cast<std::uintptr_t>(Services.Compile.Natives));
			if (Services.Compile.Natives)
			{
				AppendNativeTableLive(*Services.Compile.Natives, Buffer);
			}
			if (Services.Compile.ModuleEnvironment)
			{
				AppendTagged(Buffer, Services.Compile.ModuleEnvironment->GetCompileFingerprint());
				AppendCatalogLive(Services.Compile.ModuleEnvironment->GetDescription().Bindings.get(), Buffer);
			}
			else
			{
				AppendTagged(Buffer, "no-compile-env");
			}
			if (Services.Application.Environment)
			{
				AppendTagged(Buffer, Services.Application.Environment->GetExecutionFingerprint());
				AppendCatalogLive(Services.Application.Environment->GetDescription().Bindings.get(), Buffer);
			}
			else
			{
				AppendTagged(Buffer, "no-app-env");
			}
			return Application::ContentSha256(Buffer);
		}

		std::string ComputeLiveHostBindingProof(const FServices& Services)
		{
			return ComputeLiveHostBindingProofImpl(Services);
		}

		FNormalizedPlanInputs CollectNormalizedPlanInputs(const FBuildRequest& Request, const FServices& Services)
		{
			FNormalizedPlanInputs Out;
			const auto Root = PathUtil::FromUtf8(Request.ProjectRoot);
			Out.ProjectRoot = NativePathText(Root.lexically_normal());
			Out.bExplicitBuildFile = !Request.BuildFile.empty();
			const auto ConfigPath = Request.BuildFile.empty() ? Root / "veroscript-build.json" : PathUtil::FromUtf8(Request.BuildFile);
			Out.BuildFile = NativePathText(ConfigPath.lexically_normal());
			Out.bExplicitOutputDirectory = !Request.OutputDirectory.empty();
			if (Out.bExplicitOutputDirectory)
			{
				Out.ExplicitOutputDirectory = NativePathText(PathUtil::FromUtf8(Request.OutputDirectory).lexically_normal());
			}
			Out.Profile = Request.Profile;
			Out.bExplicitTargets = !Request.Targets.empty();
			Out.RequestedTargets = Request.Targets;
			std::sort(Out.RequestedTargets.begin(), Out.RequestedTargets.end());
			Out.ExcludedDirectories = ScanExclusions(Request);
			Out.SourceExtensions = ScanExtensions(Request);

			const auto& L = Request.Limits;
			const auto& CL = L.Content;
			J LimitsPayload = {
			    {"maxTargets", L.MaxTargets},
			    {"maxDepth", L.MaxDepth},
			    {"timeoutMs", L.TimeoutMilliseconds},
			    {"stepTimeoutMs", L.StepTimeoutMilliseconds},
			    {"scriptInstructions", L.ScriptInstructions},
			    {"maxLogBytes", L.MaxLogBytes},
			    {"maxArchiveBytes", CL.MaxArchiveBytes},
			    {"maxFileBytes", CL.MaxFileBytes},
			    {"maxExpandedBytes", CL.MaxExpandedBytes},
			    {"maxMetadataBytes", CL.MaxMetadataBytes},
			    {"maxFiles", CL.MaxFiles},
			    {"maxJsonDepth", CL.MaxJsonDepth},
			    {"maxExpansionRatio", CL.MaxExpansionRatio},
			};
			Out.LimitsDigest = Application::ContentSha256(LimitsPayload.dump());

			const auto& Compiler = Services.Compile;
			const auto& Constants = Compiler.ConstantEvaluationLimits;
			const auto& Processing = Compiler.CompileProcessing;
			const auto& Annotation = Compiler.AnnotationProcessing;

			J Imports = J::array(), Stdlibs = J::array(), Defines = J::array(), Implicits = J::array();
			for (const auto& V : Compiler.ImportPaths) Imports.push_back(std::string(V));
			for (const auto& V : Compiler.StdlibSearchPaths) Stdlibs.push_back(std::string(V));
			for (const auto& V : Compiler.Defines) Defines.push_back(std::string(V));
			for (const auto& V : Compiler.ImplicitImportPaths) Implicits.push_back(std::string(V));

			J Macros = J::array();
			for (const auto& M : Compiler.PredefinedMacros)
			{
				Macros.push_back({M.Name, M.Parameters, M.Body, M.bVariadic, M.SourceName});
			}
			J Overlays = J::array();
			for (const auto& O : Compiler.SourceOverlays)
			{
				Overlays.push_back({O.Path, Application::ContentSha256(O.Source)});
			}
			J Annotations = J::array();
			if (Annotation.Registry)
			{
				for (const auto& D : Annotation.Registry->GetProcessors())
				{
					Annotations.push_back({D.Name, D.ProcessorId, D.Version, D.ConfigurationKey, D.Order, D.Targets, D.Operations, D.Cacheable});
				}
			}
			J ScriptRoots = J::array();
			for (const auto& R : Compiler.ScriptCompileExtensions.Roots)
			{
				ScriptRoots.push_back({R.Path, R.RegistrationEntry});
			}
			J InitialDeps = J::array();
			for (const auto& Dep : Processing.InitialDependencies)
			{
				InitialDeps.push_back({Dep.Path, Dep.bExists, Application::ContentSha256(Dep.Content)});
			}
			J AnnotationDefs = J::array();
			for (const auto& Def : Processing.AnnotationDefinitions)
			{
				AnnotationDefs.push_back({Def.Name, Def.Targets, Def.CaseSensitive});
			}
			J Providers = J::array();
			for (const auto& Entry : Services.Providers)
			{
				if (Entry.second)
				{
					Providers.push_back({Entry.first, true, Entry.second->GetIdentity(), Entry.second->GetVersion(), Entry.second->IsDeterministic()});
				}
				else
				{
					Providers.push_back({Entry.first, false, "", "", false});
				}
			}
			J AppCaps = J::array();
			for (const auto& Cap : Services.Application.Capabilities)
			{
				AppCaps.push_back(Cap);
			}
			J ServicesPayload = {
			    {"identity", Services.Identity},
			    {"hostPlatformJson", Services.HostPlatformJson},
			    {"launcherTemplate", Services.LauncherTemplate},
			    {"launcherTemplates", Services.LauncherTemplates},
			    {"allowProcess", Services.AllowProcess},
			    {"allowScript", Services.AllowScript},
			    {"packageWriter", {bool(Services.WriteModulePackage), Services.bModulePackageWriterDeterministic}},
			    {"callbacks", {bool(Services.Pack), bool(Services.Deploy), bool(Services.LeaseDeployment), bool(Services.ValidateLockedDependencies)}},
			    {"protection", Services.Protection ? Services.Protection->GetIdentity() : ""},
			    {"application", {
			        {"protection", Services.Application.Protection ? Services.Application.Protection->GetIdentity() : ""},
			        {"environment", Services.Application.Environment ? Services.Application.Environment->GetExecutionFingerprint() : ""},
			        {"cacheRoot", Services.Application.CacheRoot},
			        {"dataRoot", Services.Application.DataRoot},
			        {"stdlibPaths", Services.Application.StandardLibraryPaths},
			        {"analysisOnly", Services.Application.AnalysisOnly},
			        {"capabilities", AppCaps},
			        {"hooks", {bool(Services.Application.ValidateTarget), bool(Services.Application.ValidateRequirements),
			            bool(Services.Application.LoadEnvironment), bool(Services.Application.LoadExternalEnvironment),
			            bool(Services.Application.PreparePackage)}}}},
			    {"providers", Providers},
			    {"compile", {
			        {"imports", Imports},
			        {"stdlibs", Stdlibs},
			        {"defines", Defines},
			        {"implicits", Implicits},
			        {"macros", Macros},
			        {"overlays", Overlays},
			        {"circular", Compiler.bAllowCircularImports},
			        {"projectAccess", Compiler.bAllowProjectWideAccess},
			        {"modes", {Compiler.bUseEnvironmentImplicitImports, Compiler.bEmitCoroutineBytecode, Compiler.bBuildPreprocessLineMaps}},
			        {"moduleEnvironment", Compiler.ModuleEnvironment ? Compiler.ModuleEnvironment->GetCompileFingerprint() : ""},
			        {"processors", Processing.Registry ? Processing.Registry->GetFingerprint() : ""},
			        {"processorConfiguration", Processing.ImplementationFingerprint},
			        {"processingOptions", {Processing.MaxOperations, Processing.MaxSourceBytes, Processing.MaxInputBytes,
			            Processing.MaxEvents, Processing.MaxDependencies, Processing.CommentRetention, Processing.WritableModules,
			            Processing.bCacheable, bool(Processing.PrepareSource), bool(Processing.ReadDependency)}},
			        {"initialDeps", InitialDeps},
			        {"annotationDefs", AnnotationDefs},
			        {"constantLimits", {Constants.MaxWork, Constants.MaxCallDepth, Constants.MaxExpressionDepth,
			            Constants.MaxMemoryBytes, Constants.MaxCacheBytes}},
			        {"annotationLimits", {Annotation.MaxOperations, Annotation.MaxSourceBytes, Annotation.MaxProcessorsPerAnnotation,
			            bool(Annotation.ReadDependency)}},
			        {"annotations", Annotations},
			        {"scriptExtensions", {Compiler.ScriptCompileExtensions.Configuration, Compiler.ScriptCompileExtensions.BindingConfiguration,
			            Compiler.ScriptCompileExtensions.VmBackendPath, Compiler.ScriptCompileExtensions.bDisableVmBackend,
			            bool(Compiler.ScriptCompileExtensions.VmBackendFactory), ScriptRoots}}}},
			};
			Out.ServicesDigest = Application::ContentSha256(ServicesPayload.dump());
			Out.LiveBindingProof = ComputeLiveHostBindingProofImpl(Services, &Out.CompileBindingsCatalogSha256);
			return Out;
		}

		FPlanVerificationResult VerifyPlanCurrent(const FBuildPlan::FImpl& Plan,
		    const FBuildRequest& Request, const FServices& Services)
		{
			GVerifyCalls.fetch_add(1, std::memory_order_relaxed);
			try
			{
				if (Request.CheckCancelled)
				{
					Request.CheckCancelled();
				}
				const auto Current = CollectNormalizedPlanInputs(Request, Services);
				if (Current != Plan.NormalizedInputs)
				{
					GVerifyStaleHits.fetch_add(1, std::memory_order_relaxed);
					return {FPlanVerificationResult::EStatus::Stale, "normalized-inputs-changed"};
				}
				if (Plan.bHasDynamicPlanChecks)
				{
					GVerifyReplanFallbacks.fetch_add(1, std::memory_order_relaxed);
					return {FPlanVerificationResult::EStatus::NeedsReplan, "dynamic-plan-checks"};
				}
				auto Limits = Request.Limits;
				Limits.Content.CheckCancelled = Request.CheckCancelled;
				for (const auto& MissingPath : Plan.MissingCandidates)
				{
					if (Request.CheckCancelled)
					{
						Request.CheckCancelled();
					}
					std::error_code StatusError;
					const auto Status = fs::symlink_status(PathUtil::FromUtf8(MissingPath), StatusError);
					if ((StatusError && StatusError != std::errc::no_such_file_or_directory) ||
					    (!StatusError && fs::exists(Status)))
					{
						GVerifyStaleHits.fetch_add(1, std::memory_order_relaxed);
						return {FPlanVerificationResult::EStatus::Stale, "missing-candidate-changed"};
					}
				}
				for (const auto& Input : Plan.Inputs)
				{
					if (Request.CheckCancelled)
					{
						Request.CheckCancelled();
					}
					const auto Path = PathUtil::FromUtf8(Input.first);
					if (Fingerprint(Path, Limits) != Input.second)
					{
						GVerifyStaleHits.fetch_add(1, std::memory_order_relaxed);
						return {FPlanVerificationResult::EStatus::Stale, "input-changed"};
					}
				}
				std::vector<fs::path> SearchRootPaths;
				SearchRootPaths.reserve(Plan.SearchRoots.size());
				for (const auto& RootText : Plan.SearchRoots)
				{
					SearchRootPaths.push_back(PathUtil::FromUtf8(RootText));
				}
				const auto CurrentScanned = ScanSearchRoots(
				    SearchRootPaths,
				    Plan.Request.ProjectRoot,
				    PathUtil::FromUtf8(Plan.OutputRoot),
				    Plan.NormalizedInputs.ExcludedDirectories,
				    Plan.NormalizedInputs.SourceExtensions,
				    Request.CheckCancelled);
				if (CurrentScanned != Plan.ScannedSourceFiles)
				{
					GVerifyStaleHits.fetch_add(1, std::memory_order_relaxed);
					return {FPlanVerificationResult::EStatus::Stale, "search-roots-changed"};
				}
				GVerifyCurrentHits.fetch_add(1, std::memory_order_relaxed);
				return {FPlanVerificationResult::EStatus::Current, {}};
			}
			catch (const FFailure&)
			{
				GVerifyReplanFallbacks.fetch_add(1, std::memory_order_relaxed);
				return {FPlanVerificationResult::EStatus::NeedsReplan, "verification-failure"};
			}
			catch (const std::exception&)
			{
				GVerifyReplanFallbacks.fetch_add(1, std::memory_order_relaxed);
				return {FPlanVerificationResult::EStatus::NeedsReplan, "verification-exception"};
			}
		}

		FPlanVerificationResult VerifyPlanCurrent(const FBuildPlan& Plan,
		    const FBuildRequest& Request, const FServices& Services)
		{
			return VerifyPlanCurrent(FPlanAccess::Impl(Plan), Request, Services);
		}

		FBuildPlanVerificationStatistics GetBuildPlanVerificationStatistics() noexcept
		{
			return {
			    GVerifyCalls.load(std::memory_order_relaxed),
			    GVerifyCurrentHits.load(std::memory_order_relaxed),
			    GVerifyStaleHits.load(std::memory_order_relaxed),
			    GVerifyReplanFallbacks.load(std::memory_order_relaxed),
			    GFullPlanCalls.load(std::memory_order_relaxed),
			};
		}
	}

	std::string FBuildPlan::ToJson() const
	{
		J Targets = J::array();
		for (const auto& N : Impl->Order)
		{
			J Outputs = J::object();
			for (const auto& O : Impl->Outputs.at(N))
			{
				Outputs[O.first] = {{"path", O.second.Path}, {"kind", O.second.Kind}, {"type", O.second.Type}};
			}
			Targets.push_back({{"id", N}, {"kind", Impl->Targets.at(N).at("kind")}, {"outputs", Outputs}, {"generatedInputsValidatedAtExecution", !References(Impl->Targets.at(N)).empty()}});
		}
		return J{{"format", "veroscript-build-plan"}, {"formatVersion", "0.1.1"}, {"identity", Impl->Identity},
		    {"projectRoot", Impl->Request.ProjectRoot}, {"profile", Impl->Request.Profile}, {"platform", Impl->Platform},
		    {"targets", Targets}, {"inputFiles", Impl->Inputs.size()}, {"derivedProtectionRequiresExplicitPolicy", true}}
		    .dump(2);
	}

	const std::vector<std::string>& FBuildPlan::GetOrder() const
	{
		return Impl->Order;
	}

	const std::string& FBuildPlan::GetIdentity() const
	{
		return Impl->Identity;
	}

	FBuildPlan::FBuildPlan(std::shared_ptr<FImpl> P) : Impl(std::move(P))
	{
	}

	std::string FBuildResult::ToJson() const
	{
		J T = J::array(), D = J::array();
		for (const auto& R : Targets)
		{
			J A = J::array();
			for (const auto& O : R.Artifacts)
			{
				A.push_back({{"output", O.Output}, {"path", O.Path}, {"kind", O.Kind}, {"type", O.Type}, {"sha256", O.Identity}, {"signature", O.SignaturePath}});
			}
			J TargetRecord{{"id", R.Id}, {"cached", R.Cached}, {"artifacts", A}};
			if (R.ReusedProgramEntry || R.ProgramEmitCount || !R.ProgramEntrySha256.empty())
			{
				TargetRecord["reusedProgramEntry"] = R.ReusedProgramEntry;
				TargetRecord["programEmitCount"] = R.ProgramEmitCount;
				TargetRecord["programEntrySha256"] = R.ProgramEntrySha256;
			}
			T.push_back(std::move(TargetRecord));
		}
		for (const auto& E : Diagnostics)
		{
			D.push_back({{"code", E.Code}, {"message", E.Message}, {"target", E.Target}, {"path", E.Path}, {"stage", E.Stage}});
		}
		return J{{"format", "veroscript-build-result"}, {"formatVersion", "0.1.1"}, {"targets", T}, {"diagnostics", D}}.dump(2);
	}

	bool FBuilder::Plan(const FBuildRequest& Request, const FServices& Services,
	    std::shared_ptr<const FBuildPlan>& Out, FDiagnostic& Error)
	{
		GFullPlanCalls.fetch_add(1, std::memory_order_relaxed);
		Out.reset();
		std::string Current;
		try
		{
			auto P = std::make_shared<FBuildPlan::FImpl>();
			P->Request = Request;
			P->Services = Services;
			P->NormalizedInputs = CollectNormalizedPlanInputs(Request, Services);
			const auto& ExcludedDirectories = P->NormalizedInputs.ExcludedDirectories;
			const auto& SourceExtensions = P->NormalizedInputs.SourceExtensions;
			const auto FreezePaths = [](const auto& Source, auto& Storage, auto& Views)
			{
				for (const auto V : Source)
				{
					Storage.emplace_back(V);
				}
				Views.clear();
				for (const auto& V : Storage)
				{
					Views.emplace_back(V);
				}
			};
			FreezePaths(Services.Compile.ImportPaths, P->ImportPaths, P->Services.Compile.ImportPaths);
			FreezePaths(Services.Compile.StdlibSearchPaths, P->StdlibPaths, P->Services.Compile.StdlibSearchPaths);
			FreezePaths(Services.Compile.Defines, P->Defines, P->Services.Compile.Defines);
			FreezePaths(Services.Compile.ImplicitImportPaths, P->ImplicitImports, P->Services.Compile.ImplicitImportPaths);
			P->Request.Limits.Content.CheckCancelled = Request.CheckCancelled;
			Id(Request.Profile);
			const auto Root = PathUtil::FromUtf8(Request.ProjectRoot);
			Physical(Root);
			if (!fs::is_directory(Root))
			{
				Fail("project-root", "project root is not a directory");
			}
			P->Request.ProjectRoot = NativePathText(Root.lexically_normal());
			const auto ConfigPath = Request.BuildFile.empty() ? Root / "veroscript-build.json" : PathUtil::FromUtf8(Request.BuildFile);
			Physical(ConfigPath);
			P->Request.BuildFile = NativePathText(ConfigPath.lexically_normal());
			const auto ConfigurationText = Read(ConfigPath, P->Request.Limits);
			P->Configuration = ValidateConfiguration(ConfigurationText, P->Request);
			if (!P->Configuration.at("profiles").contains(Request.Profile))
			{
				Fail("profile", "unknown build profile", Request.Profile);
			}
			const auto& Profile = P->Configuration.at("profiles").at(Request.Profile);
			P->Targets = P->Configuration.at("targets");
			for (auto T = P->Targets.begin(); T != P->Targets.end(); ++T)
			{
				if (T.value().at("kind") == "library" || T.value().at("kind") == "application")
				{
					T.value()["compile"] = Merge(Profile.value("compile", J::object()), T.value().value("compile", J::object()));
				}
				const auto O = Profile.value("targetOverrides", J::object());
				if (O.contains(T.key()))
				{
					T.value() = Merge(T.value(), O.at(T.key()));
				}
			}
			// Validate merged policies with the exact same strict parser.
			auto Effective = P->Configuration;
			Effective["targets"] = P->Targets;
			Effective["profiles"] = {{"release", J::object()}};
			(void)ValidateConfiguration(Effective.dump(), P->Request);
			P->Platform = P->Configuration.value("platform", J("host"));
			if (P->Platform == "host")
			{
				P->Platform = Parse(Services.HostPlatformJson.empty() ? Application::HostApplicationTargetJson() : Services.HostPlatformJson, P->Request.Limits);
			}
			if (P->Platform != "portable" && !P->Platform.is_object())
			{
				Fail("platform", "platform must be host, portable or an explicit target");
			}
			if (P->Platform.is_object())
			{
				Application::FDiagnostic TargetError;
				Require(Application::ValidateApplicationTarget(P->Platform.dump(), TargetError, P->Request.Limits.Content), TargetError);
			}
			P->PlatformId = P->Platform == "portable"
			    ? "portable"
			    : P->Platform.at("os").get<std::string>() + "-" + P->Platform.at("arch").get<std::string>() + "-" +
			          Application::ContentSha256(P->Platform.dump()).substr(0, 12);
			const auto Output = Request.OutputDirectory.empty() ? Absolute(P->Configuration.value("outputDirectory", "dist"), Root) : PathUtil::FromUtf8(Request.OutputDirectory);
			Physical(Output, true);
			if (Under(Root, Output))
			{
				Fail("output-root", "output root cannot contain the project source root");
			}
			P->OutputRoot = NativePathText(Output);
			std::set<std::string> Paths;
			for (auto T = P->Targets.begin(); T != P->Targets.end(); ++T)
			{
				auto& Outputs = P->Outputs[T.key()];
				const auto K = T.value().at("kind").get<std::string>();
				if (K == "group")
				{
					continue;
				}
				const auto TargetRoot = Output / Request.Profile / P->PlatformId / T.key();
				const auto Add = [&](const std::string& Name, const std::string& Rel, const std::string& Type, const std::string& Kind)
				{
					Safe(Rel);
					FArtifact A{T.key(), Name, NativePathText(TargetRoot / PathUtil::FromUtf8(Rel)), Type, Kind, {}, P->Platform.dump(), {}, {}};
					const auto Key = PathUtil::IdentityKey(A.Path);
					for (const auto& Pth : Paths)
					{
						if (Under(PathUtil::FromUtf8(Key), PathUtil::FromUtf8(Pth)) || Under(PathUtil::FromUtf8(Pth), PathUtil::FromUtf8(Key)))
						{
							Fail("output-overlap", "build outputs overlap", A.Path);
						}
					}
					Paths.insert(Key);
					Outputs.emplace(Name, std::move(A));
				};
				if (K == "custom")
				{
					for (auto O = T.value()["outputs"].begin(); O != T.value()["outputs"].end(); ++O)
					{
						Add(O.key(), O.value().at("path"), O.value().at("type"), O.value().at("kind"));
					}
				}
				else
				{
					const auto BundleLayout = T.value().value("layout", "vsapp");
					const auto Kind = K == "bundle"
					    ? (BundleLayout == "directory" ? "application-directory"
					        : BundleLayout == "macos-app" ? "application-bundle"
					        : BundleLayout == "vsapp" ? "application"
					                                  : "generic")
					    : K == "deployment" ? "environment"
					                        : K;
					Add("main", T.value().at("output"),
					    K == "deployment" || (K == "bundle" && (BundleLayout == "directory" || BundleLayout == "macos-app")) ? "directory" : "file",
					    Kind);
					const auto Protection = Detail::Protection(T.value().value("protection", J::object()), K == "application" || K == "bundle");
					if (!Protection.SigningKey.empty() && Protection.SignatureScope == "artifact")
					{
						Add("signature", T.value().at("output").get<std::string>() + ".sig.json", "file", "signature");
					}
				}
			}
			std::map<std::string, int> State;
			std::function<void(const std::string&, std::size_t)> Visit = [&](const std::string& N, std::size_t Depth)
			{
				if (Request.CheckCancelled)
				{
					Request.CheckCancelled();
				}
				if (Depth > Request.Limits.MaxDepth)
				{
					Fail("graph-depth", "build graph exceeds nesting budget", N);
				}
				if (!P->Targets.contains(N))
				{
					Fail("unknown-target", "unknown build target", N);
				}
				if (State[N] == 1)
				{
					Fail("build-cycle", "build graph contains a cycle", N);
				}
				if (State[N] == 2) return;
				State[N] = 1;
				const auto& T = P->Targets.at(N);
				CheckReferences(T, P->Outputs);
				auto Deps = References(T);
				for (const auto& D : T.value("dependsOn", std::vector<std::string>{}))
				{
					Deps.insert(D);
				}
				for (const auto& D : Deps)
				{
					Visit(D, Depth + 1);
				}
				State[N] = 2;
				P->Order.push_back(N);
			};
			// Validate every graph, even if capabilities for it are not requested.
			for (auto T = P->Targets.begin(); T != P->Targets.end(); ++T)
			{
				Visit(T.key(), 0);
			}
			P->Order.clear();
			State.clear();
			auto Targets = Request.Targets.empty() ? P->Configuration.value("defaultTargets", std::vector<std::string>{}) : Request.Targets;
			if (Targets.empty())
			{
				Fail("default-targets", "no target selected and no defaultTargets declared");
			}
			std::sort(Targets.begin(), Targets.end());
			for (const auto& T : Targets)
			{
				Visit(T, 0);
			}
			RecordInput(ConfigPath.lexically_normal(), Application::ContentSha256(ConfigurationText), P->Inputs, P->Request.Limits);
			for (const auto& N : P->Order)
			{
				Current = N;
				const auto& T = P->Targets.at(N);
				const auto K = T.at("kind").get<std::string>();
				for (const auto* F : {"entry", "source", "application"})
				{
					if (T.contains(F))
					{
						ExistingInput(T.at(F), *P, F == std::string("source"));
						if (F == std::string("entry"))
						{
							Type(T.at(F), {"source"}, P->Outputs);
						}
						if (F == std::string("application"))
						{
							Type(T.at(F), {"application"}, P->Outputs);
						}
					}
				}
				for (const auto& F : T.value("files", J::array()))
				{
					ExistingInput(F.at("from"), *P, F.at("from").is_string() && fs::is_directory(Absolute(F.at("from"), Root)));
					if (F.contains("signature"))
					{
						ExistingInput(F.at("signature"), *P, false);
					}
				}
				const auto Modules = T.value("modules", J::object());
				for (const auto& M : Modules)
				{
					ExistingInput(M, *P, false);
					Type(M, {"library", "source"}, P->Outputs);
				}
				for (const auto* C : {"runtime", "environment", "launcher"})
				{
					if (T.contains(C))
					{
						const auto& Component = T.at(C);
						for (const auto* F : {"component", "artifact", "path"})
						{
							if (Component.contains(F))
							{
								ExistingInput(Component.at(F), *P, Component.at(F).is_string() && fs::is_directory(Absolute(Component.at(F), Root)));
								Type(Component.at(F), {C == std::string("runtime") ? "runtime-component" : C == std::string("environment") ? "environment"
								                                                                                                           : "launcher"},
								    P->Outputs);
							}
						}
					}
				}
				if (K == "bundle")
				{
					const auto Layout = T.value("layout", "vsapp");
					const auto Launcher = T.value("launcher", J{{"mode", "none"}});
					const auto LauncherMode = Launcher.at("mode").get<std::string>();
					if (K == "bundle" && T.contains("environment") && T.at("environment").value("provision", "") == "locked")
					{
						P->bHasDynamicPlanChecks = true;
						if (!P->Platform.is_object())
						{
							Fail("bundle-target", "locked external provisioning requires an explicit target platform");
						}
						if (!Services.ValidateLockedDependencies)
						{
							Fail("locked-provisioning-service", "locked dependency validation service is unavailable");
						}
						const auto& Env = T.at("environment");
						if (!Env.contains("path") || Env.at("path").is_string())
						{
							const auto ReleaseRoot = Env.contains("path") ? Absolute(Env.at("path").get<std::string>(), Root) : Root;
							Physical(ReleaseRoot);
							if (!fs::is_directory(ReleaseRoot))
							{
								Fail("locked-project", "locked dependency project root is not a directory", NativePathText(ReleaseRoot));
							}
							const auto ManifestFile = ReleaseRoot / "veroscript-project.json";
							const auto LockFile = ReleaseRoot / "veroscript.lock";
							Physical(ManifestFile);
							Physical(LockFile);
							if (!fs::is_regular_file(ManifestFile) || !fs::is_regular_file(LockFile))
							{
								Fail("locked-project", "locked provisioning requires veroscript-project.json and veroscript.lock");
							}
							Snapshot(ManifestFile, P->Inputs, P->Request.Limits);
							Snapshot(LockFile, P->Inputs, P->Request.Limits);
							bool SourceEntry = false;
							if (T.at("application").is_object())
							{
								const auto AppTarget = T.at("application").at("target").get<std::string>();
								if (P->Targets.contains(AppTarget) && P->Targets.at(AppTarget).value("kind", "") == "application")
								{
									SourceEntry = P->Targets.at(AppTarget).value("mode", "compiled") == "source";
								}
							}
							FLockedDependencyValidation Validation;
							FDiagnostic ValidationError;
							if (!Services.ValidateLockedDependencies(NativePathText(ReleaseRoot), P->Platform.dump(), SourceEntry, Validation, ValidationError))
							{
								Fail(ValidationError.Code.empty() ? "locked-provisioning" : ValidationError.Code,
								    ValidationError.Message.empty() ? "locked dependency validation failed" : ValidationError.Message,
								    ValidationError.Path);
							}
							for (const auto& Vendor : Validation.VendorFiles)
							{
								Safe(Vendor.RelativePath);
								const auto VendorPath = ReleaseRoot / PathUtil::FromUtf8(Vendor.RelativePath);
								Physical(VendorPath);
								if (!fs::is_regular_file(VendorPath) || !Under(VendorPath, ReleaseRoot))
								{
									Fail("locked-vendor", "locked vendor archive must be a physical file within the release root", Vendor.RelativePath);
								}
								if (Fingerprint(VendorPath, P->Request.Limits) != Vendor.Sha256)
								{
									Fail("locked-vendor-digest", "locked vendor archive digest differs from veroscript.lock", Vendor.RelativePath);
								}
								Snapshot(VendorPath, P->Inputs, P->Request.Limits);
								const auto SidecarPath = PathUtil::FromUtf8(NativePathText(VendorPath) + ".sig.json");
								if (fs::exists(SidecarPath))
								{
									Physical(SidecarPath);
									if (!fs::is_regular_file(SidecarPath) || !Under(SidecarPath, ReleaseRoot))
									{
										Fail("locked-vendor-signature", "locked vendor signature sidecar must be a physical file within the release root", Vendor.RelativePath + ".sig.json");
									}
									Snapshot(SidecarPath, P->Inputs, P->Request.Limits);
								}
								else
								{
									P->MissingCandidates.insert(NativePathText(SidecarPath.lexically_normal()));
								}
							}
						}
					}
					if (Layout == "macos-app" && (!P->Platform.is_object() || P->Platform.at("os") != "macos"))
					{
						Fail("bundle-layout", "macos-app layout requires a macOS target platform");
					}
					if (Layout == "single-file" && !P->Platform.is_object())
					{
						Fail("bundle-target", "single-file layout requires an explicit target platform");
					}
					if (Layout == "single-file" && P->Platform.is_object() && P->Platform.at("os") == "macos")
					{
						Fail("executable-platform", "single-file layout supports PE and ELF bootstraps; use macos-app, directory or zip for macOS");
					}
					if (LauncherMode != "none" && !P->Platform.is_object())
					{
						Fail("bundle-target", "native launcher requires an explicit target platform");
					}
					if (LauncherMode == "generated")
					{
						const auto TemplatePath = ResolveLauncherTemplate(P->Platform, Services);
						if (TemplatePath.empty())
						{
							Fail("launcher-provider", "no compatible launcher template was supplied for this target");
						}
						const auto LauncherPath = PathUtil::FromUtf8(TemplatePath);
						Physical(LauncherPath);
						if (!fs::is_regular_file(LauncherPath))
						{
							Fail("launcher-provider", "launcher template must be a regular file", TemplatePath);
						}
						Application::FDiagnostic LauncherError;
						Require(Application::ValidateExecutableForTarget(TemplatePath, P->Platform.dump(),
						            Layout == "single-file", LauncherError, P->Request.Limits.Content),
						    LauncherError);
						Snapshot(LauncherPath, P->Inputs, P->Request.Limits);
					}
					else if (LauncherMode == "existing" && Launcher.at("path").is_string())
					{
						const auto LauncherPath = Absolute(Launcher.at("path").get<std::string>(), Root);
						Application::FDiagnostic LauncherError;
						Require(Application::ValidateExecutableForTarget(NativePathText(LauncherPath), P->Platform.dump(),
						            Layout == "single-file", LauncherError, P->Request.Limits.Content),
						    LauncherError);
					}
				}
				if (K == "distribution" && !Services.Pack)
				{
					Fail("pack-service", "distribution packaging service is unavailable");
				}
				if (K == "deployment" && (!Services.Deploy || !Services.LeaseDeployment))
				{
					Fail("deploy-service", "dependency deployment and publisher lease services are required");
				}
				if (T.contains("protection") && !T.at("protection").empty() && !Services.Protection)
				{
					Fail("protection-service", "target requires a protection service");
				}
				if (K == "custom")
				{
					const auto Provider = T.at("provider").get<std::string>();
					for (const auto& I : T.value("inputs", J::object()))
					{
						ExistingInput(I, *P, I.is_string() && fs::is_directory(Absolute(I, Root)));
					}
					if (Provider == "process" || Provider == "script")
					{
						if ((Provider == "process" && !Services.AllowProcess) || (Provider == "script" && !Services.AllowScript))
						{
							Fail("step-permission", "custom step requires explicit host permission", Provider);
						}
						const auto& O = T.at("options");
						Keys(O, Provider == "process" ? std::initializer_list<const char*>{"program", "arguments", "cwd", "environment", "toolchainIdentity"} : std::initializer_list<const char*>{"entry", "toolchainIdentity"}, "custom.options");
						if (!O.at(Provider == "process" ? "program" : "entry").is_string() ||
						    (O.contains("toolchainIdentity") && !O.at("toolchainIdentity").is_string()))
						{
							Fail("step-options", "step paths and toolchain identity must be strings");
						}
						if (Provider == "process")
						{
							const auto Arguments = O.value("arguments", J::array()), Variables = O.value("environment", J::object());
							if (!Arguments.is_array() || !Variables.is_object())
							{
								Fail("step-options", "process arguments must be an array and environment must be an object");
							}
							for (const auto& A : Arguments)
							{
								if (A.is_string())
								{
									continue;
								}
								Keys(A, {"input", "output"}, "process.argument");
								if (A.size() != 1 || !A.begin().value().is_string())
								{
									Fail("step-options", "invalid process argument reference");
								}
								const auto Name = A.begin().value().get<std::string>();
								if (!(A.contains("input") ? T.value("inputs", J::object()).contains(Name) : T.at("outputs").contains(Name)))
								{
									Fail("step-options", "unknown named process input or output", Name);
								}
							}
							for (auto V = Variables.begin(); V != Variables.end(); ++V)
							{
								if (!V.value().is_string())
								{
									Fail("step-options", "process environment values must be strings", V.key());
								}
							}
							if (O.contains("cwd"))
							{
								if (!O.at("cwd").is_string() || !fs::is_directory(Absolute(O.at("cwd"), Root)))
								{
									Fail("step-options", "process working directory must exist");
								}
								Physical(Absolute(O.at("cwd"), Root));
							}
						}
						ExistingInput(O.at(Provider == "process" ? "program" : "entry"), *P, false);
						P->ProviderIdentities[Provider] = "veroscript." + Provider;
						P->ProviderVersions[Provider] = FormatVersion(VEROSCRIPT_VERSION);
						if (T.value("cache", false) && O.value("toolchainIdentity", "").empty())
						{
							Fail("step-cache", "cached custom steps require an explicit toolchain identity");
						}
					}
					else
					{
						P->bHasDynamicPlanChecks = true;
						const auto I = Services.Providers.find(Provider);
						if (I == Services.Providers.end() || !I->second || I->second->GetIdentity().empty() || I->second->GetVersion().empty())
						{
							Fail("provider", "custom build provider is unavailable", Provider);
						}
						if (!I->second->Plan(T.value("options", J::object()).dump(), P->Platform.dump(), Error))
						{
							throw FFailure(Error.Code, Error.Message, Error.Path);
						}
						if (T.value("cache", false) && !I->second->IsDeterministic())
						{
							Fail("provider-cache", "provider has not declared deterministic execution", Provider);
						}
						P->ProviderIdentities[Provider] = I->second->GetIdentity();
						P->ProviderVersions[Provider] = I->second->GetVersion();
					}
				}
			}
			for (const auto* Name : {"veroscript-project.json", "veroscript.lock"})
			{
				const auto Candidate = (Root / Name).lexically_normal();
				if (fs::exists(Candidate))
				{
					Snapshot(Candidate, P->Inputs, P->Request.Limits);
				}
				else
				{
					P->MissingCandidates.insert(NativePathText(Candidate));
				}
			}
			std::set<fs::path> SearchRoots{Root};
			for (const auto& V : P->ImportPaths)
			{
				SearchRoots.insert(Absolute(V, Root));
			}
			for (const auto& V : P->StdlibPaths)
			{
				SearchRoots.insert(Absolute(V, Root));
			}
			for (const auto& N : P->Order)
			{
				if (P->Targets.at(N).at("kind") == "custom" && P->Targets.at(N).at("provider") == "script")
				{
					SearchRoots.insert(Absolute(P->Targets.at(N).at("options").at("entry"), Root).parent_path());
				}
			}
			for (const auto& N : P->Order)
			{
				for (const auto* Field : {"importPaths", "stdlibSearchPaths"})
				{
					for (const auto& V : P->Targets.at(N).value("compile", J::object()).value(Field, std::vector<std::string>{}))
					{
						SearchRoots.insert(Absolute(V, Root));
					}
				}
			}
			std::vector<fs::path> SearchRootList(SearchRoots.begin(), SearchRoots.end());
			P->SearchRoots.reserve(SearchRootList.size());
			for (const auto& SearchRoot : SearchRootList)
			{
				P->SearchRoots.push_back(NativePathText(SearchRoot));
			}
			P->ScannedSourceFiles = ScanSearchRoots(
			    SearchRootList,
			    P->Request.ProjectRoot,
			    Output,
			    ExcludedDirectories,
			    SourceExtensions,
			    Request.CheckCancelled);
			for (const auto& ScannedFile : P->ScannedSourceFiles)
			{
				if (!P->Inputs.count(ScannedFile))
				{
					Snapshot(PathUtil::FromUtf8(ScannedFile), P->Inputs, P->Request.Limits);
				}
			}
			J HostCompile = J::object();
			HostCompile["macros"] = J::array();
			for (const auto& M : Services.Compile.PredefinedMacros)
			{
				HostCompile["macros"].push_back({M.Name, M.Parameters, M.Body, M.bVariadic, M.SourceName});
			}
			HostCompile["overlays"] = J::array();
			for (const auto& O : Services.Compile.SourceOverlays)
			{
				HostCompile["overlays"].push_back({O.Path, Application::ContentSha256(O.Source)});
			}
			HostCompile["processors"] = Services.Compile.CompileProcessing.Registry ? Services.Compile.CompileProcessing.Registry->GetFingerprint() : "";
			HostCompile["processorConfiguration"] = Services.Compile.CompileProcessing.ImplementationFingerprint;
			const auto& Compiler = Services.Compile;
			const auto& Constants = Compiler.ConstantEvaluationLimits;
			const auto& Processing = Compiler.CompileProcessing;
			const auto& Annotation = Compiler.AnnotationProcessing;
			HostCompile["constantLimits"] = {Constants.MaxWork, Constants.MaxCallDepth, Constants.MaxExpressionDepth,
			    Constants.MaxMemoryBytes, Constants.MaxCacheBytes};
			HostCompile["processingOptions"] = {Processing.MaxOperations, Processing.MaxSourceBytes, Processing.MaxInputBytes,
			    Processing.MaxEvents, Processing.MaxDependencies, Processing.CommentRetention, Processing.WritableModules, Processing.bCacheable};
			HostCompile["annotationLimits"] = {Annotation.MaxOperations, Annotation.MaxSourceBytes, Annotation.MaxProcessorsPerAnnotation};
			HostCompile["modes"] = {Compiler.bUseEnvironmentImplicitImports, Compiler.bEmitCoroutineBytecode, Compiler.bBuildPreprocessLineMaps};
			if (Compiler.Bindings && !Services.Identity.empty())
			{
				HostCompile["bindingCatalog"] = P->NormalizedInputs.CompileBindingsCatalogSha256;
				HostCompile["bindingRevision"] = Compiler.Bindings->GetRevision();
			}
			HostCompile["annotations"] = J::array();
			if (Services.Compile.AnnotationProcessing.Registry)
			{
				for (const auto& D : Services.Compile.AnnotationProcessing.Registry->GetProcessors())
				{
					HostCompile["annotations"].push_back({D.Name, D.ProcessorId, D.Version, D.ConfigurationKey, D.Order, D.Targets, D.Operations, D.Cacheable});
				}
			}
			HostCompile["scriptExtensions"] = Services.Compile.ScriptCompileExtensions.Configuration;
			HostCompile["scriptBindings"] = Services.Compile.ScriptCompileExtensions.BindingConfiguration;
			HostCompile["vmBackendPath"] = Services.Compile.ScriptCompileExtensions.VmBackendPath;
			if (Services.Compile.ScriptCompileExtensions.bDisableVmBackend)
			{
				HostCompile["vmBackendDisabled"] = true;
			}
			HostCompile["scriptRoots"] = J::array();
			for (const auto& R : Services.Compile.ScriptCompileExtensions.Roots)
			{
				HostCompile["scriptRoots"].push_back({R.Path, R.RegistrationEntry});
			}
			// Compile-only environment key used to prove program/entry.bin equivalence across archive-only resource edits.
			J CompileKeyPayload = MakeCommonBuildKeyFields(BuildCacheRevision, Request, *P, Services, HostCompile);
			P->CompileEnvironmentKey = Application::ContentSha256(CompileKeyPayload.dump());
			// Discovery environment key: preserves target, search order, processing config, limits,
			// host identity and providers, while excluding scanned source file content hashes so
			// body-only edits can be screened independently of FBuildPlan::GetIdentity().
			J DiscoveryEnvPayload = CompileKeyPayload;
			DiscoveryEnvPayload["config"] = P->Configuration;
			DiscoveryEnvPayload["roots"] = {P->Request.ProjectRoot, P->Request.BuildFile, P->OutputRoot};
			DiscoveryEnvPayload["order"] = P->Order;
			DiscoveryEnvPayload["searchRoots"] = P->SearchRoots;
			DiscoveryEnvPayload["sourceScan"] = {ExcludedDirectories, SourceExtensions};
			DiscoveryEnvPayload["limits"] = P->NormalizedInputs.LimitsDigest;
			DiscoveryEnvPayload["applicationEnvironment"] = Services.Application.Environment ? Services.Application.Environment->GetExecutionFingerprint() : "";
			DiscoveryEnvPayload["providers"] = P->ProviderIdentities;
			DiscoveryEnvPayload["versions"] = P->ProviderVersions;
			DiscoveryEnvPayload["protection"] = Services.Protection ? Services.Protection->GetIdentity() : "";
			P->DiscoveryEnvironmentKey = Application::ContentSha256(DiscoveryEnvPayload.dump());
			// Assembly rule changes must not reuse receipts from the previous pipeline.
			J PlanIdentityPayload = std::move(CompileKeyPayload);
			PlanIdentityPayload["config"] = P->Configuration;
			PlanIdentityPayload["roots"] = {P->Request.ProjectRoot, P->Request.BuildFile, P->OutputRoot};
			PlanIdentityPayload["order"] = P->Order;
			PlanIdentityPayload["sourceScan"] = {ExcludedDirectories, SourceExtensions};
			PlanIdentityPayload["applicationEnvironment"] = Services.Application.Environment ? Services.Application.Environment->GetExecutionFingerprint() : "";
			PlanIdentityPayload["inputs"] = P->Inputs;
			PlanIdentityPayload["providers"] = P->ProviderIdentities;
			PlanIdentityPayload["versions"] = P->ProviderVersions;
			PlanIdentityPayload["protection"] = Services.Protection ? Services.Protection->GetIdentity() : "";
			P->Identity = Application::ContentSha256(PlanIdentityPayload.dump());
			Out = std::shared_ptr<const FBuildPlan>(new FBuildPlan(std::move(P)));
			Error = {};
			return true;
		}
		catch (const FFailure& E)
		{
			Error = E.Diagnostic;
			Error.Target = Current;
			Error.Stage = "plan";
			return false;
		}
		catch (const std::exception& E)
		{
			Error = {"build-plan", E.what(), Current, {}, "plan"};
			return false;
		}
	}
}
