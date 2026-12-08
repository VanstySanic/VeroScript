// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptBackendSelection.h"
#include "VeroScriptBytecodeVmAssembly.h"
#include "VeroScriptScriptCompileExtensions.h"

namespace VeroScript::Cli
{
	// Keep the path unresolved until a launch or a script compile processor needs a VM.
	inline FScriptCompileExtensionsOptions StdioVmOptions(
		int Argc, char** Argv, bool* OverrideProjectVm = nullptr)
	{
		FScriptCompileExtensionsOptions Options;
		constexpr std::string_view Key = "--vm-backend";
		std::string_view Selection;
		for (int Index = 1; Index < Argc; ++Index)
		{
			const std::string_view Argument = Argv[Index];
			if (Argument == "--")
			{
				break;
			}
			if (Argument == Key)
			{
				Selection = Index + 1 < Argc ? Argv[++Index] : "";
				if (Selection.substr(0, 2) == "--")
				{
					Selection = {};
				}
			}
			else if (Argument.substr(0, Key.size() + 1) == "--vm-backend=")
			{
				Selection = Argument.substr(Key.size() + 1);
			}
			else
			{
				continue;
			}
			if (Selection.empty())
			{
				throw std::runtime_error("--vm-backend requires auto, none, vs-bytecode, a file or a directory");
			}
		}

		if (OverrideProjectVm)
		{
			*OverrideProjectVm = !Selection.empty() && Selection != AutomaticBackend;
		}
		if (Selection == DisabledBackend)
		{
			Options.bDisableVmBackend = true;
		}
		else if (!Selection.empty() && Selection != AutomaticBackend && Selection != "vs-bytecode")
		{
			const auto Path = PathUtil::FromUtf8(Selection);
			if (Path.has_root_name() && !Path.has_root_directory())
			{
				throw std::runtime_error("--vm-backend does not accept drive-relative paths");
			}
			Options.VmBackendPath = PathUtil::ToUtf8(std::filesystem::absolute(Path).lexically_normal());
		}
		else
		{
			#if VEROSCRIPT_STDIO_STATIC_VM
			Options.VmBackendFactory = BytecodeVm::CreateFactory(GetVmHostServices());
			#else
			const auto Directory = PathUtil::FromUtf8(PathUtil::ExecutableDirectory());
			if (Directory.is_absolute())
			{
				Options.VmBackendPath = BytecodeVm::RuntimeLibraryPath(PathUtil::ToUtf8(Directory / "veroscript"));
			}
			#endif
		}
		return Options;
	}
}
