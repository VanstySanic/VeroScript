// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptNativeScriptServices.h"
#include "VeroScriptParser.h"

namespace VeroScript
{
	FScriptTokenization TokenizeScript(std::string_view Source, std::string_view Label)
	{
		VeroScriptLexer Lexer(Source, Label);
		auto Tokens = std::move(Lexer).TakeTokens();
		return {std::move(Tokens), Lexer.HasError() ? Lexer.GetErrorMessage() : std::string{}};
	}

	FParsedScriptFragment ParseScriptFragment(std::string_view Source, std::string_view Label, bool Body)
	{
		auto Input = TokenizeScript(Source, Label);
		FParsedScriptFragment Result;
		Result.Tokens = std::move(Input.Tokens);
		Result.Error = std::move(Input.Error);
		if (!Result.Error.empty()) return Result;
		VeroScriptParser Parser(Result.Tokens, Label);
		Parser.SetSourceText(Source);
		if (Body) Result.Body = Parser.ParseBodyFragment({}, {});
		else Result.Expression = Parser.ParseExpressionFragment({}, {});
		if (Parser.HasError()) Result.Error = Parser.GetError().Message;
		return Result;
	}

	std::shared_ptr<const INativeExtensionService> NativeScriptServices()
	{
		static const auto Service = []
		{
			auto Services = std::make_shared<FNativeScriptServices>();
			Services->FromUtf8 = &PathUtil::FromUtf8;
			Services->ToUtf8 = &PathUtil::ToUtf8;
			Services->IdentityKey = &PathUtil::IdentityKey;
			Services->Equal = &PathUtil::Equal;
			Services->MakeTemporarySiblingPath = &PathUtil::MakeTemporarySiblingPath;
			Services->ReplaceFileAtomically = &PathUtil::ReplaceFileAtomically;
			Services->IsResourceDependencyId = &VeroScript::IsResourceDependencyId;
			Services->MakeResourceDependencyId = &VeroScript::MakeResourceDependencyId;
			Services->ParseResourceDependencyId = &VeroScript::ParseResourceDependencyId;
			Services->ValidateResourceRequest = &VeroScript::ValidateResourceRequest;
			Services->BuildPackage = &VeroScript::BuildPackage;
			Services->ReadPackage = &VeroScript::ReadPackage;
			Services->HasScriptCompileExtensionImport = &VeroScript::HasScriptCompileExtensionImport;
			Services->StripTypeScopeMarkers = &VeroScript::StripTypeScopeMarkers;
			Services->DecodeTemplateArgument = &VeroScript::DecodeTemplateArgument;
			Services->TryGetTemplateValueType = &VeroScript::TryGetTemplateValueType;
			Services->FormatTemplateArgument = &VeroScript::FormatTemplateArgument;
			Services->ConvertTemplateConstant = &VeroScript::ConvertTemplateConstant;
			Services->ToDouble = &Runtime::ToDouble;
			Services->IsReferenceTypeName = &Runtime::IsReferenceTypeName;
			Services->IsConstReferenceTypeName = &Runtime::IsConstReferenceTypeName;
			Services->IsScriptArgsArrayTypeName = &Runtime::IsScriptArgsArrayTypeName;
			Services->StripReferenceTypeName = &Runtime::StripReferenceTypeName;
			Services->ParseDynamicArrayElementType = &Runtime::ParseDynamicArrayElementType;
			Services->SplitSetElementType = &Runtime::SplitSetElementType;
			Services->ParseMultiSetElementType = &Runtime::ParseMultiSetElementType;
			Services->ParseQueueElementType = &Runtime::ParseQueueElementType;
			Services->ParseStackElementType = &Runtime::ParseStackElementType;
			Services->ParseChannelElementType = &Runtime::ParseChannelElementType;
			Services->ParseDequeElementType = &Runtime::ParseDequeElementType;
			Services->SplitMapType = &Runtime::SplitMapType;
			Services->SplitOrderedMapType = &Runtime::SplitOrderedMapType;
			Services->ParsePairType = &Runtime::ParsePairType;
			Services->ParseNativeArrayType = &Runtime::ParseNativeArrayType;
			Services->ValidateNativeArrayTypeLimits = &Runtime::ValidateNativeArrayTypeLimits;
			Services->ParseFunctionType = &Runtime::ParseFunctionType;
			Services->MakeFunctionTypeName = &Runtime::MakeFunctionTypeName;
			Services->ReadLocalizationContext = &I18n::FromScriptValue;
			Services->MakeLocalizationSnapshot = &I18n::ToScriptValue;
			Services->TokenizeScript = &VeroScript::TokenizeScript;
			Services->ParseScriptFragment = &VeroScript::ParseScriptFragment;
			Services->CaptureLocalizationSnapshot = &I18n::FI18nContext::CaptureSnapshot;
			Services->FindDocument = &FSourceMetadataSnapshot::FindDocument;
			Services->MatchesAnnotationName = &FSourceMetadataSnapshot::MatchesAnnotationName;
			Services->ReadModuleResource = &FModuleEnvironment::ReadResource;
			Services->ResolveBackend = &ResolveBackendSelection;
			Services->SelectBackend = &SelectServiceBackend;
			Services->FindServiceProvider = &FindNativeServiceProvider;
			Services->CreateService = &CreateNativeService;
			Services->SelectService = &CreateNativeService;
			Services->ParseTypePath = &VeroScript::ParseTypePath;
			return Services;
		}();
		return Service;
	}

	std::shared_ptr<const INativeExtensionService> NativePackagePreparationServices()
	{
		static const auto Service = []
		{
			auto Services = std::make_shared<FNativePackagePreparationServices>();
			Services->PreparePackageForEncoding = &VeroScript::PreparePackageForEncoding;
			Services->PrepareOwnedPackageForEncoding = &VeroScript::PrepareOwnedPackageForEncoding;
			Services->EncodePreparedPackage = &VeroScript::EncodePreparedPackage;
			Services->GetPreparedPackageModule = &VeroScript::GetPreparedPackageModule;
			Services->GetPreparedPackagePathProjection = &VeroScript::GetPreparedPackagePathProjection;
			Services->GetPackageWorkloadCounters = &VeroScript::GetPackageWorkloadCounters;
			Services->ResetPackageWorkloadCounters = &VeroScript::ResetPackageWorkloadCounters;
			Services->EstimateBytecodeModuleBytes = &VeroScript::EstimateBytecodeModuleBytes;
			return Services;
		}();
		return Service;
	}
}
