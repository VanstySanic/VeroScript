// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptCli.h"
#include "VeroScriptStdioVm.h"
#include "VeroScriptTooling.h"

#include <iostream>
#include <utility>

#if defined(_WIN32)
#include <fcntl.h>
#include <io.h>
#endif

int VeroScript::Cli::Run(int Argc, char** Argv)
{
	// Thin alias of `veroscript --debug` (same DAP stdio host).
	#if defined(_WIN32)
	if (_setmode(_fileno(stdin), _O_BINARY) == -1
		|| _setmode(_fileno(stdout), _O_BINARY) == -1)
	{
		std::cerr << "veroscript-dap: failed to configure binary stdio\n";
		return 1;
	}
	#endif
	VeroScript::Tooling::FDapStdioRunOptions Options;
	auto Vm = StdioVmOptions(Argc, Argv);
	Options.bDisableVmBackend = Vm.bDisableVmBackend;
	Options.VmBackendFactory = std::move(Vm.VmBackendFactory);
	Options.VmBackendPath = std::move(Vm.VmBackendPath);
	return VeroScript::Tooling::VeroScriptDapStdio::Run(std::cin, std::cout, Options);
}
