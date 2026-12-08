// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptMobileP2P.h"
#include "VeroScriptDataChannelModule.h"
#include "VeroScriptInteropInternal.h"
#include "VeroScriptInteropModuleEnvironment.h"
#include "VeroScriptNativeExtensionLoader.h"
#include "VeroScriptNetworkModule.h"
#include "VeroScriptP2PModule.h"

#include <stdexcept>
#include <utility>

namespace VeroScript::Mobile::Detail
{
	static std::shared_ptr<const FModuleEnvironment> CreateP2PEnvironment()
	{
		struct FModule
		{
			const char* Id;
			FNativeExtensionQuery Query;
			const char* Identity;
		};
		const FModule Modules[] = {
		    {"network", Network::QueryModule, Network::GetImplementationIdentity()},
		    {"p2p", P2P::QueryModule, P2P::GetImplementationIdentity()},
		    {"datachannel", DataChannel::QueryModule, DataChannel::GetImplementationIdentity()}};

		FNativeExtensionRegistry Registry;
		std::string Error;
		for (const auto& Module : Modules)
		{
			FNativeExtensionLoadOptions Load;
			Load.ContentIdentity = Module.Identity;
			auto Extension = QueryNativeExtension(Module.Query, {}, Error, std::move(Load));
			FNativeExtensionRegistrationOptions Registration;
			Registration.Origin.ProviderId = Module.Id;
			if (!Extension || !Registry.Add(std::move(Extension), Registration, Error))
			{
				throw std::runtime_error(std::string("cannot register mobile P2P module ") + Module.Id + ": " + Error);
			}
		}

		FModuleEnvironmentDesc Description;
		Description.EntryOwnerId = "app";
		Description.Scopes = {{"app", {"network", "p2p", "datachannel"}}, {"network", {}},
		    {"p2p", {"network"}}, {"datachannel", {"network", "p2p"}}};
		// The adapters supply absolute physical or virtual labels for app sources.
		Description.SourceRoots = {{"/", Description.EntryOwnerId}};
		Description.Bindings = Registry.GetBindings();
		Description.Owners = Registry.GetOwners();
		Description.AvailableDependencies = Registry.GetDependencies();
		Description.ServiceProviders = Registry.GetProviders();

		const auto Environment = FModuleEnvironment::Create(std::move(Description), Error);
		if (!Environment)
		{
			throw std::runtime_error("cannot create mobile P2P module environment: " + Error);
		}
		return Environment;
	}

	extern "C" vs_interop_status VS_INTEROP_CALL vs_mobile_apply_p2p_config(
	    vs_interop_session* Session, const vs_interop_config* Config) noexcept
	{
		if (!Session || !Session->State || !Config || Config->struct_size < sizeof(vs_interop_config))
		{
			return VS_INTEROP_STATUS_INVALID_ARGUMENT;
		}
		const auto State = Session->State;
		if (const auto Status = Interop::RequireOwnerThread(*State); Status != VS_INTEROP_STATUS_OK)
		{
			return Status;
		}
		if (const auto Status = Interop::RequireIdleSession(*State, "ApplyMobileP2PConfig"); Status != VS_INTEROP_STATUS_OK)
		{
			return Status;
		}
		try
		{
			const auto Environment = CreateP2PEnvironment();
			vs_interop_module_environment* Handle = nullptr;
			const auto Status = Interop::CreateModuleEnvironment(Environment, &Handle);
			if (Status != VS_INTEROP_STATUS_OK)
			{
				Interop::SetError(*State, "cannot allocate mobile P2P module environment");
				return Status;
			}
			const std::unique_ptr<vs_interop_module_environment, decltype(&vs_interop_module_environment_release)>
			    Owner(Handle, &vs_interop_module_environment_release);
			return vs_interop_session_apply_config_with_environment(Session, Config, Owner.get());
		}
		catch (...)
		{
			return Interop::TranslateException(State.get());
		}
	}
}
