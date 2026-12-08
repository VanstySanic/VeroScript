// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

// Included in the owning extension registration namespace.

bool Register(FState& S, std::string& Error)
{
	using T = ENativeType;
	FHostTypeId Api, Connection, Server, Op;
	if (!Type(S, "VS::WebSocket", Api, Error) || !Type(S, "VS::WebSocket::connection", Connection, Error) ||
		!Type(S, "VS::WebSocket::server", Server, Error) || !Type(S, "VS::WebSocket::operation", Op, Error) ||
		!OperationMembers(S, Op, Error, "VS::WebSocket::operation") || !RegisterWebSocketTls(S, Api, Error) ||
		!RegisterWebSocketOptions(S, Api, Connection, Op, Error) || !RegisterWebSocketReconnect(S, Api, Error))
	{
		return false;
	}
	if (!Member(
			S,
			Api,
			"connect",
			T::HostObject,
			{T::HostObject, T::String, T::Int64},
			[&S](const auto& C, auto& O, auto& E)
			{
				FOptions Opt;
				Opt.Operation = Options(Integer(C, 2));
				return Start(
					S,
					"VS::WebSocket::operation",
					ContextArg(C),
					[&](auto& Context)
					{
						return FConnection::Connect(Context, String(C, 1), WebSocketBackend(S, C, std::move(Opt), false, E));
					},
					O,
					E);
			},
			Error,
			"VS::WebSocket::operation",
			{"VS::Network::context", "", ""},
			true) ||
		!Member(
			S,
			Api,
			"listen",
			T::HostObject,
			{T::HostObject, T::String, T::Int64},
			[&S](const auto& C, auto& O, auto& E)
			{
				auto Owner = ContextArg(C);
				if (!Lease(S, Owner, E))
				{
					return false;
				}
				Network::FError Failure;
				auto Value = FServer::Listen(Context(Owner), String(C, 1), Port(Integer(C, 2)), Failure, WebSocketBackend(S, C, {}, true, E));
				if (!Value)
				{
					E = Failure.Message;
					return false;
				}
				return Make(S, "VS::WebSocket::server", FHandle<FServer>{Owner, Value}, O, E);
			},
			Error,
			"VS::WebSocket::server",
			{"VS::Network::context", "", ""},
			true))
	{
		return false;
	}
	if (!Member(
			S,
			Op,
			"connection",
			T::HostObject,
			{},
			[&S](const auto& C, auto& O, auto& E)
			{
				auto& V = This<FOperationValue>(C);
				return Make(S,
					"VS::WebSocket::connection",
					FHandle<FConnection>{V.Context, *Result<std::shared_ptr<FConnection>>(V)},
					O,
					E);
			},
			Error,
			"VS::WebSocket::connection") ||
		!Member(
			S,
			Op,
			"data",
			T::String,
			{},
			[](const auto& C, auto& O, auto&)
			{
				O = BytesText(Result<FMessage>(This<FOperationValue>(C))->Bytes);
				return true;
			},
			Error) ||
		!Member(
			S,
			Op,
			"is_text",
			T::Bool,
			{},
			[](const auto& C, auto& O, auto&)
			{
				O = Result<FMessage>(This<FOperationValue>(C))->bText;
				return true;
			},
			Error) ||
		!Member(
			S,
			Op,
			"clean",
			T::Bool,
			{},
			[](const auto& C, auto& O, auto&)
			{
				O = Result<FCloseInfo>(This<FOperationValue>(C))->bClean;
				return true;
			},
			Error) ||
		!Member(
			S,
			Op,
			"close_code",
			T::Int64,
			{},
			[](const auto& C, auto& O, auto&)
			{
				O = static_cast<std::int64_t>(Result<FCloseInfo>(This<FOperationValue>(C))->Code);
				return true;
			},
			Error))
	{
		return false;
	}
	for (const bool bText : {false, true})
	{
		if (!Member(
				S,
				Connection,
				bText ? "send_text" : "send_binary",
				T::HostObject,
				{T::String, T::Int64},
				[&S, bText](const auto& C, auto& O, auto& E)
				{
					auto& V = This<FHandle<FConnection>>(C);
					return Start(
						S,
						"VS::WebSocket::operation",
						V.Context,
						[&](auto&)
						{
							return V.Value->Send({Bytes(String(C, 0)), bText}, Options(Integer(C, 1)));
						},
						O,
						E);
				},
				Error,
				"VS::WebSocket::operation",
				{},
				false,
				true))
		{
			return false;
		}
	}
	return Member(
			   S,
			   Connection,
			   "receive",
			   T::HostObject,
			   {T::Int64},
			   [&S](const auto& C, auto& O, auto& E)
			   {
				   auto& V = This<FHandle<FConnection>>(C);
				   return Start(
					   S,
					   "VS::WebSocket::operation",
					   V.Context,
					   [&](auto&)
					   {
						   return V.Value->Receive(Options(Integer(C, 0)));
					   },
					   O,
					   E);
			   },
			   Error,
			   "VS::WebSocket::operation",
			   {},
			   false,
			   true) &&
		   Member(
			   S,
			   Connection,
			   "close",
			   T::HostObject,
			   {T::Int64, T::String, T::Int64},
			   [&S](const auto& C, auto& O, auto& E)
			   {
				   auto& V = This<FHandle<FConnection>>(C);
				   return Start(
					   S,
					   "VS::WebSocket::operation",
					   V.Context,
					   [&](auto&)
					   {
						   return V.Value->Close(Port(Integer(C, 0)), String(C, 1), Options(Integer(C, 2)));
					   },
					   O,
					   E);
			   },
			   Error,
			   "VS::WebSocket::operation",
			   {},
			   false,
			   true) &&
		   Member(
			   S,
			   Connection,
			   "closed",
			   T::Bool,
			   {},
			   [](const auto& C, auto& O, auto&)
			   {
				   O = This<FHandle<FConnection>>(C).Value->CloseInfo().bClosed;
				   return true;
			   },
			   Error) &&
		   Member(
			   S,
			   Server,
			   "port",
			   T::Int64,
			   {},
			   [](const auto& C, auto& O, auto&)
			   {
				   O = static_cast<std::int64_t>(This<FHandle<FServer>>(C).Value->Port());
				   return true;
			   },
			   Error) &&
		   Member(
			   S,
			   Server,
			   "accept",
			   T::HostObject,
			   {T::Int64},
			   [&S](const auto& C, auto& O, auto& E)
			   {
				   auto& V = This<FHandle<FServer>>(C);
				   return Start(
					   S,
					   "VS::WebSocket::operation",
					   V.Context,
					   [&](auto&)
					   {
						   return V.Value->Accept(Options(Integer(C, 0)));
					   },
					   O,
					   E);
			   },
			   Error,
			   "VS::WebSocket::operation",
			   {},
			   false,
			   true) &&
		   Member(
			   S,
			   Server,
			   "close",
			   T::Void,
			   {},
			   [](const auto& C, auto&, auto&)
			   {
				   This<FHandle<FServer>>(C).Value->Close();
				   return true;
			   },
			   Error,
			   "",
			   {},
			   false,
			   true);
}
