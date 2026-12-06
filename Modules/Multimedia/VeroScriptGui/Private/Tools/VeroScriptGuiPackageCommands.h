// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptGuiCommandInput.h"

namespace VeroScript::Gui
{
	class FGuiPackageCommands final
	{
	public:
		explicit FGuiPackageCommands(std::string Framework) : Framework(std::move(Framework)) {}
		bool Register(const ICommandLineExtensionService&, std::string& Error);

	private:
		using ETask = CommandLine::ETask;
		static int Check(const FCommandLineContext&, const std::vector<std::string>&, void*);
		static int Compile(const FCommandLineContext&, const std::vector<std::string>&, void*);
		static int Preview(const FCommandLineContext&, const std::vector<std::string>&, void*);
		int Run(ETask, const FCommandLineContext&, const std::vector<std::string>&) const;

		std::string Framework;
		std::map<std::string, std::string> Backends;
		std::shared_ptr<const ICommandLineProgramService> Programs;
	};
}
