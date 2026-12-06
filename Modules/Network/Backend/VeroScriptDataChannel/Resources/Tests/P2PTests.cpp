// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

#include "VeroScriptDataChannel.h"
#include <juice/juice.h>

#include <iostream>
#include <stdexcept>
#include <thread>

using namespace VeroScript;
using namespace VeroScript::P2P;
using namespace std::chrono_literals;

namespace
{
	void Require(bool bOk, const char* Message)
	{
		if (!bOk)
		{
			throw std::runtime_error(Message);
		}
	}

	template <class T>
	void Wait(T Work, const char* Reason)
	{
		const auto Deadline = std::chrono::steady_clock::now() + 12s;
		while (!Work())
		{
			Require(std::chrono::steady_clock::now() < Deadline, Reason);
			std::this_thread::sleep_for(2ms);
		}
	}

	void Pump(IPeer& From, IPeer& To)
	{
		while (auto Signal = From.NextSignal())
		{
			To.ApplySignal(*Signal);
		}
		if (From.State() == EPeerState::Failed || From.State() == EPeerState::TimedOut)
		{
			throw std::runtime_error(From.Failure());
		}
	}

	void CheckTransfer(IChannel& Send, IChannel& Receive, const std::string& Data, bool bBinary)
	{
		Require(Send.TrySend(Data, bBinary), "Cannot send P2P message");
		Wait([&]
		{
			auto Result = Receive.Receive();
			if (!Result) return false;
			Require(Result->bBinary == bBinary && Result->Data == Data, "P2P message changed in transport");
			return true;
		}, "Timed out receiving P2P message");
	}

	void Connect(IPeer& Left, IPeer& Right, EConnectionPath Expected,
	    std::shared_ptr<IChannel>& Outbound, std::shared_ptr<IChannel>& Inbound)
	{
		FChannelOptions Channel;
		Channel.Label = "test";
		Channel.Protocol = "test/1";
		Outbound = Left.OpenChannel(Channel);
		Left.StartOffer();
		Wait([&]
		{
			Pump(Left, Right);
			Pump(Right, Left);
			if (!Inbound)
			{
				Inbound = Right.AcceptChannel();
			}
			return Inbound && Inbound->IsOpen() && Outbound->IsOpen() &&
			    Left.Path() != EConnectionPath::Unknown && Right.Path() != EConnectionPath::Unknown;
		}, "P2P negotiation did not connect");
		Require(Left.Path() == Expected && Right.Path() == Expected, "P2P picked the wrong connection path");
		Require(Inbound->Label() == "test" && Inbound->Protocol() == "test/1", "P2P channel metadata changed");
		CheckTransfer(*Outbound, *Inbound, "hello", false);
		CheckTransfer(*Inbound, *Outbound, std::string("a\0b\xff", 4), true);
		CheckTransfer(*Outbound, *Inbound, {}, true);
	}

	void CheckChannelCapacity()
	{
		auto Peer = CreatePeer(DataChannel::CreateService());
		std::vector<std::shared_ptr<IChannel>> Channels;
		for (int Index = 0; Index < 32; ++Index)
		{
			Channels.push_back(Peer->OpenChannel({}));
		}
		bool bRejected = false;
		try
		{
			Peer->OpenChannel({});
		}
		catch (const std::length_error&)
		{
			bRejected = true;
		}
		Require(bRejected, "P2P active channel limit was ignored");
		Channels.back()->Close();
		auto Replacement = Peer->OpenChannel({});
		Require(Replacement && !Replacement->IsClosed(), "A closed handle still occupied a P2P channel slot");
	}

	void CheckReleasedService()
	{
		auto Service = DataChannel::CreateService();
		auto Transport = Service->Create({});
		Service.reset();
		auto Channel = Transport->OpenChannel({});
		Transport.reset();
		Require(Channel->IsClosed(), "A channel survived retirement of its native transport");
	}

	void CheckReceiveQueueLimit(FPeerOptions Options)
	{
		Options.MaxPendingMessages = 1;
		auto Service = DataChannel::CreateService();
		auto Sender = CreatePeer(Service, Options);
		auto Receiver = CreatePeer(Service, Options);
		std::shared_ptr<IChannel> Outbound, Inbound;
		Connect(*Sender, *Receiver, EConnectionPath::Direct, Outbound, Inbound);
		Require(Outbound->TrySend("retained", false), "Cannot fill the P2P receive queue");
		Require(Outbound->TrySend("overflow", false), "Cannot exercise P2P receive backpressure");
		Wait([&] { return !Inbound->Failure().empty(); }, "The P2P receive queue limit was ignored");
		Wait([&] { return Outbound->IsClosed(); }, "P2P receive overflow did not close the remote channel");
		auto Retained = Inbound->Receive();
		Require(Retained && Retained->Data == "retained" && !Inbound->Receive(),
		    "P2P receive overflow changed the queued message");
	}
}

int main(int Argc, char** Argv)
try
{
	Require(Argc == 2, "Expected a test mode");
	const bool bRelay = std::string_view(Argv[1]) == "relay";
	FPeerOptions Options;
	Options.Timeout = 10s;
	Options.MaxMessageBytes = 128;
	std::unique_ptr<juice_server_t, decltype(&juice_server_destroy)> Turn(nullptr, &juice_server_destroy);
	if (bRelay)
	{
		juice_server_credentials_t Credentials{"p2p-test", "p2p-test-password", 8};
		juice_server_config_t Configuration{};
		Configuration.credentials = &Credentials;
		Configuration.credentials_count = 1;
		// libjuice polls one slot per allocation, including unused slots.
		Configuration.max_allocations = Credentials.allocations_quota;
		Configuration.bind_address = "127.0.0.1";
		Configuration.external_address = "127.0.0.1";
		Turn.reset(juice_server_create(&Configuration));
		Require(static_cast<bool>(Turn), "Cannot start local TURN fixture");
		Options.IceServers.push_back("turn:p2p-test:p2p-test-password@127.0.0.1:" +
		    std::to_string(juice_server_get_port(Turn.get())));
		Options.bRelayOnly = true;
	}
	auto Service = DataChannel::CreateService();
	std::weak_ptr<const IService> Lease = Service;
	auto Left = CreatePeer(Service, Options);
	auto Right = CreatePeer(Service, Options);
	std::shared_ptr<IChannel> Outbound, Inbound;
	const auto Expected = bRelay ? EConnectionPath::Relay : EConnectionPath::Direct;
	Connect(*Left, *Right, Expected, Outbound, Inbound);
	bool bRejected = false;
	try
	{
		Outbound->TrySend(std::string(129, 'x'), true);
	}
	catch (const std::length_error&)
	{
		bRejected = true;
	}
	Require(bRejected, "P2P send limit was ignored");
	Left->Restart();
	Right->Restart();
	Wait([&] { return Outbound->IsClosed() && Inbound->IsClosed(); }, "Old channels survived peer restart");
	Outbound.reset();
	Inbound.reset();
	Connect(*Left, *Right, Expected, Outbound, Inbound);

	Service.reset();
	Left.reset();
	Right.reset();
	Require(!Lease.expired(), "A retained channel lost its service lease");
	Outbound.reset();
	Inbound.reset();
	Require(Lease.expired(), "P2P service leaked after retirement");

	if (!bRelay)
	{
		CheckChannelCapacity();
		CheckReleasedService();
		CheckReceiveQueueLimit(Options);
		Options.Timeout = 20ms;
		auto Expiring = CreatePeer(DataChannel::CreateService(), Options);
		FChannelOptions Channel;
		Channel.Label = "timeout";
		auto Pending = Expiring->OpenChannel(Channel);
		Expiring->StartOffer();
		Wait([&] { return Expiring->State() == EPeerState::TimedOut; }, "P2P deadline was ignored");
		Require(!Expiring->NextSignal() && !Expiring->Failure().empty(), "Expired P2P peer retained stale signals");
		Wait([&] { return Pending->IsClosed(); }, "Expired peer retained its channel");
	}
	std::cout << (bRelay ? "TURN" : "Direct") << " P2P connection, data exchange and retirement passed\n";
	return 0;
}

catch (const std::exception& Error)
{
	std::cerr << Error.what() << '\n';
	return 1;
}
