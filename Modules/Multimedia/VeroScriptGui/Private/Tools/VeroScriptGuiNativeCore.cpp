// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptGuiNativeCore.h"
#include <atomic>
#include <mutex>

namespace VeroScript::Gui
{
	namespace
	{
		std::atomic<const FNativeScriptServices*> PublishedServices{nullptr};
		std::atomic<const FNativePackagePreparationServices*> PublishedPackagePreparationServices{nullptr};
	}

	bool InitializeNativeScriptServices(const INativeExtensionHost& Host, std::string& Error)
	{
		auto Services = std::dynamic_pointer_cast<const FNativeScriptServices>(
		    Host.GetService(NativeScriptServicesId, NativeScriptServicesVersion, Error));
		if (!Services)
		{
			if (Error.empty()) Error = "gui.incompatible_native_script_host";
			return false;
		}
		std::string OptionalError;
		auto PackagePreparation = std::dynamic_pointer_cast<const FNativePackagePreparationServices>(
		    Host.GetService(NativePackagePreparationServicesId, NativePackagePreparationServicesVersion, OptionalError));
		static std::mutex Mutex;
		static std::shared_ptr<const FNativeScriptServices> Owner;
		static std::shared_ptr<const FNativePackagePreparationServices> PackagePreparationOwner;
		std::lock_guard<std::mutex> Lock(Mutex);
		if (Owner && Owner.get() != Services.get())
		{
			Error = "gui.incompatible_native_script_host";
			return false;
		}
		if (!Owner)
		{
			Owner = std::move(Services);
			PublishedServices.store(Owner.get(), std::memory_order_release);
		}
		if (!PackagePreparationOwner && PackagePreparation)
		{
			PackagePreparationOwner = std::move(PackagePreparation);
			PublishedPackagePreparationServices.store(PackagePreparationOwner.get(), std::memory_order_release);
		}
		return true;
	}

	const FNativeScriptServices& GetNativeScriptServices() noexcept
	{
		return *PublishedServices.load(std::memory_order_acquire);
	}

	const FNativePackagePreparationServices* GetNativePackagePreparationServices() noexcept
	{
		return PublishedPackagePreparationServices.load(std::memory_order_acquire);
	}
}

namespace VeroScript
{
	std::filesystem::path PathUtil::FromUtf8(std::string_view Text)
	{
		return Gui::GetNativeScriptServices().FromUtf8(Text);
	}

	std::string PathUtil::ToUtf8(const std::filesystem::path& Path)
	{
		return Gui::GetNativeScriptServices().ToUtf8(Path);
	}

	std::string PathUtil::IdentityKey(std::string Path)
	{
		return Gui::GetNativeScriptServices().IdentityKey(std::move(Path));
	}

	bool PathUtil::Equal(const std::string& Left, const std::string& Right)
	{
		return Gui::GetNativeScriptServices().Equal(Left, Right);
	}

	std::filesystem::path PathUtil::MakeTemporarySiblingPath(const std::filesystem::path& Path)
	{
		return Gui::GetNativeScriptServices().MakeTemporarySiblingPath(Path);
	}

	bool PathUtil::ReplaceFileAtomically(const std::filesystem::path& Input, const std::filesystem::path& Output, std::error_code& Error)
	{
		return Gui::GetNativeScriptServices().ReplaceFileAtomically(Input, Output, Error);
	}

	bool IsResourceDependencyId(const std::string& Id) noexcept
	{
		return Gui::GetNativeScriptServices().IsResourceDependencyId(Id);
	}

	std::string MakeResourceDependencyId(const FResourceRequest& Request, const std::string& From)
	{
		return Gui::GetNativeScriptServices().MakeResourceDependencyId(Request, From);
	}

	bool ParseResourceDependencyId(const std::string& Id, FResourceRequest& Request, std::string& From)
	{
		return Gui::GetNativeScriptServices().ParseResourceDependencyId(Id, Request, From);
	}

	bool ValidateResourceRequest(const FResourceRequest& Request, std::string& Error)
	{
		return Gui::GetNativeScriptServices().ValidateResourceRequest(Request, Error);
	}

	bool BuildPackage(const FBytecodeModule& Module, const FPackageBuildOptions& Options, std::vector<std::uint8_t>& Bytes, std::string& Error)
	{
		return Gui::GetNativeScriptServices().BuildPackage(Module, Options, Bytes, Error);
	}

	bool ReadPackage(FByteView Bytes, FPackageData& Package, std::string& Error)
	{
		return Gui::GetNativeScriptServices().ReadPackage(Bytes, Package, Error);
	}

	bool HasScriptCompileExtensionImport(std::string_view Source)
	{
		return Gui::GetNativeScriptServices().HasScriptCompileExtensionImport(Source);
	}

	std::string StripTypeScopeMarkers(std::string Name)
	{
		return Gui::GetNativeScriptServices().StripTypeScopeMarkers(std::move(Name));
	}

	bool ParseTypePath(std::string_view Name, std::vector<FTypePathSegment>& Segments)
	{
		return Gui::GetNativeScriptServices().ParseTypePath(Name, Segments);
	}

	bool DecodeTemplateArgument(std::string_view Text, FTemplateArgument& Value)
	{
		return Gui::GetNativeScriptServices().DecodeTemplateArgument(Text, Value);
	}

	bool TryGetTemplateValueType(std::string_view Name, FTemplateValueType& Type)
	{
		return Gui::GetNativeScriptServices().TryGetTemplateValueType(Name, Type);
	}

	std::string FormatTemplateArgument(const FTemplateArgument& Value)
	{
		return Gui::GetNativeScriptServices().FormatTemplateArgument(Value);
	}

	FTemplateEvaluationResult ConvertTemplateConstant(const FTemplateConstant& Value, const FTemplateValueType& Type, bool Explicit, const FSourceLocation& Location)
	{
		return Gui::GetNativeScriptServices().ConvertTemplateConstant(Value, Type, Explicit, Location);
	}

	double Runtime::ToDouble(const FValue& Value)
	{
		return Gui::GetNativeScriptServices().ToDouble(Value);
	}

	bool Runtime::IsReferenceTypeName(std::string_view Type)
	{
		return Gui::GetNativeScriptServices().IsReferenceTypeName(Type);
	}

	bool Runtime::IsConstReferenceTypeName(std::string_view Type)
	{
		return Gui::GetNativeScriptServices().IsConstReferenceTypeName(Type);
	}

	bool Runtime::IsScriptArgsArrayTypeName(std::string_view Type)
	{
		return Gui::GetNativeScriptServices().IsScriptArgsArrayTypeName(Type);
	}

	std::string_view Runtime::StripReferenceTypeName(std::string_view Type)
	{
		return Gui::GetNativeScriptServices().StripReferenceTypeName(Type);
	}

	bool Runtime::ParseDynamicArrayElementType(std::string_view Type, std::string& Element)
	{
		return Gui::GetNativeScriptServices().ParseDynamicArrayElementType(Type, Element);
	}

	bool Runtime::SplitSetElementType(std::string_view Type, std::string& Element)
	{
		return Gui::GetNativeScriptServices().SplitSetElementType(Type, Element);
	}

	bool Runtime::ParseMultiSetElementType(std::string_view Type, std::string& Element)
	{
		return Gui::GetNativeScriptServices().ParseMultiSetElementType(Type, Element);
	}

	bool Runtime::ParseQueueElementType(std::string_view Type, std::string& Element)
	{
		return Gui::GetNativeScriptServices().ParseQueueElementType(Type, Element);
	}

	bool Runtime::ParseStackElementType(std::string_view Type, std::string& Element)
	{
		return Gui::GetNativeScriptServices().ParseStackElementType(Type, Element);
	}

	bool Runtime::ParseChannelElementType(std::string_view Type, std::string& Element)
	{
		return Gui::GetNativeScriptServices().ParseChannelElementType(Type, Element);
	}

	bool Runtime::ParseDequeElementType(std::string_view Type, std::string& Element)
	{
		return Gui::GetNativeScriptServices().ParseDequeElementType(Type, Element);
	}

	bool Runtime::SplitMapType(std::string_view Type, std::string& First, std::string& Second)
	{
		return Gui::GetNativeScriptServices().SplitMapType(Type, First, Second);
	}

	bool Runtime::SplitOrderedMapType(std::string_view Type, std::string& First, std::string& Second)
	{
		return Gui::GetNativeScriptServices().SplitOrderedMapType(Type, First, Second);
	}

	bool Runtime::ParsePairType(std::string_view Type, std::string& First, std::string& Second)
	{
		return Gui::GetNativeScriptServices().ParsePairType(Type, First, Second);
	}

	bool Runtime::ParseNativeArrayType(std::string_view Type, std::string& Element, std::uint32_t& Length)
	{
		return Gui::GetNativeScriptServices().ParseNativeArrayType(Type, Element, Length);
	}

	bool Runtime::ValidateNativeArrayTypeLimits(std::string_view Type, std::string* Error)
	{
		return Gui::GetNativeScriptServices().ValidateNativeArrayTypeLimits(Type, Error);
	}

	bool Runtime::ParseFunctionType(std::string_view Type, std::vector<std::string>& Parameters, std::string& Result)
	{
		return Gui::GetNativeScriptServices().ParseFunctionType(Type, Parameters, Result);
	}

	std::string Runtime::MakeFunctionTypeName(const std::vector<std::string>& Parameters, std::string_view Result)
	{
		return Gui::GetNativeScriptServices().MakeFunctionTypeName(Parameters, Result);
	}

	bool I18n::FromScriptValue(const FValue& Value, std::shared_ptr<FI18nContext>& Context, FI18nError& Error)
	{
		return Gui::GetNativeScriptServices().ReadLocalizationContext(Value, Context, Error);
	}

	bool I18n::ToScriptValue(const FI18nSnapshot& Snapshot, FValue& Value, FI18nError& Error)
	{
		return Gui::GetNativeScriptServices().MakeLocalizationSnapshot(Snapshot, Value, Error);
	}

	FScriptTokenization TokenizeScript(std::string_view Source, std::string_view Label)
	{
		return Gui::GetNativeScriptServices().TokenizeScript(Source, Label);
	}

	FParsedScriptFragment ParseScriptFragment(std::string_view Source, std::string_view Label, bool Body)
	{
		return Gui::GetNativeScriptServices().ParseScriptFragment(Source, Label, Body);
	}

	I18n::FI18nSnapshot I18n::FI18nContext::CaptureSnapshot() const
	{
		return (this->*Gui::GetNativeScriptServices().CaptureLocalizationSnapshot)();
	}

	const FSourceDocument* FSourceMetadataSnapshot::FindDocument(const std::string& Id) const
	{
		return (this->*Gui::GetNativeScriptServices().FindDocument)(Id);
	}

	bool FSourceMetadataSnapshot::MatchesAnnotationName(const FDeclarationAnnotation& Annotation,
	    std::string_view Name, bool AllowOptionalAt) const
	{
		return (this->*Gui::GetNativeScriptServices().MatchesAnnotationName)(Annotation, Name, AllowOptionalAt);
	}

	bool FModuleEnvironment::ReadResource(const FResourceRequest& Request, const std::string& From,
	    const FResourceWork& Work, FResourceData& Data, std::string& Error) const
	{
		return (this->*Gui::GetNativeScriptServices().ReadModuleResource)(Request, From, Work, Data, Error);
	}

	std::string ResolveBackendSelection(std::string_view Service, std::string_view Requested,
	    const std::map<std::string, std::string>& Selected)
	{
		return Gui::GetNativeScriptServices().ResolveBackend(Service, Requested, Selected);
	}

	FBackendSelectionResult SelectServiceBackend(std::string_view Service, std::string_view Selection,
	    std::vector<std::string> Candidates, const std::function<bool(std::string_view, std::string&)>& TryCandidate,
	    const std::function<void()>& CheckCancelled)
	{
		return Gui::GetNativeScriptServices().SelectBackend(Service, Selection, std::move(Candidates), TryCandidate,
		    CheckCancelled);
	}

	const FNativeServiceProviderDesc* FindNativeServiceProvider(const std::vector<FNativeServiceProviderDesc>& Providers,
	    std::string_view Service, std::string_view Backend, std::string_view Contract, std::string_view Version,
	    std::string& Error)
	{
		return Gui::GetNativeScriptServices().FindServiceProvider(Providers, Service, Backend, Contract, Version, Error);
	}

	std::shared_ptr<FNativeServiceInstance> CreateNativeService(const FNativeServiceProviderDesc& Provider,
	    const FNativeServiceCreateContext& Context, std::string& Error)
	{
		return Gui::GetNativeScriptServices().CreateService(Provider, Context, Error);
	}

	std::shared_ptr<FNativeServiceInstance> CreateNativeService(const std::vector<FNativeServiceProviderDesc>& Providers,
	    std::string_view Service, std::string_view Backend, std::string_view Contract, std::string_view Version,
	    const FNativeServiceCreateContext& Context, std::string& Error, FBackendSelectionResult* Selection)
	{
		return Gui::GetNativeScriptServices().SelectService(Providers, Service, Backend, Contract, Version, Context,
		    Error, Selection);
	}
}
