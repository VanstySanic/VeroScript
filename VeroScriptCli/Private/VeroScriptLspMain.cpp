// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptCli.h"
#include "VeroScriptStdioVm.h"
#include "VeroScriptTooling.h"
#if VEROSCRIPT_LSP_HAS_PACKAGE_RUNTIME
#include "VeroScriptLspPackages.h"
#endif

#include <iostream>

#if defined(_WIN32)
#include <fcntl.h>
#include <io.h>
#endif

int VeroScript::Cli::Run(int Argc, char** Argv)
{
	#if defined(_WIN32)
	if (_setmode(_fileno(stdin), _O_BINARY) == -1
		|| _setmode(_fileno(stdout), _O_BINARY) == -1)
	{
		std::cerr << "veroscript-lsp: failed to configure binary stdio\n";
		return 1;
	}
	#endif
	VeroScript::Tooling::FLspStdioRunOptions Options;
	Options.ScriptCompileExtensions = StdioVmOptions(Argc, Argv);
	#if VEROSCRIPT_LSP_HAS_PACKAGE_RUNTIME
	VeroScript::Cli::ConfigurePackageProjectEnvironments(Options);
	#endif
	return VeroScript::Tooling::VeroScriptLspStdio::Run(std::cin, std::cout, Options);
}
