// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptDataChannelModule.h"
#include "VeroScriptDataChannel.h"
#include "VeroScriptBackendBuildInfo.h"

#include <algorithm>
#include <cstring>

namespace VeroScript::DataChannel
{
	namespace
	{
		class FProvider final : public P2P::IService
		{
		public:
			std::unique_ptr<P2P::IPeerTransport> Create(const P2P::FPeerOptions& Options) const override
			{
				return Service->Create(Options);
			}

		private:
			std::shared_ptr<const P2P::IService> Service = CreateService();
		};
		void* VEROSCRIPT_EXTENSION_CALL Register(const void* Input, char* Output, std::uint32_t Capacity)
		{
			if (!Input) return nullptr;
			std::string Error;
			FNativeServiceProviderDesc Provider;
			Provider.ServiceId = P2P::ServiceId;
			Provider.BackendId = "datachannel";
			Provider.ContractId = P2P::ContractId;
			Provider.ContractVersion = P2P::ContractVersion;
			Provider.ConfigurationKey = GetImplementationIdentity();
			Provider.Create = [](const FNativeServiceCreateContext& Context, void*, std::string& Failure) -> void*
			{
				if (!Context.Configuration.empty())
				{
					Failure = "DataChannel ICE options are configured on each peer";
					return nullptr;
				}
				return static_cast<P2P::IService*>(new FProvider);
			};
			Provider.Destroy = [](void* Service, void*) { delete static_cast<P2P::IService*>(Service); };
			auto& Host = *const_cast<INativeExtensionHost*>(static_cast<const INativeExtensionHost*>(Input));
			if (Host.RegisterProvider(std::move(Provider), Error)) return new int(0);
			if (Output && Capacity)
			{
				const auto Length = std::min<std::size_t>(Error.size(), Capacity - 1);
				std::memcpy(Output, Error.data(), Length);
				Output[Length] = '\0';
			}
			return nullptr;
		}
		void VEROSCRIPT_EXTENSION_CALL Destroy(void* State)
		{
			delete static_cast<int*>(State);
		}
	}

	const char* GetImplementationIdentity() noexcept { return VEROSCRIPT_BACKEND_IMPLEMENTATION_ID; }

	std::uint32_t VEROSCRIPT_EXTENSION_CALL QueryModule(std::uint32_t Version, std::uint32_t Size, void* Output)
	try
	{
		if (Version != NativeExtensionApiVersion || Size != sizeof(FNativeExtensionDescriptor) || !Output) return 0;
		FNativeExtensionDescriptor Descriptor;
		const auto Abi = BuildNativeExtensionAbi();
		if (Abi.size() >= sizeof(Descriptor.Abi)) return 0;
		const auto Platform = GetHostPlatformInfo().Platform;
		std::memcpy(Descriptor.Abi, Abi.c_str(), Abi.size() + 1);
		std::memcpy(Descriptor.CoreBuild, VEROSCRIPT_CORE_IMPLEMENTATION_ID, sizeof(VEROSCRIPT_CORE_IMPLEMENTATION_ID));
		std::memcpy(Descriptor.Platform, Platform, std::strlen(Platform) + 1);
		std::memcpy(Descriptor.Id, "datachannel", sizeof("datachannel"));
		std::memcpy(Descriptor.Version, VEROSCRIPT_FEATURE_MODULE_VERSION, sizeof(VEROSCRIPT_FEATURE_MODULE_VERSION));
		Descriptor.Roles = NativeExtensionRole(ENativeExtensionRole::Provider);
		Descriptor.Flags = NativeExtensionParallelRegistrations;
		Descriptor.Create = Register;
		Descriptor.Destroy = Destroy;
		std::memcpy(Output, &Descriptor, sizeof(Descriptor));
		return Version;
	}
	catch (...)
	{
		return 0;
	}
}
