// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptDocumentHighlight.h"

#include "Internal/VeroScriptReferences.h"
#include "VeroScriptDiagnosticUtil.h"
#include "VeroScriptModuleLoader.h"
#include "VeroScriptOverlayUtil.h"

namespace VeroScript::Tooling
{
	namespace
	{
		bool SameDocumentPath(const std::string& Left, const std::string& Right)
		{
			return VeroScript::PathUtil::Equal(Left, Right);
		}

		Detail::FReferencesOptions ToEngineReferencesOptions(const FDocumentHighlightOptions& Options)
		{
			Detail::FReferencesOptions Out;
			Out.ImportPaths = Options.ImportPaths;
			Out.StdlibSearchPaths = Options.StdlibSearchPaths;
			Out.ImplicitImportPaths = Options.ImplicitImportPaths;
			Out.bAllowCircularImports = Options.bAllowCircularImports;
			Out.bAllowProjectWideAccess = Options.bAllowProjectWideAccess;
			Out.Defines = Options.Defines;
			Out.PredefinedMacros = Options.PredefinedMacros;
			Out.SourceOverlays = ToEngineOverlays(Options.SourceOverlays);
			Out.Bindings = Options.Bindings;
			Out.AnnotationProcessing = Options.AnnotationProcessing;
			Out.CompileProcessing = Options.CompileProcessing;
			Out.ScriptCompileExtensions = Options.ScriptCompileExtensions;
			Out.ModuleEnvironment = Options.ModuleEnvironment;
			Out.bCurrentDocumentOnly = true;
			return Out;
		}

		FDocumentHighlightResult FromEngineReferences(
			const Detail::FReferencesResult& References,
			const std::string_view FileLabel)
		{
			FDocumentHighlightResult Result;
			Result.bSuccess = References.bSuccess;
			if (!References.bSuccess)
			{
				AppendToolingDiagnostics(
					Result.Diagnostics,
					References.Error,
					References.Diagnostics,
					FileLabel,
					"document highlight failed");
				return Result;
			}

			Result.bHasToken = References.bHasToken;
			Result.TokenText = References.TokenText;
			const std::string CurrentFile(FileLabel);
			Result.Highlights.reserve(References.References.size());
			for (const Detail::FReferenceHit& Hit : References.References)
			{
				const std::string HitFile = Hit.FileLabel.empty() ? CurrentFile : Hit.FileLabel;
				if (!SameDocumentPath(HitFile, CurrentFile))
				{
					continue;
				}
				FDocumentHighlight Highlight;
				Highlight.Range.StartLine = Hit.Line;
				Highlight.Range.StartColumn = Hit.StartColumn;
				Highlight.Range.EndLine = Hit.Line;
				Highlight.Range.EndColumn = Hit.EndColumn;
				Highlight.Kind = Hit.bIsWrite
					? EDocumentHighlightKind::Write
					: (Hit.bIsDefinition
						? EDocumentHighlightKind::Text
						: EDocumentHighlightKind::Read);
				Result.Highlights.push_back(std::move(Highlight));
			}
			return Result;
		}
	}

	FDocumentHighlightResult VeroScriptDocumentHighlight::HighlightsAtSource(
		const std::string_view Source,
		const FTextPosition Position,
		const std::string_view FileLabel,
		const FDocumentHighlightOptions& Options)
	{
		if (Options.ModuleEnvironment && Options.CompileProcessing.ModuleEnvironment != Options.ModuleEnvironment)
		{
			auto Effective = Options;
			std::string Failure;
			if (!ResolveToolingModuleEnvironment(Effective, Failure))
			{
				return ToolingModuleEnvironmentFailure<FDocumentHighlightResult>(Failure);
			}

			return HighlightsAtSource(Source, Position, FileLabel, Effective);
		}

		return FromEngineReferences(
			Detail::VeroScriptReferences::FindAtSource(
				Source,
				Detail::FTextPosition{Position.Line, Position.Column},
				FileLabel,
				ToEngineReferencesOptions(Options)),
			FileLabel);
	}

	FDocumentHighlightResult VeroScriptDocumentHighlight::HighlightsAtFile(
		const std::string_view FilePath,
		const FTextPosition Position,
		const FDocumentHighlightOptions& Options)
	{
		if (Options.ModuleEnvironment && Options.CompileProcessing.ModuleEnvironment != Options.ModuleEnvironment)
		{
			auto Effective = Options;
			std::string Failure;
			if (!ResolveToolingModuleEnvironment(Effective, Failure))
			{
				return ToolingModuleEnvironmentFailure<FDocumentHighlightResult>(Failure);
			}

			return HighlightsAtFile(FilePath, Position, Effective);
		}

		return FromEngineReferences(
			Detail::VeroScriptReferences::FindAtFile(
				FilePath,
				Detail::FTextPosition{Position.Line, Position.Column},
				ToEngineReferencesOptions(Options)),
			FilePath);
	}
}
