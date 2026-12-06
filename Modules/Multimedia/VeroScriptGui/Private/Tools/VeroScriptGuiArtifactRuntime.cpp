// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptGuiArtifact.h"
#include "VeroScriptGuiArtifactManifest.h"
#include "VeroScriptPath.h"
#include "VeroScriptResources.h"
#if defined(VEROSCRIPT_WITH_APPLICATION)
#include "VeroScriptApplication.h"
#include <algorithm>
#endif

namespace VeroScript::Gui
{
	using Artifact::FManifest;
	using Artifact::ManifestKey;

	namespace
	{
#if defined(VEROSCRIPT_WITH_APPLICATION)
		class FGuiApplicationPreparation final : public Application::IApplicationPackagePreparation
		{
		public:
			bool Prepare(const FPackageData& Package, std::string& Error) override
			{
				if (Services)
				{
					Error = "gui.artifact.already_prepared";
					return false;
				}
				FScriptServices Next;
				if (!ConfigureGuiArtifactServices(Package, Next, Error))
				{
					return false;
				}
				Services = std::move(Next);
				return true;
			}

			std::optional<FScriptServices> Services;
		};

		FNativeServiceProviderDesc DescribeGuiApplicationPreparation()
		{
			FNativeServiceProviderDesc Preparation;
			Preparation.ServiceId = Application::ApplicationPreparationServiceId;
			Preparation.BackendId = "gui";
			Preparation.ContractId = Application::ApplicationPreparationContractId;
			Preparation.ContractVersion = Application::ApplicationPreparationContractVersion;
			Preparation.Create = [](const FNativeServiceCreateContext&, void*, std::string&) -> void*
			{
				return static_cast<Application::IApplicationPackagePreparation*>(new FGuiApplicationPreparation());
			};
			Preparation.Destroy = [](void* Handle, void*)
			{
				delete static_cast<Application::IApplicationPackagePreparation*>(Handle);
			};
			return Preparation;
		}
#endif

		bool Decode(const std::vector<std::uint8_t>& Bytes, FManifest& Manifest)
		{
			if (Bytes.size() > 16 * 1024 * 1024)
			{
				return false;
			}
			std::size_t Offset = 0;
			const auto Read = [&](std::string& Text)
			{
				if (Bytes.size() - Offset < 4)
				{
					return false;
				}
				std::uint32_t Length = 0;
				for (unsigned I = 0; I < 4; ++I)
				{
					Length |= std::uint32_t(Bytes[Offset++]) << (I * 8);
				}
				if (Length > Bytes.size() - Offset)
				{
					return false;
				}
				Text.assign(reinterpret_cast<const char*>(Bytes.data() + Offset), Length);
				Offset += Length;
				return true;
			};
			std::string Kind, Key, Value;
			if (!Read(Kind) || Kind != Artifact::ManifestFormat || !Read(Manifest.Scope) || Manifest.Scope.empty())
			{
				return false;
			}
			while (Offset < Bytes.size())
			{
				if (!Read(Kind) || !Read(Key) || Key.empty())
				{
					return false;
				}
				if (Kind == "resource")
				{
					if (!Manifest.Resources.insert(Key).second)
					{
						return false;
					}
				}
				else if (Kind == "asset")
				{
					if (!Read(Value) || Value.empty() || !Manifest.Assets.emplace(Key, Value).second)
					{
						return false;
					}
				}
				else if (Kind == "module" || Kind == "framework")
				{
					if (!Read(Value) || !Manifest.Modules.emplace(Key, Artifact::FModuleBase{Value, Kind == "framework"}).second)
					{
						return false;
					}
				}
				else
				{
					return false;
				}
			}
			return true;
		}
	} // namespace

	bool ConfigureGuiArtifactServices(const FPackageData& Package, FScriptServices& Services, std::string& Error)
	{
		Error.clear();
		const auto Contract = Package.HostMetadata.find(GuiArtifactContractKey);
		const std::string Expected = std::string(ContractId) + ":" + ContractVersion;
		if (Contract == Package.HostMetadata.end() ||
			std::string(Contract->second.begin(), Contract->second.end()) != Expected)
		{
			Error = "gui.artifact.incompatible_contract";
			return false;
		}
		const auto Found = Package.HostMetadata.find(ManifestKey);
		auto Manifest = std::make_shared<FManifest>();
		if (Found == Package.HostMetadata.end() || !Decode(Found->second, *Manifest))
		{
			Error = "gui.artifact.invalid_resource_manifest";
			return false;
		}
		auto Assets = std::make_shared<std::map<std::string, std::vector<std::uint8_t>>>();
		for (const auto& Asset : Manifest->Assets)
		{
			const auto Entry = Package.HostMetadata.find(std::string("veroscript.gui.asset.") + Asset.second);
			if (!Manifest->Resources.count(Asset.first) || Entry == Package.HostMetadata.end() ||
				Entry->second.empty() || Entry->second.size() > 64 * 1024 * 1024)
			{
				Error = "gui.artifact.invalid_asset";
				return false;
			}
			Assets->emplace(std::string(GuiBakedMarker) + Manifest->Scope + '/' + Asset.first, Entry->second);
		}
		auto PreviousReader = std::move(Services.ReadResource);
		Services.ReadResource = [Assets, PreviousReader](const auto& Identity, auto& Bytes, auto& Failure)
		{
			const auto Found = Assets->find(Identity);
			if (Found != Assets->end())
			{
				Bytes = Found->second;
				Failure.clear();
				return true;
			}
			if (PreviousReader)
			{
				return PreviousReader(Identity, Bytes, Failure);
			}
			Failure = "gui.artifact.asset_not_baked: " + Identity;
			return false;
		};
		auto PreviousFramework = std::move(Services.IsFrameworkModule);
		Services.IsFrameworkModule = [Manifest, PreviousFramework](const auto& Module)
		{
			const auto Found = Manifest->Modules.find(Module);
			return (Found != Manifest->Modules.end() && Found->second.bFramework) ||
				   (PreviousFramework && PreviousFramework(Module));
		};
		auto PreviousResolver = std::move(Services.ResolveResourceReference);
		Services.ResolveResourceReference =
			[Manifest, PreviousResolver](const auto& Requester, const auto& Reference, auto& Identity, auto& Failure)
		{
			Failure.clear();
			Identity.clear();
			if (IsResourceDependencyId(Reference) || Reference.rfind(GuiBakedMarker, 0) == 0 ||
				(Reference.find(':') != std::string::npos && Reference.find(':') != 1))
			{
				Identity = Reference;
				return true;
			}
			std::string Base;
			const auto Prefix = Manifest->Scope + '/';
			if (Requester.rfind(Prefix, 0) == 0)
			{
				Base = Requester.substr(Prefix.size());
			}
			const auto Found = Manifest->Modules.find(Requester);
			if (Found != Manifest->Modules.end() && !Found->second.bFramework)
			{
				Base = Found->second.Path;
			}
			if (!Base.empty())
			{
				const auto Path = PathUtil::FromUtf8(Reference);
				const auto Relative =
					PathUtil::ToUtf8((PathUtil::FromUtf8(Base).parent_path() / Path).lexically_normal());
				if (!Path.is_absolute() && Manifest->Resources.count(Relative))
				{
					Identity = std::string(GuiBakedMarker) + Manifest->Scope + '/' + Relative;
					return true;
				}
			}
			if (PreviousResolver)
			{
				return PreviousResolver(Requester, Reference, Identity, Failure);
			}
			Failure = "gui.artifact.resource_not_baked: " + Reference;
			return false;
		};
		return true;
	}

#if defined(VEROSCRIPT_WITH_APPLICATION)
	bool RegisterGuiApplicationPreparation(INativeExtensionHost& Host, std::string& Error)
	{
		return Host.RegisterProvider(DescribeGuiApplicationPreparation(), Error);
	}

#if !defined(VEROSCRIPT_GUI_NATIVE_ADAPTER)
	bool ConfigureGuiApplicationPreparation(Application::FApplicationServices& Services, std::string& Error)
	{
		auto Description = Services.Environment ? Services.Environment->GetDescription() : FModuleEnvironmentDesc{};
		if (!Services.Environment)
		{
			Description.EntryOwnerId = "gui-sdk";
			Description.Scopes.push_back({Description.EntryOwnerId, {}});
		}
		const auto Found = std::any_of(Description.ServiceProviders.begin(), Description.ServiceProviders.end(), [](const auto& Provider)
		{
			return Provider.ServiceId == Application::ApplicationPreparationServiceId && Provider.BackendId == "gui";
		});
		Error.clear();
		if (Found) return true;
		auto Provider = DescribeGuiApplicationPreparation();
		Provider.Owner = std::make_shared<int>(0);
		Description.ServiceProviders.push_back(std::move(Provider));
		auto Environment = FModuleEnvironment::Create(std::move(Description), Error);
		if (!Environment) return false;
		Services.Environment = std::move(Environment);
		return true;
	}
#endif

	const FScriptServices* GetPreparedGuiArtifactServices(const Application::IApplicationPackagePreparation& Prepared) noexcept
	{
		const auto* Gui = dynamic_cast<const FGuiApplicationPreparation*>(&Prepared);
		return Gui && Gui->Services ? &*Gui->Services : nullptr;
	}
#endif

} // namespace VeroScript::Gui
