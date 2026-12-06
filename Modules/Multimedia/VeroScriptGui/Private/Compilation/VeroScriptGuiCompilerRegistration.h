// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptGuiCompilation.h"

namespace VeroScript
{
	class INativeExtensionHost;
}

namespace VeroScript::Gui
{
	struct FGuiCompilerOutputOperations
	{
		std::function<void(FCompileProcessingOutput&, FCompileGenerationOperation)> Submit;
		std::function<void(FCompileProcessingOutput&, FScriptError)> Report;
	};

	class FGuiCompilerOutput
	{
	public:
		FGuiCompilerOutput(FCompileProcessingOutput& Output, const FGuiCompilerOutputOperations& Operations)
		    : Output(Output), Operations(Operations)
		{
		}
		void SubmitOperation(FCompileGenerationOperation Operation)
		{
			Operations.Submit(Output, std::move(Operation));
		}
		void ReportDiagnostic(FScriptError Error)
		{
			Operations.Report(Output, std::move(Error));
		}
		void AddDeclaration(FCompileScope Scope, std::string Source);
		void ReplaceBody(std::string Id, std::uint64_t Snapshot, std::string Source);
		void EditSource(FSourceRange Range, std::string Source, std::vector<FSourceDocument::FMapping> Mappings);

	private:
		FCompileProcessingOutput& Output;
		const FGuiCompilerOutputOperations& Operations;
	};

	inline constexpr const char* GuiAnnotationNames[] = {"@GuiWidget", "@GuiProperty", "@GuiMethod", "@GuiEvent"};

	FGuiCompilerOutputOperations StaticGuiCompilerOutputOperations();
	bool DescribeGuiProcessors(const FGuiCompilationConfiguration&, const FGuiCompilerOutputOperations&,
	    FCompileProcessorDesc& Declarations, FCompileProcessorDesc& Markup, std::string& Error,
	    const std::string& InstalledFramework = {});
	bool RegisterGuiCompiler(INativeExtensionHost&, const FGuiCompilationConfiguration&, std::string& Error,
	    const std::string& InstalledFramework = {});
	FCompileProcessorDesc MakeGuiSourceImportProcessor(std::string FrameworkPath, FGuiCompilerOutputOperations);
}
