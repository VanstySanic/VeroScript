// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptP2P.h"

#include <atomic>
#include <future>
#include <iostream>
#include <stdexcept>
#include <utility>

using namespace VeroScript::P2P;
using namespace std::chrono_literals;

namespace
{
	class FChannelProbe final : public IChannel
	{
	public:
		std::string Label() const override { return {}; }
		std::string Protocol() const override { return {}; }
		bool IsOpen() const override { return true; }
		bool IsClosed() const override { return false; }
		std::size_t BufferedBytes() const override { return 0; }
		std::string Failure() const override { return {}; }
		void Close() noexcept override {}

		std::optional<FMessage> Receive() override
		{
			Receiving = true;
			ReceiveEntered.set_value();
			if (FinishReceive.get_future().wait_for(5s) != std::future_status::ready)
			{
				throw std::runtime_error("Timed out releasing test receive");
			}
			Receiving = false;
			return FMessage{"received", false};
		}

		bool TrySend(std::string_view, bool) override
		{
			SendOverlapped = Receiving.load();
			return true;
		}

		std::promise<void> ReceiveEntered;
		std::promise<void> FinishReceive;
		std::atomic<bool> SendOverlapped{false};

	private:
		std::atomic<bool> Receiving{false};
	};

	class FTransport final : public IPeerTransport
	{
	public:
		explicit FTransport(std::shared_ptr<IChannel> InChannel) : Channel(std::move(InChannel)) {}
		void StartOffer() override {}
		void ApplySignal(const FSignal&) override {}
		std::optional<FSignal> NextSignal() override { return {}; }
		std::shared_ptr<IChannel> OpenChannel(const FChannelOptions&) override { return Channel; }
		std::shared_ptr<IChannel> AcceptChannel() override { return {}; }
		EPeerState State() override { return EPeerState::Fresh; }
		EConnectionPath Path() override { return EConnectionPath::Unknown; }
		std::string Failure() override { return {}; }
		void Close() noexcept override {}

	private:
		std::shared_ptr<IChannel> Channel;
	};

	class FService final : public IService
	{
	public:
		explicit FService(std::shared_ptr<IChannel> InChannel) : Channel(std::move(InChannel)) {}
		std::unique_ptr<IPeerTransport> Create(const FPeerOptions&) const override
		{
			return std::make_unique<FTransport>(Channel);
		}

	private:
		std::shared_ptr<IChannel> Channel;
	};
}

int main()
try
{
	auto Probe = std::make_shared<FChannelProbe>();
	const auto Peer = CreatePeer(std::make_shared<FService>(Probe));
	const auto Channel = Peer->OpenChannel({});

	auto ReceiveEntered = Probe->ReceiveEntered.get_future();
	auto Received = std::async(std::launch::async, [&] { return Channel->Receive(); });
	ReceiveEntered.get();
	std::promise<void> StartSend;
	auto SendStarted = StartSend.get_future();
	auto Sent = std::async(std::launch::async, [&]
	{
		StartSend.set_value();
		return Channel->TrySend("sent", false);
	});
	SendStarted.get();

	// Wait for an unguarded send to finish while the receive is still active.
	Sent.wait_for(250ms);
	Probe->FinishReceive.set_value();
	const auto Message = Received.get();
	if (!Sent.get() || !Message || Message->Data != "received")
	{
		throw std::runtime_error("P2P channel did not forward send and receive");
	}
	if (Probe->SendOverlapped)
	{
		throw std::runtime_error("Operations on one P2P channel reached the provider concurrently");
	}
	return 0;
}
catch (const std::exception& Error)
{
	std::cerr << Error.what() << '\n';
	return 1;
}
