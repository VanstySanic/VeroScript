// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include "NetworkBindingSupport.h"
#include "VeroScriptWebSocketBackend.h"

namespace VeroScript::NetworkBinding
{
	inline WebSocket::FOptions WebSocketBackend(FState& S, const FNativeCallContext& C, WebSocket::FOptions Options, bool Server, std::string& Error)
	{
		Options.Service = BackendService<WebSocket::Backend::IService>(S, C,
		    Server ? WebSocket::Backend::ServerServiceId : WebSocket::Backend::ClientServiceId,
		    Options.BackendId, WebSocket::Backend::ContractId, Error, "0.1.1", &Options.BackendId);
		if (!Options.Service)
		{
			throw std::runtime_error(Error);
		}
		return Options;
	}
	bool RegisterWebSocketTls(FState& S, FHostTypeId Api, std::string& Error);
	bool RegisterWebSocketReconnect(FState&, FHostTypeId, std::string&);
	bool RegisterWebSocketCompression(FState&, FHostTypeId, FHostTypeId, FHostTypeId, std::string&);
	bool RegisterWebSocketOptions(
	    FState& S, FHostTypeId Api, FHostTypeId Connection, FHostTypeId Operation, std::string& Error);
} // namespace VeroScript::NetworkBinding
