// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptGuiProjectAnalysis.h"
#include "VeroScriptGuiCompilerRegistration.h"
#include "VeroScriptGuiVersion.h"
#include "VeroScriptPackageManager.h"

namespace VeroScript::Gui
{
	namespace
	{
		bool DescribeGuiAnalysis(const FResolvedModule& Framework, std::vector<FCompileProcessorDesc>& Output,
		    std::string& Error, bool bFrameworkOnly)
		{
			auto Operations = StaticGuiCompilerOutputOperations();
			FCompileProcessorDesc Declarations, Markup;
			if (!DescribeGuiProcessors({}, Operations, Declarations, Markup, Error, Framework.Path)) return false;
			Output.push_back(std::move(Declarations));
			if (!bFrameworkOnly)
			{
				Output.push_back(std::move(Markup));
				Output.push_back(MakeGuiSourceImportProcessor(Framework.Path, std::move(Operations)));
			}
			return true;
		}
	}

	void ConfigureGuiProjectAnalysis(Packages::FCoreEnvironmentOptions& Options)
	{
		Packages::FCoreEnvironmentOptions::FAnalysisCompiler Compiler;
		Compiler.Version = Version;
		Compiler.FrameworkModule = "VeroScriptGui.vs";
		Compiler.FrameworkContentIdentity = VEROSCRIPT_GUI_FRAMEWORK_SHA256;
		Compiler.SourceExtension = ".vswml";
		Compiler.Describe = [](const auto& Framework, auto& Output, auto& Error)
		{
			return DescribeGuiAnalysis(Framework, Output, Error, false);
		};
		Compiler.DescribeFramework = [](const auto& Framework, auto& Output, auto& Error)
		{
			return DescribeGuiAnalysis(Framework, Output, Error, true);
		};
		Options.AnalysisCompilers.emplace(std::make_pair("vs-gui", "veroscript-gui-tools"), std::move(Compiler));
	}
}
