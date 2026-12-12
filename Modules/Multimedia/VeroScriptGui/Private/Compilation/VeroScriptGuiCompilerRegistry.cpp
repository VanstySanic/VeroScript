// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptGuiCompilerRegistration.h"
#include <algorithm>

namespace VeroScript::Gui
{
	FGuiCompilerOutputOperations StaticGuiCompilerOutputOperations()
	{
		return {
		    [](FCompileProcessingOutput& Output, FCompileGenerationOperation Operation)
		    {
			    Output.SubmitOperation(std::move(Operation));
		    },
		    [](FCompileProcessingOutput& Output, FScriptError Error)
		    {
			    Output.ReportDiagnostic(std::move(Error));
		    }};
	}

	bool ConfigureGuiCompilation(FCompileProcessingOptions& Options, std::string& Error)
	{
		return ConfigureGuiCompilation(Options, {}, Error);
	}

	bool ConfigureGuiCompilation(FCompileProcessingOptions& Options, const FGuiCompilationConfiguration& Configuration,
	    std::string& Error)
	{
		FCompileProcessorDesc Declarations, Markup;
		if (!DescribeGuiProcessors(Configuration, StaticGuiCompilerOutputOperations(), Declarations, Markup, Error))
		{
			return false;
		}
		auto Next = Options;
		if (Next.MaxOperations == 4096 || Next.MaxOperations == 8192)
		{
			Next.MaxOperations = 16384;
		}
		for (const auto* Name : GuiAnnotationNames)
		{
			const auto Found =
			    std::find_if(Next.AnnotationDefinitions.begin(), Next.AnnotationDefinitions.end(),
			        [&](const auto& Item)
			{
				return AnnotationNamesEqual(Item.Name, Name, false);
			});
			if (Found != Next.AnnotationDefinitions.end())
			{
				if (Found->CaseSensitive)
				{
					Error = "gui.annotation_policy_conflict: " + Found->Name;
					return false;
				}
				continue;
			}
			FAnnotationDefinition Definition;
			Definition.Name = Name;
			Definition.Id = std::string("gui:") + Name;
			Definition.ProviderId = "veroscript.gui";
			Definition.CaseSensitive = false;
			Next.AnnotationDefinitions.push_back(std::move(Definition));
		}
		auto Registry = std::make_shared<FCompileProcessorRegistry>();
		bool bHasDeclarations = false, bHasMarkup = false;
		if (Next.Registry)
		{
			for (const auto& Existing : Next.Registry->GetProcessors())
			{
				if (!Registry->Register(Existing, Error))
				{
					return false;
				}
				if (Existing.ProcessorId == Declarations.ProcessorId)
				{
					if (Existing.Version != Declarations.Version || Existing.ConfigurationKey != Declarations.ConfigurationKey)
					{
						Error = "gui.processor_configuration_conflict";
						return false;
					}
					if (!Next.Registry->IsFrozen())
					{
						Error = "gui.processor_registry_must_be_frozen";
						return false;
					}
					bHasDeclarations = true;
				}
				if (Existing.ProcessorId == Markup.ProcessorId)
				{
					if (Existing.Version != Markup.Version || Existing.ConfigurationKey != Markup.ConfigurationKey)
					{
						Error = "gui.markup_processor_configuration_conflict";
						return false;
					}
					bHasMarkup = true;
				}
			}
		}
		if (!bHasDeclarations && !Registry->Register(std::move(Declarations), Error))
		{
			return false;
		}
		if (!bHasMarkup && !Registry->Register(std::move(Markup), Error))
		{
			return false;
		}
		Registry->Freeze();
		Next.Registry = std::move(Registry);
		Options = std::move(Next);
		return true;
	}
} // namespace VeroScript::Gui
