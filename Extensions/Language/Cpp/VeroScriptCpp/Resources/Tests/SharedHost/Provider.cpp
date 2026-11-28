// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptNativeExtension.h"
#include <algorithm>
#include <cstring>

using namespace VeroScript;

namespace
{
	bool Answer(const FNativeCallContext&, FValue& Result, std::string&)
	{
		Result = std::int32_t{42};
		return true;
	}

	void* VEROSCRIPT_EXTENSION_CALL Create(const void* Host, char* Buffer, const std::uint32_t Capacity)
	{
		auto& Registrar = *const_cast<INativeExtensionHost*>(static_cast<const INativeExtensionHost*>(Host));
		FHostFunctionDesc Function;
		Function.Name = "shared_answer";
		Function.ReturnType = ENativeType::Int;
		FNativeServiceProviderDesc Service;
		Service.ServiceId = "test";
		Service.BackendId = "shared";
		Service.ContractId = "test.value";
		Service.ContractVersion = "0.1.2";
		Service.Create = [](const FNativeServiceCreateContext&, void*, std::string&) -> void*
		{
			return new int(42);
		};
		Service.Destroy = [](void* Value, void*)
		{
			delete static_cast<int*>(Value);
		};
		std::string Error;
		if (Registrar.RegisterFunction(std::move(Function), Answer, nullptr, Error) &&
		    Registrar.RegisterProvider(std::move(Service), Error))
		{
			return new int(0);
		}
		if (Buffer && Capacity)
		{
			const auto Length = std::min<std::size_t>(Error.size(), Capacity - 1);
			std::memcpy(Buffer, Error.data(), Length);
			Buffer[Length] = 0;
		}
		return nullptr;
	}

	void VEROSCRIPT_EXTENSION_CALL Destroy(void* Registration)
	{
		delete static_cast<int*>(Registration);
	}
}

extern "C" VEROSCRIPT_EXTENSION_EXPORT std::uint32_t VEROSCRIPT_EXTENSION_CALL veroscript_extension_query(
    const std::uint32_t Version, const std::uint32_t Size, void* Output)
{
	if (Version != NativeExtensionApiVersion || Size != sizeof(FNativeExtensionDescriptor) || !Output) return 0;
	FNativeExtensionDescriptor Desc;
	const auto Abi = BuildNativeExtensionAbi();
	if (Abi.size() >= sizeof(Desc.Abi)) return 0;
	std::memcpy(Desc.Abi, Abi.c_str(), Abi.size() + 1);
	std::memcpy(Desc.CoreBuild, VEROSCRIPT_CORE_IMPLEMENTATION_ID, sizeof(VEROSCRIPT_CORE_IMPLEMENTATION_ID));
	const auto* Platform = GetHostPlatformInfo().Platform;
	std::memcpy(Desc.Platform, Platform, std::strlen(Platform) + 1);
	std::memcpy(Desc.Id, "cpp-shared-test", sizeof("cpp-shared-test"));
	std::memcpy(Desc.Version, "0.1.2", sizeof("0.1.2"));
	Desc.Roles = NativeExtensionRole(ENativeExtensionRole::Bindings) | NativeExtensionRole(ENativeExtensionRole::Provider);
	Desc.Create = Create;
	Desc.Destroy = Destroy;
	std::memcpy(Output, &Desc, sizeof(Desc));
	return Version;
}
