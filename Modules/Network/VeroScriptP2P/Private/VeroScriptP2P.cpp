// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptP2P.h"

#include <mutex>
#include <stdexcept>
#include <utility>

namespace VeroScript::P2P
{
	namespace
	{
		class FChannel final : public IChannel
		{
		public:
			FChannel(std::shared_ptr<const IService> Backend, std::shared_ptr<IChannel> InChannel)
			    : Service(std::move(Backend)), Channel(std::move(InChannel))
			{
			}
			std::string Label() const override
			{
				std::lock_guard<std::mutex> Lock(Mutex);
				return Channel->Label();
			}
			std::string Protocol() const override
			{
				std::lock_guard<std::mutex> Lock(Mutex);
				return Channel->Protocol();
			}
			bool IsOpen() const override
			{
				std::lock_guard<std::mutex> Lock(Mutex);
				return Channel->IsOpen();
			}
			bool IsClosed() const override
			{
				std::lock_guard<std::mutex> Lock(Mutex);
				return Channel->IsClosed();
			}
			std::size_t BufferedBytes() const override
			{
				std::lock_guard<std::mutex> Lock(Mutex);
				return Channel->BufferedBytes();
			}
			bool TrySend(std::string_view Data, bool bBinary) override
			{
				std::lock_guard<std::mutex> Lock(Mutex);
				return Channel->TrySend(Data, bBinary);
			}
			std::optional<FMessage> Receive() override
			{
				std::lock_guard<std::mutex> Lock(Mutex);
				return Channel->Receive();
			}
			std::string Failure() const override
			{
				std::lock_guard<std::mutex> Lock(Mutex);
				return Channel->Failure();
			}
			void Close() noexcept override
			{
				std::lock_guard<std::mutex> Lock(Mutex);
				Channel->Close();
			}

		private:
			// Channel destruction can call provider code.
			std::shared_ptr<const IService> Service;
			std::shared_ptr<IChannel> Channel;
			mutable std::mutex Mutex;
		};

		class FPeer final : public IPeer
		{
		public:
			void StartOffer() override
			{
				std::lock_guard<std::mutex> Lock(Mutex);
				Peer->StartOffer();
			}
			void ApplySignal(const FSignal& Signal) override
			{
				std::lock_guard<std::mutex> Lock(Mutex);
				Peer->ApplySignal(Signal);
			}
			std::optional<FSignal> NextSignal() override
			{
				std::lock_guard<std::mutex> Lock(Mutex);
				return Peer->NextSignal();
			}
			std::shared_ptr<IChannel> OpenChannel(const FChannelOptions& Channel) override
			{
				std::lock_guard<std::mutex> Lock(Mutex);
				return Retain(Peer->OpenChannel(Channel));
			}
			std::shared_ptr<IChannel> AcceptChannel() override
			{
				std::lock_guard<std::mutex> Lock(Mutex);
				return Retain(Peer->AcceptChannel());
			}
			EPeerState State() override
			{
				std::lock_guard<std::mutex> Lock(Mutex);
				return Peer->State();
			}
			EConnectionPath Path() override
			{
				std::lock_guard<std::mutex> Lock(Mutex);
				return Peer->Path();
			}
			std::string Failure() override
			{
				std::lock_guard<std::mutex> Lock(Mutex);
				return Peer->Failure();
			}
			void Close() noexcept override
			{
				std::lock_guard<std::mutex> Lock(Mutex);
				Peer->Close();
			}
			void Restart() override
			{
				std::lock_guard<std::mutex> Lock(Mutex);
				auto Replacement = Service->Create(Options);
				if (!Replacement)
				{
					throw std::runtime_error("P2P backend did not create a peer");
				}
				Peer->Close();
				Peer = std::move(Replacement);
			}

			FPeer(std::shared_ptr<const IService> Backend, FPeerOptions InOptions)
			    : Service(std::move(Backend)), Options(std::move(InOptions)), Peer(Service->Create(Options))
			{
				if (!Peer)
				{
					throw std::runtime_error("P2P backend did not create a peer");
				}
			}

		private:
			std::shared_ptr<IChannel> Retain(std::shared_ptr<IChannel> Channel) const
			{
				if (!Channel) return {};
				return std::make_shared<FChannel>(Service, std::move(Channel));
			}

			std::shared_ptr<const IService> Service;
			FPeerOptions Options;
			std::unique_ptr<IPeerTransport> Peer;
			std::mutex Mutex;
		};
	}

	std::shared_ptr<IPeer> CreatePeer(std::shared_ptr<const IService> Service, FPeerOptions Options)
	{
		if (!Service)
		{
			throw std::invalid_argument("P2P backend is required");
		}
		if (Options.IceServers.size() > 16 || Options.Timeout.count() <= 0 ||
		    Options.Timeout > std::chrono::hours(1) || Options.MaxMessageBytes == 0 ||
		    Options.MaxMessageBytes > 16 * 1024 * 1024 || Options.MaxBufferedBytes < Options.MaxMessageBytes ||
		    Options.MaxBufferedBytes > 64 * 1024 * 1024 || Options.MaxPendingMessages == 0 ||
		    Options.MaxPendingMessages > 4096)
		{
			throw std::invalid_argument("Invalid P2P connection or buffer limits");
		}
		return std::make_shared<FPeer>(std::move(Service), std::move(Options));
	}
}
