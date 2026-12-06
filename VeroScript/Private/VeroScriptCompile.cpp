// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptCompile.h"
#include "ConstantEvaluation/VeroScriptConstantRequest.h"
#include "ModuleSupport/VeroScriptCompileInputTracking.h"

#include "VeroScriptAst.h"
#include "VeroScriptCompiler.h"
#include "VeroScriptDiagnostics.h"
#include "VeroScriptModuleLoader.h"
#include "VeroScriptModuleEnvironment.h"
#include "VeroScriptPath.h"

#include <unordered_set>
#include <algorithm>
#include <optional>

namespace VeroScript
{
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

		FCompileResult CompileProgram(
		    std::unique_ptr<FProgram> Program,
		    const FAnnotationProcessingOptions& Processing,
		    const std::vector<FNativeFunction>* Natives,
		    const IHostBindingCatalog* Bindings, const FConstantEvaluationLimits& Limits,
		    const bool bInspect, const bool bEmitCoroutineBytecode)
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
			Program->ConstantEvaluationLimits = CurrentConstantEvaluationRequest() ? CurrentConstantEvaluationRequest()->Limits : Limits;
			auto Preparation = VeroScriptProgramPreparation::Prepare(std::move(Program), Processing, Natives, Bindings);
			if (!Preparation.Succeeded()) return Fail(std::move(Preparation.Diagnostics));
			VeroScriptCompiler Compiler;
			Compiler.SetEmitCoroutineBytecode(bEmitCoroutineBytecode);
			std::unique_ptr<FBytecodeModule> Module;
			const bool Success = bInspect
			    ? Compiler.InspectPrepared(*Preparation.Prepared, Natives, Bindings)
			    : bool(Module = Compiler.CompilePrepared(*Preparation.Prepared, Natives, Bindings));
			if (!Success || Compiler.HasError())
			{
				std::vector<FScriptError> Diagnostics = Compiler.GetDiagnostics();
				if (Diagnostics.empty())
				{
					Diagnostics.push_back(Compiler.GetError());
				}
				Diagnostics.insert(Diagnostics.begin(), Preparation.Diagnostics.begin(), Preparation.Diagnostics.end());
				return Fail(std::move(Diagnostics));
			}
			FCompileResult Result;
			Result.bSuccess = true;
			Result.Module = std::move(Module);
			Result.PreparedProgram = std::move(Preparation.Prepared);
			Result.Diagnostics = std::move(Preparation.Diagnostics);
			return Result;
		}
		FCompileResult CompileInput(const std::optional<std::string_view> Source,
		    const std::string_view Path, const FCompileOptions& Options, const bool bInspect,
		    const CompileInputs::FLibraryReadScope::FObserver* RecordLibrary = nullptr)
		try
		{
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
				return CompileInput(Source, Path, Effective, bInspect, RecordLibrary);
			}
			CompileInputs::FTrackingScope Tracking(Options.bTrackInputSnapshot);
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
			ApplyOverlays(Loader, Options);
			ApplyDefines(Loader, Options);
			ApplyHostTypeNames(Loader, Options.Bindings);
			auto Program = [&]
			{
				if (RecordLibrary)
				{
					CompileInputs::FLibraryReadScope Reads(Loader, *RecordLibrary);
					return Loader.LoadSourceModule(*Source, Path);
				}
				return Source ? Loader.LoadSourceModule(*Source, Path) : Loader.LoadMainModule();
			}();
			if (Loader.HasError() || !Program)
			{
				auto Result = FailFromLoader(Loader, Source ? "diag.failed_to_load_source_module" : "diag.failed_to_load_module");
				if (Inputs == &Tracking)
				{
					Result.InputSnapshot = Tracking.Finish(false, Loader.GetModuleResolutionFingerprint());
				}
				return Result;
			}
			auto Result = CompileProgram(std::move(Program), Options.AnnotationProcessing, ResolveNatives(Options),
			    Options.Bindings, Options.ConstantEvaluationLimits, bInspect, Options.bEmitCoroutineBytecode);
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
			if (Inputs == &Tracking)
			{
				Result.InputSnapshot = Tracking.Finish(Result.bSuccess, Loader.GetModuleResolutionFingerprint());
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
		return CompileInput(Source, Path, Options, false, &RecordLibrary);
	}

	FCompileResult VeroScriptCompile::CompileSource(
	    const std::string_view Source, const std::string_view FileLabel, const FCompileOptions& Options)
	{
		return CompileInput(Source, FileLabel, Options, false);
	}

	FCompileResult VeroScriptCompile::CompileFile(
	    const std::string_view FilePath, const FCompileOptions& Options)
	{
		return CompileInput(std::nullopt, FilePath, Options, false);
	}

	namespace
	{
		FDeclarationInspectionResult MakeDeclarationInspection(FCompileResult Result)
		{
			return {Result.bSuccess, std::move(Result.Error), std::move(Result.Diagnostics),
			    std::move(Result.PreparedProgram), std::move(Result.LoadedModulePaths),
			    std::move(Result.PreprocessLineMaps), std::move(Result.InputSnapshot), std::move(Result.Module)};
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
		    Mode == EDeclarationInspectionMode::Declarations));
	}

	FDeclarationInspectionResult VeroScriptCompile::InspectSource(
	    const std::string_view Source, const std::string_view FileLabel, const FCompileOptions& Options,
	    const EDeclarationInspectionMode Mode)
	{
		return MakeDeclarationInspection(CompileInput(Source, FileLabel, Options,
		    Mode == EDeclarationInspectionMode::Declarations));
	}
}
