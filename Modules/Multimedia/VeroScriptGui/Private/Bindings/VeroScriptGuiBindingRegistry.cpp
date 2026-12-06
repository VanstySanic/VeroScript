// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptGuiScriptInternal.h"
#include "VeroScriptFontBindings.h"
#include "VeroScriptImageBindings.h"
#include "VeroScriptGuiTools.h"

namespace VeroScript::Gui
{
	namespace ScriptBindings
	{
		namespace
		{
			class FRegistryTarget final : public IBindingTarget
			{
			public:
				explicit FRegistryTarget(FHostBindingRegistry& Registry) : Registry(Registry) {}

				bool RegisterType(FHostTypeDesc Type, FHostTypeId& Id, std::string& Error) override
				{
					return Registry.RegisterType(std::move(Type.Name), Type.Kind, Id, Error) &&
						(!Type.bScopedEnum || Registry.SetEnumScoped(Id, true, Error));
				}

				bool RegisterTypeProtocol(FHostTypeId Id, const FHostTypeDesc& Type, std::string& Error) override
				{
					if ((Type.bInheritable && !Registry.SetTypeInheritable(Id, true, Error)) ||
						(Type.CloneCallback && !Registry.RegisterTypeClone(Id, Type.CloneCallback, Type.CloneUserData, Error)) ||
						(Type.EqualsCallback && !Registry.RegisterTypeEquals(Id, Type.EqualsCallback, Type.EqualsUserData, Error)) ||
						(Type.SubclassFactory && !Registry.RegisterTypeSubclassFactory(Id, Type.SubclassFactory, Type.SubclassFactoryUserData, Error)))
					{
						return false;
					}
					for (const auto& Lifetime : Type.CallbackLifetimes)
					{
						Registry.RetainNativeCallback(Lifetime.first, Lifetime.second);
					}
					return true;
				}

				bool RegisterMember(FHostTypeId Id, FHostMemberDesc Member, std::string& Error) override
				{
					return Registry.RegisterMember(Id, std::move(Member), Error);
				}

			private:
				FHostBindingRegistry& Registry;
			};
		} // namespace

		bool RegisterBindings(FHostBindingRegistry& Registry, const std::shared_ptr<FBridge>& Bridge, std::string& Error)
		{
			Bridge->ReadStaticRoot = [](const FValueRoot& Root) noexcept { return Root.Read(); };
			FRegistryTarget Target(Registry);
			return RegisterBindings(Target, Bridge, Error);
		}
	} // namespace ScriptBindings

	using namespace ScriptBindings;

	bool RegisterScriptBindings(FHostBindingRegistry &Registry, std::string &Error)
	{
		return RegisterScriptBindings(Registry, {}, Error);
	}

	bool RegisterScriptBindings(FHostBindingRegistry &Registry, FScriptServices Services, std::string &Error)
	{
		auto Candidate = Registry;
		auto Images = Services.Application.Image;
		auto Fonts = Services.Application.Font;
		if (Services.ResolveApplicationFactories)
		{
			const auto Resolve = Services.ResolveApplicationFactories;
			const auto Base = Services.Application;
			Images = [Resolve, Base](const std::string &Backend, std::string &Failure) -> std::shared_ptr<Image::IService>
			{
				auto Current = Base;
				if (!Resolve(Current, Failure)) return {};
				if (Current.Image) return Current.Image(Backend, Failure);
				Failure = "gui.provider_unavailable: image/" + Backend;
				return {};
			};
			Fonts = [Resolve, Base](const std::string &Backend, std::string &Failure) -> std::shared_ptr<Font::IService>
			{
				auto Current = Base;
				if (!Resolve(Current, Failure)) return {};
				if (Current.Font) return Current.Font(Backend, Failure);
				Failure = "gui.provider_unavailable: font/" + Backend;
				return {};
			};
		}
		if ((!Candidate.FindType("VS.Image.Bitmap") &&
		        !Image::RegisterScriptBindings(Candidate, std::move(Images), Error, Services.ReadResource)) ||
		    (!Candidate.FindType("VS.Font.Face") &&
		        !Font::RegisterScriptBindings(Candidate, std::move(Fonts), Error, Services.ReadResource)))
		{
			return false;
		}
		auto Bridge = std::make_shared<FBridge>();
		Bridge->Services = std::move(Services);
		if (Bridge->Services.Invoke && !Bridge->Services.IsCurrentProgram)
		{
			Error = "gui.program_identity_bridge_required";
			return false;
		}
		if (!RegisterBindings(Candidate, Bridge, Error))
		{
			return false;
		}
		Registry = std::move(Candidate);
		return true;
	}

	bool RegisterGuiArtifactBindings(FHostBindingRegistry& Registry, const FPackageData& Package,
									 FScriptServices Services, std::string& Error)
	{
		return ConfigureGuiArtifactServices(Package, Services, Error) &&
			   RegisterScriptBindings(Registry, std::move(Services), Error);
	}
} // namespace VeroScript::Gui
