// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "VeroScriptNativeExtension.h"
#include <algorithm>

namespace VeroScript::Network
{
	inline constexpr const char* BackendCatalogId = "veroscript.network.backends";
	inline constexpr const char* BackendCatalogVersion = "0.1.1";
	inline bool IsBackendService(std::string_view Service) noexcept
	{
		return Service == "network" || Service == "p2p" || Service == "http-client" || Service == "http-server" ||
			Service == "websocket-client" || Service == "websocket-server";
	}
	inline std::string BackendResolutionError(std::string_view Service, std::string_view Choice,
	    const FBackendSelectionResult& Selection)
	{
		const bool bContractMismatch = Choice != AutomaticBackend &&
		    std::any_of(Selection.Rejected.begin(), Selection.Rejected.end(), [](const auto& Rejected)
		{
			return Rejected.Error.find("contract mismatch") != std::string::npos;
		});
		return std::string(bContractMismatch ? "network.backend_contract_mismatch: " : "network.backend_unavailable: ") +
		    std::string(Service) + '/' + std::string(Choice) + ": " +
		    (Selection.State == EBackendSelectionState::Disabled ? "service is disabled" : Selection.Error);
	}
	// Optional override supplied by the embedding host.
	class IBackendCatalog : public INativeExtensionService
	{
	public:
		bool IsAvailableToProviderModules() const noexcept final
		{
			return false;
		}

		virtual std::shared_ptr<void> Resolve(std::string_view Service, std::string_view Backend,
			std::string_view Contract, std::string_view Version, std::string& Error) const = 0;
	};
} // namespace VeroScript::Network
