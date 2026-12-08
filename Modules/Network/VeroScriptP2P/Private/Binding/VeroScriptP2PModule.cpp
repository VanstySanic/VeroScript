// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptP2PModule.h"
#include "VeroScriptP2P.h"
#include "NetworkModule.h"
#include "VeroScriptNetworkBuildInfo.h"

#include <limits>

namespace VeroScript::P2P
{
	namespace
	{
		using namespace NetworkBinding;
		using T = ENativeType;
		using FPeerHandle = std::shared_ptr<IPeer>;
		using FChannelHandle = std::shared_ptr<IChannel>;
		constexpr char PeerType[] = "VS::P2P::peer";
		constexpr char ChannelType[] = "VS::P2P::channel";
		constexpr char SignalType[] = "VS::P2P::signal";
		constexpr char MessageType[] = "VS::P2P::message";
		constexpr char OptionsType[] = "VS::P2P::peer_options";

		std::optional<std::uint16_t> OptionalLimit(std::int64_t Value)
		{
			if (Value == -1) return {};
			if (Value < 0 || Value > std::numeric_limits<std::uint16_t>::max())
			{
				throw std::invalid_argument("P2P channel limit must be -1 or a nonnegative 16-bit value");
			}
			return static_cast<std::uint16_t>(Value);
		}

		bool RegisterOptions(FState& S, FHostTypeId TypeId, std::string& Error)
		{
			return Member(S, TypeId, "add_ice_server", T::Void, {T::String}, [](const auto& C, auto&, auto&)
			{
				auto& Options = This<FPeerOptions>(C);
				const auto& Url = String(C, 0);
				if (Options.IceServers.size() >= 16 || Url.size() > 2048)
				{
					throw std::length_error("P2P ICE server limit exceeded");
				}
				Options.IceServers.push_back(Url);
				return true;
			}, Error, "", {}, false, true) &&
			    Member(S, TypeId, "set_relay_only", T::Void, {T::Bool}, [](const auto& C, auto&, auto&)
			{
				This<FPeerOptions>(C).bRelayOnly = std::get<bool>(C.Args[0]);
				return true;
			}, Error, "", {}, false, true) &&
			    Member(S, TypeId, "set_timeout_ms", T::Void, {T::Int64}, [](const auto& C, auto&, auto&)
			{
				const auto Timeout = Integer(C, 0);
				if (Timeout <= 0 || Timeout > 3600000)
				{
					throw std::invalid_argument("Invalid P2P connection timeout");
				}
				This<FPeerOptions>(C).Timeout = std::chrono::milliseconds(Timeout);
				return true;
			}, Error, "", {}, false, true) &&
			    Member(S, TypeId, "set_limits", T::Void, {T::Int64, T::Int64, T::Int64}, [](const auto& C, auto&, auto&)
			{
				const auto Message = Integer(C, 0), Buffer = Integer(C, 1), Pending = Integer(C, 2);
				if (Message <= 0 || Message > 16 * 1024 * 1024 || Buffer < Message || Buffer > 64 * 1024 * 1024 ||
				    Pending <= 0 || Pending > 4096)
				{
					throw std::invalid_argument("Invalid P2P message or buffer limits");
				}
				auto& Options = This<FPeerOptions>(C);
				Options.MaxMessageBytes = static_cast<std::size_t>(Message);
				Options.MaxBufferedBytes = static_cast<std::size_t>(Buffer);
				Options.MaxPendingMessages = static_cast<std::size_t>(Pending);
				return true;
			}, Error, "", {}, false, true);
		}

		bool RegisterPeer(FState& S, FHostTypeId Id, std::string& Error)
		{
			return Member(S, Id, "start_offer", T::Void, {}, [](const auto& C, auto&, auto&)
			{
				This<FPeerHandle>(C)->StartOffer();
				return true;
			}, Error) && Member(S, Id, "apply_signal", T::Void, {T::Int, T::String, T::String}, [](const auto& C, auto&, auto&)
			{
				const auto Kind = std::get<std::int32_t>(C.Args[0]);
				if (Kind < 0 || Kind > static_cast<int>(ESignalKind::Candidate))
				{
					throw std::invalid_argument("Unknown P2P signal kind");
				}
				This<FPeerHandle>(C)->ApplySignal({static_cast<ESignalKind>(Kind), String(C, 1), String(C, 2)});
				return true;
			}, Error) && Member(S, Id, "next_signal", T::HostObject, {}, [&S](const auto& C, auto& O, auto& E)
			{
				auto Signal = This<FPeerHandle>(C)->NextSignal();
				if (Signal) return Make(S, SignalType, std::move(*Signal), O, E);
				O = FHostObjectHandle{};
				return true;
			}, Error, SignalType) && Member(S, Id, "open_channel", T::HostObject, {T::String, T::String, T::Bool, T::Int, T::Int},
			    [&S](const auto& C, auto& O, auto& E)
			{
				FChannelOptions Options{String(C, 0), String(C, 1), std::get<bool>(C.Args[2]),
				    OptionalLimit(std::get<std::int32_t>(C.Args[3])), OptionalLimit(std::get<std::int32_t>(C.Args[4]))};
				auto Channel = This<FPeerHandle>(C)->OpenChannel(Options);
				if (!Channel)
				{
					E = "P2P backend did not create a channel";
					return false;
				}
				return Make(S, ChannelType, std::move(Channel), O, E);
			}, Error, ChannelType) && Member(S, Id, "accept_channel", T::HostObject, {}, [&S](const auto& C, auto& O, auto& E)
			{
				auto Channel = This<FPeerHandle>(C)->AcceptChannel();
				if (Channel) return Make(S, ChannelType, std::move(Channel), O, E);
				O = FHostObjectHandle{};
				return true;
			}, Error, ChannelType) && Member(S, Id, "state", T::Int, {}, [](const auto& C, auto& O, auto&)
			{
				O = static_cast<std::int32_t>(This<FPeerHandle>(C)->State());
				return true;
			}, Error) && Member(S, Id, "path", T::Int, {}, [](const auto& C, auto& O, auto&)
			{
				O = static_cast<std::int32_t>(This<FPeerHandle>(C)->Path());
				return true;
			}, Error) && Member(S, Id, "failure", T::String, {}, [](const auto& C, auto& O, auto&)
			{
				O = This<FPeerHandle>(C)->Failure();
				return true;
			}, Error) && Member(S, Id, "close", T::Void, {}, [](const auto& C, auto&, auto&)
			{
				This<FPeerHandle>(C)->Close();
				return true;
			}, Error) && Member(S, Id, "restart", T::Void, {}, [](const auto& C, auto&, auto&)
			{
				This<FPeerHandle>(C)->Restart();
				return true;
			}, Error);
		}

		bool RegisterChannel(FState& S, FHostTypeId Id, std::string& Error)
		{
			return Member(S, Id, "send", T::Bool, {T::String, T::Bool}, [](const auto& C, auto& O, auto&)
			{
				O = This<FChannelHandle>(C)->TrySend(String(C, 0), std::get<bool>(C.Args[1]));
				return true;
			}, Error) && Member(S, Id, "receive", T::HostObject, {}, [&S](const auto& C, auto& O, auto& E)
			{
				auto Message = This<FChannelHandle>(C)->Receive();
				if (Message) return Make(S, MessageType, std::move(*Message), O, E);
				O = FHostObjectHandle{};
				return true;
			}, Error, MessageType) && Member(S, Id, "label", T::String, {}, [](const auto& C, auto& O, auto&)
			{
				O = This<FChannelHandle>(C)->Label();
				return true;
			}, Error) && Member(S, Id, "protocol", T::String, {}, [](const auto& C, auto& O, auto&)
			{
				O = This<FChannelHandle>(C)->Protocol();
				return true;
			}, Error) && Member(S, Id, "is_open", T::Bool, {}, [](const auto& C, auto& O, auto&)
			{
				O = This<FChannelHandle>(C)->IsOpen();
				return true;
			}, Error) && Member(S, Id, "is_closed", T::Bool, {}, [](const auto& C, auto& O, auto&)
			{
				O = This<FChannelHandle>(C)->IsClosed();
				return true;
			}, Error) && Member(S, Id, "buffered_bytes", T::Int64, {}, [](const auto& C, auto& O, auto& E)
			{
				const auto Buffered = This<FChannelHandle>(C)->BufferedBytes();
				if (static_cast<std::uintmax_t>(Buffered) >
				    static_cast<std::uintmax_t>(std::numeric_limits<std::int64_t>::max()))
				{
					E = "P2P buffered byte count exceeds int64";
					return false;
				}
				O = static_cast<std::int64_t>(Buffered);
				return true;
			}, Error) && Member(S, Id, "failure", T::String, {}, [](const auto& C, auto& O, auto&)
			{
				O = This<FChannelHandle>(C)->Failure();
				return true;
			}, Error) && Member(S, Id, "close", T::Void, {}, [](const auto& C, auto&, auto&)
			{
				This<FChannelHandle>(C)->Close();
				return true;
			}, Error);
		}

		bool Register(FState& S, std::string& Error)
		{
			FHostTypeId Api, Options, Peer, Channel, Signal, Message;
			return Type(S, "VS::P2P", Api, Error) && ValueType<FPeerOptions>(S, OptionsType, Options, Error) &&
			    Type(S, PeerType, Peer, Error) && Type(S, ChannelType, Channel, Error) &&
			    Type(S, SignalType, Signal, Error) && Type(S, MessageType, Message, Error) &&
			    RegisterOptions(S, Options, Error) && RegisterPeer(S, Peer, Error) && RegisterChannel(S, Channel, Error) &&
			    Member(S, Api, "make_peer_options", T::HostObject, {}, [&S](const auto&, auto& O, auto& E)
			{
				return Make(S, OptionsType, FPeerOptions{}, O, E);
			}, Error, OptionsType, {}, true) &&
			    Member(S, Api, "create_peer", T::HostObject, {T::String, T::HostObject}, [&S](const auto& C, auto& O, auto& E)
			{
				auto Backend = BackendService<IService>(S, C, ServiceId, String(C, 0), ContractId, E, ContractVersion);
				if (!Backend) return false;
				return Make(S, PeerType, CreatePeer(std::move(Backend), Object<FPeerOptions>(C, 1)), O, E);
			}, Error, PeerType, {"", OptionsType}, true) &&
			    Member(S, Signal, "kind", T::Int, {}, [](const auto& C, auto& O, auto&)
			{
				O = static_cast<std::int32_t>(This<FSignal>(C).Kind);
				return true;
			}, Error) && Member(S, Signal, "text", T::String, {}, [](const auto& C, auto& O, auto&)
			{
				O = This<FSignal>(C).Text;
				return true;
			}, Error) && Member(S, Signal, "mid", T::String, {}, [](const auto& C, auto& O, auto&)
			{
				O = This<FSignal>(C).Mid;
				return true;
			}, Error) && Member(S, Message, "data", T::String, {}, [](const auto& C, auto& O, auto&)
			{
				O = This<FMessage>(C).Data;
				return true;
			}, Error) && Member(S, Message, "is_binary", T::Bool, {}, [](const auto& C, auto& O, auto&)
			{
				O = This<FMessage>(C).bBinary;
				return true;
			}, Error);
		}

		struct FModuleTraits
		{
			static constexpr const char* Id = "p2p";
			static constexpr const char* DiagnosticId = "p2p.binding";
			static constexpr const char* OperationType = nullptr;
			static constexpr auto RegisterTypes = &Register;
		};
	}

	const char* GetImplementationIdentity() noexcept { return VEROSCRIPT_NETWORK_IMPLEMENTATION_ID; }

	std::uint32_t VEROSCRIPT_EXTENSION_CALL QueryModule(std::uint32_t Version, std::uint32_t Size, void* Output)
	{
		return TModule<FModuleTraits>::Query(Version, Size, Output);
	}
}
