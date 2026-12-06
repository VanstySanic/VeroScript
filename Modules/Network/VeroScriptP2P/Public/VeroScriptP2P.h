// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace VeroScript::P2P
{
	enum class EPeerState : std::int32_t
	{
		Fresh, Connecting, Connected, Disconnected, Failed, Closed, TimedOut
	};

	enum class EConnectionPath : std::int32_t
	{
		Unknown, Direct, Relay
	};

	enum class ESignalKind : std::int32_t
	{
		Offer, Answer, Candidate
	};

	struct FSignal
	{
		ESignalKind Kind = ESignalKind::Offer;
		std::string Text;
		std::string Mid;
	};

	struct FMessage
	{
		std::string Data;
		bool bBinary = false;
	};

	struct FPeerOptions
	{
		std::vector<std::string> IceServers;
		// The peer checks its negotiation deadline when signalling or polling its state.
		std::chrono::milliseconds Timeout{30000};
		std::size_t MaxMessageBytes = 64 * 1024;
		std::size_t MaxBufferedBytes = 1024 * 1024;
		std::size_t MaxPendingMessages = 256;
		bool bRelayOnly = false;
	};

	struct FChannelOptions
	{
		std::string Label;
		std::string Protocol;
		bool bOrdered = true;
		std::optional<std::uint16_t> MaxRetransmits;
		std::optional<std::uint16_t> MaxLifetimeMs;
	};

	class IChannel
	{
	public:
		virtual ~IChannel() = default;
		virtual std::string Label() const = 0;
		virtual std::string Protocol() const = 0;
		virtual bool IsOpen() const = 0;
		virtual bool IsClosed() const = 0;
		virtual std::size_t BufferedBytes() const = 0;
		// False means send capacity is exhausted and no message was accepted.
		virtual bool TrySend(std::string_view Data, bool bBinary) = 0;
		virtual std::optional<FMessage> Receive() = 0;
		virtual std::string Failure() const = 0;
		virtual void Close() noexcept = 0;
	};

	class IPeerTransport
	{
	public:
		virtual ~IPeerTransport() = default;
		virtual void StartOffer() = 0;
		virtual void ApplySignal(const FSignal&) = 0;
		virtual std::optional<FSignal> NextSignal() = 0;
		virtual std::shared_ptr<IChannel> OpenChannel(const FChannelOptions&) = 0;
		virtual std::shared_ptr<IChannel> AcceptChannel() = 0;
		virtual EPeerState State() = 0;
		virtual EConnectionPath Path() = 0;
		virtual std::string Failure() = 0;
		virtual void Close() noexcept = 0;
	};

	class IPeer : public IPeerTransport
	{
	public:
		// Replace the connection using the same options. Exchange fresh signals
		// with the remote peer and discard the previous session's queued signals.
		virtual void Restart() = 0;
	};

	class IService
	{
	public:
		virtual ~IService() = default;
		// Host consumers use CreatePeer to serialize operations and retain the provider.
		virtual std::unique_ptr<IPeerTransport> Create(const FPeerOptions&) const = 0;
	};

	inline constexpr char ServiceId[] = "p2p";
	inline constexpr char ContractId[] = "veroscript.p2p.data-transport";
	inline constexpr char ContractVersion[] = "0.1.1";

	// Peer and channel handles keep the provider alive. Operations on the same
	// handle may be called from different threads and are serialized per handle.
	std::shared_ptr<IPeer> CreatePeer(std::shared_ptr<const IService>, FPeerOptions = {});
}
