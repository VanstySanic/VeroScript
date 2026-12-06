// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptGuiCompilerRegistration.h"

namespace VeroScript::Gui
{
	FCompileProcessorDesc MakeGuiMarkupProcessor(std::shared_ptr<const FGuiCompilationConfiguration> Configuration,
												 std::string ConfigurationKey, FGuiCompilerOutputOperations OutputOperations, bool bImportFramework = false,
		std::string FrameworkPath = {});
} // namespace VeroScript::Gui
