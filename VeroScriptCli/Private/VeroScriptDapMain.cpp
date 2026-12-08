// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptCli.h"
#include "VeroScriptStdioVm.h"
#include "VeroScriptTooling.h"

#if defined(VEROSCRIPT_DAP_HAS_PACKAGE_RUNTIME)
#include "VeroScriptDapLocalLaunch.h"
#include "VeroScriptPackageManager.h"

#include <filesystem>
#include <system_error>
#endif

#include <iostream>
#include <utility>

#if defined(_WIN32)
#include <fcntl.h>
#include <io.h>
#endif

#if defined(VEROSCRIPT_DAP_HAS_PACKAGE_RUNTIME)
namespace VeroScript::Cli
{
	namespace
	{
		bool PrepareInstalledProject(Tooling::FDapLaunchArgs& Launch,
			const FHostBindingRegistry* Catalog, bool bOverrideProjectVm, std::string& Error)
		{
			namespace fs = std::filesystem;
			const auto Entry = PathUtil::FromUtf8(Launch.Path);
			std::error_code FileError;
			if (!fs::is_regular_file(Entry, FileError))
			{
				// The adapter reports the usual file-load error.
				return true;
			}

			const auto ExecutableRoot = PathUtil::FromUtf8(PathUtil::ExecutableDirectory());
			Packages::FRunEnvironmentRequest Request;
			Request.Executable = PathUtil::ToUtf8(ExecutableRoot / "veroscript-dap");
			Request.StartupDirectory = Launch.WorkingDirectory;
			if (Request.StartupDirectory.empty())
			{
				std::error_code StartupError;
				const auto StartupDirectory = fs::current_path(StartupError);
				if (StartupError)
				{
					Error = "cannot determine startup directory: " + StartupError.message();
					return false;
				}
				Request.StartupDirectory = PathUtil::ToUtf8(StartupDirectory);
			}
			Request.EntryFile = Launch.Path;
			Request.Options.WaitForReadOnlyLock = false;
			Packages::FDiagnostic Diagnostic;
			const auto PackageFailure = [&]
			{
				Error = "[" + Diagnostic.Code + "] " + Diagnostic.Message;
				return false;
			};
			std::shared_ptr<const Packages::FInstalledEnvironment> Installed;
			if (!Packages::ResolveRunEnvironment(Request, Installed, Diagnostic))
			{
				return PackageFailure();
			}
			if (!Installed)
			{
				return true;
			}

			Packages::FCoreEnvironmentOptions Environment;
			Environment.EntryRoot = Installed->GetLayout().Scope == Packages::EEnvironmentScope::Project
				? Installed->GetLayout().Root : PathUtil::ToUtf8(Entry.parent_path());
			Environment.BaseBindings = Catalog;
			Environment.CommandLineEntries.emplace();
			Environment.SelectedBackends["jit"] = "";
			const auto VmSelection = bOverrideProjectVm ? std::string{} : Installed->GetSelectedBackend("vm");
			if (VmSelection == DisabledBackend)
			{
				Error = "VM backend is disabled for local debug targets";
				return false;
			}
			if (bOverrideProjectVm)
			{
				Environment.SelectedBackends["vm"] = "";
			}
			Environment.StdlibSearchPaths = Launch.StdlibSearchPaths;
			if (Environment.StdlibSearchPaths.empty())
			{
				for (const auto& Path : {ExecutableRoot / "stdlib", ExecutableRoot.parent_path() / "assets/stdlib"})
				{
					if (fs::is_directory(Path))
					{
						Environment.StdlibSearchPaths.push_back(PathUtil::ToUtf8(Path));
					}
				}
			}
			if (!Installed->BuildCoreEnvironment(Environment, Launch.ModuleEnvironment, Diagnostic))
			{
				return PackageFailure();
			}
			if (!bOverrideProjectVm)
			{
				std::shared_ptr<const IVmBackendFactory> Factory;
				if (!Installed->LoadVmBackend(VmSelection, Factory, Diagnostic))
				{
					return PackageFailure();
				}
				if (Factory)
				{
					Launch.VmBackendFactory = std::move(Factory);
					Launch.VmBackendPath.clear();
				}
			}
			// The environment owns the composed catalog. Apply it during LoadFile.
			Launch.Bindings = nullptr;
			return true;
		}
	}
}
#endif

int VeroScript::Cli::Run(int Argc, char** Argv)
{
	#if defined(_WIN32)
	if (_setmode(_fileno(stdin), _O_BINARY) == -1
		|| _setmode(_fileno(stdout), _O_BINARY) == -1)
	{
		std::cerr << "veroscript-dap: failed to configure binary stdio\n";
		return 1;
	}
	#endif
	VeroScript::Tooling::FDapStdioRunOptions Options;
	#if defined(VEROSCRIPT_DAP_HAS_PACKAGE_RUNTIME)
	bool bOverrideProjectVm = false;
	auto Vm = StdioVmOptions(Argc, Argv, &bOverrideProjectVm);
	#else
	auto Vm = StdioVmOptions(Argc, Argv);
	#endif
	Options.bDisableVmBackend = Vm.bDisableVmBackend;
	Options.VmBackendFactory = std::move(Vm.VmBackendFactory);
	Options.VmBackendPath = std::move(Vm.VmBackendPath);
	#if defined(VEROSCRIPT_DAP_HAS_PACKAGE_RUNTIME)
	return VeroScript::Tooling::Internal::RunDapStdioWithLocalLaunchPreparation(
		std::cin, std::cout, Options, [bOverrideProjectVm](auto& Launch, const auto* Catalog, auto& Error)
		{
			return PrepareInstalledProject(Launch, Catalog, bOverrideProjectVm, Error);
		});
	#else
	return VeroScript::Tooling::VeroScriptDapStdio::Run(std::cin, std::cout, Options);
	#endif
}
