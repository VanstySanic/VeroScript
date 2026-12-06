// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptLspPackages.h"
#include "VeroScriptLspStdio.h"
#include "VeroScriptModuleEnvironment.h"
#include "VeroScriptPackageManager.h"
#include "VeroScriptPath.h"
#include "VeroScriptWorkspace.h"
#if defined(VEROSCRIPT_LSP_HAS_GUI_COMPILER)
#include "VeroScriptGuiProjectAnalysis.h"
#endif

#include <algorithm>
#include <filesystem>
#include <set>

namespace VeroScript::Cli
{
	namespace
	{
		namespace fs = std::filesystem;

		Tooling::FLspProjectEnvironmentSnapshot Failure(const Packages::FDiagnostic& Error)
		{
			Tooling::FLspProjectEnvironmentSnapshot Result;
			Result.ErrorCode = Error.Code;
			Result.ErrorMessage = Error.Message;
			Result.ErrorPath = Error.Field.empty() ? Error.Source : Error.Field;
			if (!Error.Package.empty()) Result.ErrorMessage = Error.Package + ": " + Result.ErrorMessage;
			return Result;
		}

		std::vector<std::string> EffectiveStdlibPaths(const std::vector<std::string>& Paths,
		    const fs::path& Startup, const fs::path& ExecutableDirectory)
		{
			std::vector<std::string> Result;
			std::set<std::string> Seen;
			const auto Add = [&](const fs::path& Candidate)
			{
				const auto Path = Candidate.is_absolute() ? Candidate : Startup / Candidate;
				std::error_code Error;
				const auto Canonical = fs::weakly_canonical(Path, Error);
				const auto Spelling = PathUtil::ToUtf8(Error ? Path.lexically_normal() : Canonical);
				if (Seen.insert(PathUtil::IdentityKey(Spelling)).second) Result.push_back(Spelling);
			};
			for (const auto& Path : Paths) Add(PathUtil::FromUtf8(Path));
			if (Paths.empty())
			{
				for (const auto& Path : {ExecutableDirectory / "stdlib",
				        ExecutableDirectory.parent_path() / "assets/stdlib"})
				{
					std::error_code Error;
					if (fs::is_directory(Path, Error)) Add(Path);
				}
			}
			return Result;
		}
	}

	void ConfigurePackageProjectEnvironments(Tooling::FLspStdioRunOptions& Options)
	{
		std::error_code Error;
		const auto Startup = fs::current_path(Error);
		const auto ExecutableDirectory = PathUtil::FromUtf8(PathUtil::ExecutableDirectory());
		if (Error || !ExecutableDirectory.is_absolute()) return;
		Options.ProjectManifestName = "veroscript-project.json";
		Options.ProjectWatcherPatterns = {"**/veroscript-project.json", "**/veroscript.lock",
		    "**/.veroscript/{state,transaction,environment}.json", "**/.veroscript/environment.lock",
		    "**/veroscript-component.json"};
		Options.SelectProjectEnvironment = [Startup, ExecutableDirectory](const Tooling::FLspProjectEnvironmentRequest& Context)
		{
			Packages::FRunEnvironmentRequest Request;
			Request.StartupDirectory = PathUtil::ToUtf8(Startup);
			Request.Executable = PathUtil::ToUtf8(ExecutableDirectory / "veroscript-lsp");
			Request.EntryFile = Context.DocumentPath;
			Request.WorkspaceBoundary = Context.WorkspaceBoundary;
			Request.Selection = {Context.bSelectComponent, Context.ExplicitPath};
			Request.Options.CheckCancelled = Context.CheckCancelled;
			Request.ObserveDiscoveryInput = Context.ObserveDiscoveryInput;
			Packages::FRunEnvironmentLocation Location;
			Packages::FDiagnostic Diagnostic;
			const bool Located = Packages::LocateRunEnvironment(Request, Location, Diagnostic);
			if (Context.CheckCancelled) Context.CheckCancelled();

			Tooling::FLspProjectEnvironmentSelection Selection;
			Selection.DiscoveryInputs = Location.DiscoveryInputs;
			const auto& Layout = Location.Layout;
			const auto& Root = Layout.Root.empty() ? Location.Input.Root : Layout.Root;
			const auto Directory = PathUtil::ToUtf8(PathUtil::FromUtf8(Context.DocumentPath).parent_path());
			Selection.Root = Context.WorkspaceBoundary.empty() ? Directory : Context.WorkspaceBoundary;
			if (Layout.Scope == Packages::EEnvironmentScope::Project && !Root.empty())
			{
				Selection.Root = Root;
			}
			else if (!Located && Root.empty() && PathUtil::FromUtf8(Diagnostic.Source).is_absolute())
			{
				std::error_code Error;
				if (fs::is_directory(PathUtil::FromUtf8(Diagnostic.Source), Error)) Selection.Root = Diagnostic.Source;
			}
			Selection.Identity = Root + "\n" + Layout.TargetKey + "\n" + Layout.Lockfile;
			if (!Layout.Root.empty())
			{
				Selection.EnvironmentInputs = {Layout.Requirements, Layout.Lockfile, Layout.State,
				    PathUtil::ToUtf8(PathUtil::FromUtf8(Layout.Management) / "transaction.json")};
			}
			if (!Located)
			{
				Selection.Identity += "\n" + Diagnostic.Code;
				if (Selection.EnvironmentInputs.empty()) Selection.EnvironmentInputs = Selection.DiscoveryInputs;
				Selection.Load = [Diagnostic](const auto&, const auto*, const auto&, const auto&) { return Failure(Diagnostic); };
			}
			else if (!Layout.Root.empty())
			{
				const auto SourceRoot = Selection.Root;
				Selection.Load = [Location = std::move(Location), SourceRoot, Startup, ExecutableDirectory](
				    const Tooling::FWorkspaceOptions& Options, const FHostBindingRegistry* Bindings,
				    const std::vector<std::string>& BindingCatalogPaths,
				    const std::function<void()>& Check)
				{
					Packages::FClientOptions ReadOnly;
					ReadOnly.WaitForReadOnlyLock = false;
					ReadOnly.CheckCancelled = Check;
					Packages::FDiagnostic Error;
					std::shared_ptr<const Packages::FInstalledEnvironment> Installed;
					if (!Packages::LoadRunEnvironment(Location, ReadOnly, Installed, Error))
					{
						Check();
						return Failure(Error);
					}
					Tooling::FLspProjectEnvironmentSnapshot Snapshot;
					if (!Installed) return Snapshot;

					Packages::FCoreEnvironmentOptions Compile;
					Compile.AnalysisOnly = true;
					#if defined(VEROSCRIPT_LSP_HAS_GUI_COMPILER)
					Gui::ConfigureGuiProjectAnalysis(Compile);
					#endif
					Compile.EntryRoot = SourceRoot;
					Compile.BaseBindings = BindingCatalogPaths.empty() ? Bindings : nullptr;
					Compile.BaseBindingCatalogPaths = BindingCatalogPaths;
					Compile.StdlibSearchPaths = EffectiveStdlibPaths(Options.StdlibSearchPaths, Startup, ExecutableDirectory);
					Compile.ScriptCompileExtensions = Options.ScriptCompileExtensions;
					Compile.CheckBuildCancelled = Check;
					if (!Installed->BuildCoreEnvironment(Compile, Snapshot.ModuleEnvironment, Error))
					{
						Check();
						return Failure(Error);
					}
					#if defined(VEROSCRIPT_LSP_HAS_GUI_COMPILER)
					if (Snapshot.ModuleEnvironment)
					{
						const auto& Registry = Snapshot.ModuleEnvironment->GetDescription().CompileProcessing.Registry;
						Snapshot.bBackgroundDiagnostics = Registry && std::any_of(Registry->GetProcessors().begin(),
						    Registry->GetProcessors().end(), [](const FCompileProcessorDesc& Processor)
						    { return Processor.ProcessorId == "veroscript.gui.declarations"; });
					}
					#endif
					Snapshot.Generation = std::to_string(Installed->GetGeneration()) + ":" + Installed->GetFingerprint();
					return Snapshot;
				};
			}
			return Selection;
		};
	}
}
