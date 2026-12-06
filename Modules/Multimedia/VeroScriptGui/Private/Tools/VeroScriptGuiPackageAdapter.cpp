// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptGuiPackageAdapter.h"
#include "VeroScriptGuiArtifact.h"
#include "VeroScriptGuiNativeCore.h"
#include "VeroScriptGuiPackageCommands.h"
#include "Bindings/VeroScriptGuiScriptInternal.h"
#include "Compilation/VeroScriptGuiCompilerRegistration.h"
#include "VeroScriptFontBindings.h"
#include "VeroScriptImageBindings.h"
#include "VeroScriptPackageCommandLine.h"
#include "json/json.hpp"

namespace VeroScript::Gui
{
	namespace
	{
		struct FRegistration
		{
			explicit FRegistration(std::string Framework) : Commands(std::move(Framework)) {}
			std::shared_ptr<ScriptBindings::FBridge> Bridge = std::make_shared<ScriptBindings::FBridge>();
			FGuiPackageCommands Commands;
		};

		bool ResolveFramework(const INativeExtensionHost& Host, std::string& Framework, std::string& Error)
		{
			const auto& Configuration = Host.GetConfiguration();
			const auto Context = Configuration.find("veroscript.package");
			// The package builder registers the same library to extract its catalog,
			// before the archive has an installed resource environment.
			if (Context == Configuration.end()) return true;
			const auto Package = nlohmann::json::parse(Context->second);
			FResourceRequest Request{Package.at("resourceProviderId").get<std::string>(),
			    Package.at("moduleId").get<std::string>(), "scripts", "VeroScriptGui.vs"};
			FResourceData Source;
			if (!Host.ReadResource(Request, {}, Source, Error) || !Source.bExists || Source.PhysicalPath.empty())
			{
				if (Error.empty()) Error = "gui.framework_resource_missing: " + Request.Path;
				return false;
			}
			Framework = std::move(Source.PhysicalPath);
			return true;
		}

		template <class Service>
		std::shared_ptr<Service> ResolveService(const IScriptCallInvoker* Invoker, std::string_view Role,
		    std::string_view Backend, std::string_view Contract, std::string_view Version, std::string& Error)
		{
			const auto* Environment = Invoker ? Invoker->GetNativeServiceEnvironment() : nullptr;
			if (!Environment)
			{
				Error = "gui.provider_environment_required";
				return {};
			}
			std::string Choice;
			FBackendSelectionResult Selection;
			auto Instance = Environment->ResolveSharedNativeService(Role, Backend, Contract, Version,
			    Choice, Selection, Error);
			if (!Instance) return {};
			auto* Provider = static_cast<Service*>(Instance->Get());
			return std::shared_ptr<Service>(std::move(Instance), Provider);
		}
	}

	void* CreatePackageAdapter(INativeExtensionHost& Host, std::string& Error)
	{
		std::string Framework;
		if (!InitializeNativeScriptServices(Host, Error) || !ResolveFramework(Host, Framework, Error)) return nullptr;
		auto Registration = std::make_unique<FRegistration>(Framework);
		const auto Bridge = Registration->Bridge;
		if (!Framework.empty())
		{
			const auto Root = PathUtil::FromUtf8(Framework).parent_path() / "Gui";
			Bridge->Services.IsFrameworkModule = [Framework, Root](const std::string& Source)
			{
				return PathUtil::Equal(Framework, Source) || PathUtil::FromUtf8(Source).parent_path() == Root;
			};
		}
		const auto Read = [Bridge](const IScriptCallInvoker* Invoker, const std::string& Source,
		                      std::vector<std::uint8_t>& Bytes, std::string& Failure)
		{
			const auto Services = ScriptBindings::ActiveScriptServices(*Bridge, Invoker);
			return Services.ReadResource ? Services.ReadResource(Source, Bytes, Failure) :
			    ReadGuiResourceFile(Source, Bytes, Failure);
		};
		if (!Image::RegisterScriptBindings(Host, [](const auto* Invoker, const auto& Backend, auto& Failure)
		{
			return ResolveService<Image::IService>(Invoker, Image::ServiceId, Backend,
			    Image::ContractId, Image::ContractVersion, Failure);
		}, Error, Read) ||
		    !Font::RegisterScriptBindings(Host, [](const auto* Invoker, const auto& Backend, auto& Failure)
		{
			return ResolveService<Font::IService>(Invoker, Font::ServiceId, Backend,
			    Font::ContractId, Font::ContractVersion, Failure);
		}, Error, Read) ||
		    !ScriptBindings::RegisterBindings(Host, Bridge, Error) ||
		    !RegisterGuiCompiler(Host, {}, Error, Framework) ||
		    !RegisterGuiApplicationPreparation(Host, Error))
		{
			return nullptr;
		}

		auto Deferred = std::dynamic_pointer_cast<const Packages::IDeferredCommandLineExtensionService>(
		    Host.GetService(Packages::DeferredCommandLineServiceId, Packages::DeferredCommandLineServiceVersion, Error));
		if (Deferred && !Deferred->Register([](const auto& Cli, void* State, std::string& Failure)
		{
			return static_cast<FRegistration*>(State)->Commands.Register(Cli, Failure);
		}, Registration.get(), Error))
		{
			return nullptr;
		}
		Error.clear();
		return Registration.release();
	}

	void DestroyPackageAdapter(void* State)
	{
		delete static_cast<FRegistration*>(State);
	}
}
