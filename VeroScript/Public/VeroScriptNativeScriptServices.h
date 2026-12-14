// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptNativeExtension.h"
#include "VeroScriptPackage.h"
#include "VeroScriptPath.h"
#include "VeroScriptRuntime.h"
#include "VeroScriptScriptFragment.h"
#include "VeroScriptTemplate.h"
#include "VeroScriptTypeScope.h"

namespace VeroScript
{
	inline constexpr const char* NativeScriptServicesId = "veroscript.native.script";
	inline constexpr const char* NativeScriptServicesVersion = "0.3.1";

	// Matched SDK operations for native script adapters. Language parsing, codecs,
	// and value conversion use the same implementation as the host compiler.
	struct FNativeScriptServices final : INativeExtensionService
	{
		decltype(&PathUtil::FromUtf8) FromUtf8 = nullptr;
		decltype(&PathUtil::ToUtf8) ToUtf8 = nullptr;
		decltype(&PathUtil::IdentityKey) IdentityKey = nullptr;
		decltype(&PathUtil::Equal) Equal = nullptr;
		decltype(&PathUtil::MakeTemporarySiblingPath) MakeTemporarySiblingPath = nullptr;
		decltype(&PathUtil::ReplaceFileAtomically) ReplaceFileAtomically = nullptr;
		decltype(&VeroScript::IsResourceDependencyId) IsResourceDependencyId = nullptr;
		decltype(&VeroScript::MakeResourceDependencyId) MakeResourceDependencyId = nullptr;
		decltype(&VeroScript::ParseResourceDependencyId) ParseResourceDependencyId = nullptr;
		decltype(&VeroScript::ValidateResourceRequest) ValidateResourceRequest = nullptr;
		decltype(&VeroScript::BuildPackage) BuildPackage = nullptr;
		decltype(&VeroScript::ReadPackage) ReadPackage = nullptr;
		decltype(&VeroScript::HasScriptCompileExtensionImport) HasScriptCompileExtensionImport = nullptr;
		decltype(&VeroScript::StripTypeScopeMarkers) StripTypeScopeMarkers = nullptr;
		decltype(&VeroScript::DecodeTemplateArgument) DecodeTemplateArgument = nullptr;
		decltype(&VeroScript::TryGetTemplateValueType) TryGetTemplateValueType = nullptr;
		decltype(&VeroScript::FormatTemplateArgument) FormatTemplateArgument = nullptr;
		decltype(&VeroScript::ConvertTemplateConstant) ConvertTemplateConstant = nullptr;
		decltype(&Runtime::ToDouble) ToDouble = nullptr;
		decltype(&Runtime::IsReferenceTypeName) IsReferenceTypeName = nullptr;
		decltype(&Runtime::IsConstReferenceTypeName) IsConstReferenceTypeName = nullptr;
		decltype(&Runtime::IsScriptArgsArrayTypeName) IsScriptArgsArrayTypeName = nullptr;
		decltype(&Runtime::StripReferenceTypeName) StripReferenceTypeName = nullptr;
		decltype(&Runtime::ParseDynamicArrayElementType) ParseDynamicArrayElementType = nullptr;
		decltype(&Runtime::SplitSetElementType) SplitSetElementType = nullptr;
		decltype(&Runtime::ParseMultiSetElementType) ParseMultiSetElementType = nullptr;
		decltype(&Runtime::ParseQueueElementType) ParseQueueElementType = nullptr;
		decltype(&Runtime::ParseStackElementType) ParseStackElementType = nullptr;
		decltype(&Runtime::ParseChannelElementType) ParseChannelElementType = nullptr;
		decltype(&Runtime::ParseDequeElementType) ParseDequeElementType = nullptr;
		decltype(&Runtime::SplitMapType) SplitMapType = nullptr;
		decltype(&Runtime::SplitOrderedMapType) SplitOrderedMapType = nullptr;
		decltype(&Runtime::ParsePairType) ParsePairType = nullptr;
		decltype(&Runtime::ParseNativeArrayType) ParseNativeArrayType = nullptr;
		decltype(&Runtime::ValidateNativeArrayTypeLimits) ValidateNativeArrayTypeLimits = nullptr;
		decltype(&Runtime::ParseFunctionType) ParseFunctionType = nullptr;
		decltype(&Runtime::MakeFunctionTypeName) MakeFunctionTypeName = nullptr;
		bool (*ReadLocalizationContext)(const FValue& Value, std::shared_ptr<I18n::FI18nContext>& Context, I18n::FI18nError& Error) = nullptr;
		bool (*MakeLocalizationSnapshot)(const I18n::FI18nSnapshot& Snapshot, FValue& Value, I18n::FI18nError& Error) = nullptr;
		decltype(&VeroScript::TokenizeScript) TokenizeScript = nullptr;
		decltype(&VeroScript::ParseScriptFragment) ParseScriptFragment = nullptr;
		decltype(&I18n::FI18nContext::CaptureSnapshot) CaptureLocalizationSnapshot = nullptr;
		decltype(&FSourceMetadataSnapshot::FindDocument) FindDocument = nullptr;
		decltype(&FSourceMetadataSnapshot::MatchesAnnotationName) MatchesAnnotationName = nullptr;
		decltype(&FModuleEnvironment::ReadResource) ReadModuleResource = nullptr;
		decltype(&ResolveBackendSelection) ResolveBackend = nullptr;
		decltype(&SelectServiceBackend) SelectBackend = nullptr;
		decltype(&FindNativeServiceProvider) FindServiceProvider = nullptr;
		std::shared_ptr<FNativeServiceInstance> (*CreateService)(const FNativeServiceProviderDesc&,
		    const FNativeServiceCreateContext&, std::string&) = nullptr;
		std::shared_ptr<FNativeServiceInstance> (*SelectService)(const std::vector<FNativeServiceProviderDesc>&,
		    std::string_view, std::string_view, std::string_view, std::string_view,
		    const FNativeServiceCreateContext&, std::string&, FBackendSelectionResult*) = nullptr;
		decltype(&VeroScript::ParseTypePath) ParseTypePath = nullptr;
	};

	inline constexpr const char* NativePackagePreparationServicesId = "veroscript.native.package.preparation";
	inline constexpr const char* NativePackagePreparationServicesVersion = "0.1.0";

	// Optional independently versioned package preparation service for single-pass
	// portable projection and final encoding. Prepared handles are destroyed by the creator.
	struct FNativePackagePreparationServices final : INativeExtensionService
	{
		decltype(&VeroScript::PreparePackageForEncoding) PreparePackageForEncoding = nullptr;
		decltype(&VeroScript::PrepareOwnedPackageForEncoding) PrepareOwnedPackageForEncoding = nullptr;
		decltype(&VeroScript::EncodePreparedPackage) EncodePreparedPackage = nullptr;
		decltype(&VeroScript::GetPreparedPackageModule) GetPreparedPackageModule = nullptr;
		decltype(&VeroScript::GetPreparedPackagePathProjection) GetPreparedPackagePathProjection = nullptr;
		decltype(&VeroScript::GetPackageWorkloadCounters) GetPackageWorkloadCounters = nullptr;
		decltype(&VeroScript::ResetPackageWorkloadCounters) ResetPackageWorkloadCounters = nullptr;
		decltype(&VeroScript::EstimateBytecodeModuleBytes) EstimateBytecodeModuleBytes = nullptr;
	};
}
