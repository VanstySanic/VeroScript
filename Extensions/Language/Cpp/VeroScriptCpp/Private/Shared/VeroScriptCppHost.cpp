// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptCppHost.h"
#include "VeroScriptSession.h"
#include "VeroScriptBytecodeVmAssembly.h"
#include <iterator>

namespace VeroScript
{
	namespace
	{
		class FCppHostSession final : public ICppHostSession
		{
		public:
			//~ Begin ICppHostSession Interface
			void Release() noexcept override
			{
				delete this;
			}

			bool Configure(const FEngineConfig& Config, std::string& Error) override
			{
				auto Effective = Config;
				BytecodeVm::Configure(Effective);
				return Session.ApplyConfig(Effective, &Error);
			}

			FRunResult LoadSource(const std::string_view Source, const std::string_view FileLabel) override
			{
				return Session.LoadSource(Source, FileLabel);
			}

			FRunResult Run(const ERunMode Mode) override
			{
				return Session.Run(Mode);
			}

			FRunResult CallFunction(const std::string_view Name, const std::vector<FValue>& Arguments,
			    FValue* ReturnValue) override
			{
				return Session.CallFunction(Name, Arguments, ReturnValue);
			}

			std::shared_ptr<const FModuleEnvironment> CreateEnvironment(FModuleEnvironmentDesc Desc,
			    const std::vector<FCppHostExtension>& Extensions, std::string& Error) const override
			{
				if (Extensions.empty()) return FModuleEnvironment::Create(std::move(Desc), Error);

				const auto* Base = dynamic_cast<const FHostBindingRegistry*>(Desc.Bindings.get());
				if (Desc.Bindings && !Base)
				{
					Error = "native extension registration requires a host binding registry";
					return {};
				}
				FNativeExtensionRegistry Registry(Base, Desc.CompileProcessing.Registry.get());
				for (const auto& Extension : Extensions)
				{
					auto Library = LoadNativeExtension(Extension.Path, Error, Extension.Load);
					if (!Library || !Registry.Add(std::move(Library), Extension.Registration, Error)) return {};
				}
				if (!MergeExternalDependencies(Desc.AvailableDependencies, Registry.GetDependencies(), Error)) return {};
				Desc.Bindings = Registry.GetBindings();
				Desc.CompileProcessing.Registry = Registry.GetProcessors();
				auto Providers = Registry.GetProviders();
				auto Owners = Registry.GetOwners();
				Desc.ServiceProviders.insert(Desc.ServiceProviders.end(), std::make_move_iterator(Providers.begin()),
				    std::make_move_iterator(Providers.end()));
				Desc.Owners.insert(Desc.Owners.end(), std::make_move_iterator(Owners.begin()),
				    std::make_move_iterator(Owners.end()));
				return FModuleEnvironment::Create(std::move(Desc), Error);
			}

			std::shared_ptr<FNativeServiceInstance> CreateService(const FNativeServiceCreateContext& Context,
			    const std::string_view Service, const std::string_view Backend, const std::string_view Contract,
			    const std::string_view Version, std::string& Error) const override
			{
				if (!Context.Environment)
				{
					Error = "native service creation requires a module environment";
					return {};
				}
				return CreateNativeService(Context.Environment->GetDescription().ServiceProviders,
				    Service, Backend, Contract, Version, Context, Error);
			}
			//~ End ICppHostSession Interface

			explicit FCppHostSession(IEngineHost& Host)
			    : Session(Host)
			{
			}

		private:
			VeroScriptSession Session;
		};
	}

	extern "C" ICppHostSession* VEROSCRIPT_EXTENSION_CALL
	    veroscript_cpp_host_create_session(const char* Abi, IEngineHost* Host) noexcept
	{
		try
		{
			if (Abi && Host && BuildCppHostAbi() == Abi)
			{
				return new FCppHostSession(*Host);
			}
		}
		catch (...)
		{
		}
		return nullptr;
	}
}
