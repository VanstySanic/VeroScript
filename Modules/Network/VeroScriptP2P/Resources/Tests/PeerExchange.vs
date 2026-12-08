// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

void p2p_exchange_signals(VS::P2P::peer source, VS::P2P::peer destination)
{
	for (int index = 0; index < 256; ++index)
	{
		VS::P2P::signal message = source.next_signal();
		if (message == nullptr)
		{
			return;
		}
		destination.apply_signal(message.kind(), message.text(), message.mid());
	}
}

int p2p_round_trip(string first_backend, string second_backend)
{
	VS::P2P::peer_options options = VS::P2P::make_peer_options();
	options.set_timeout_ms(5000);
	VS::P2P::peer first = VS::P2P::create_peer(first_backend, options);
	VS::P2P::peer second = VS::P2P::create_peer(second_backend, options);
	VS::P2P::channel outgoing = first.open_channel("sdk", "test/1", true, -1, -1);
	first.start_offer();

	VS::P2P::channel incoming = nullptr;
	for (int attempt = 0; attempt < 5000; ++attempt)
	{
		p2p_exchange_signals(first, second);
		p2p_exchange_signals(second, first);
		if (incoming == nullptr)
		{
			incoming = second.accept_channel();
		}
		if (incoming != nullptr && incoming.is_open() && outgoing.is_open())
		{
			break;
		}
		std::this_thread::sleep(1);
	}
	assert(incoming != nullptr && incoming.is_open() && outgoing.is_open());
	assert(incoming.label() == "sdk" && incoming.protocol() == "test/1");
	assert(outgoing.send("text", false));
	assert(incoming.send("a\0b", true));
	VS::P2P::message text = nullptr;
	VS::P2P::message binary = nullptr;
	for (int attempt = 0; attempt < 5000; ++attempt)
	{
		if (text == nullptr)
		{
			text = incoming.receive();
		}
		if (binary == nullptr)
		{
			binary = outgoing.receive();
		}
		if (text != nullptr && binary != nullptr)
		{
			break;
		}
		std::this_thread::sleep(1);
	}
	assert(text != nullptr && text.data() == "text" && !text.is_binary());
	assert(binary != nullptr && binary.data() == "a\0b" && binary.is_binary());
	first.close();
	second.close();
	assert(incoming.is_closed() && outgoing.is_closed());
	return 0;
}
