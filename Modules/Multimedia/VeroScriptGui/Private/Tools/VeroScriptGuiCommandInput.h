// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptCommandLineProgram.h"

namespace VeroScript::Gui::CommandLine
{
	enum class ETask
	{
		Check,
		Compile,
		Preview
	};
	struct FArguments
	{
		std::string Input, Output, Name = "gui-app";
		std::int64_t Frames = 0;
		bool bInspect = false;
		std::vector<std::string> Script, Assets;
	};

	bool Parse(const std::vector<std::string>&, ETask, FArguments&, std::string& Error);
	FCompileOptions CompilerOptions(const FEngineConfig&);
	std::string PreviewSource(const std::string& Path, const FArguments&,
	    const std::map<std::string, std::string>& Backends);
}
