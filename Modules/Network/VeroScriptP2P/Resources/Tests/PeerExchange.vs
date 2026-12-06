// SPDX-FileCopyrightText: VanstySanic
// SPDX-License-Identifier: MIT

void p2p_exchange_signals(p2p::peer source, p2p::peer destination)
{
	for (int index = 0; index < 256; ++index)
	{
		p2p::signal message = source.next_signal();
		if (message == nullptr)
		{
			return;
		}
		destination.apply_signal(message.kind(), message.text(), message.mid());
	}
}

int p2p_round_trip(string first_backend, string second_backend)
{
	p2p::peer_options options = p2p::make_peer_options();
	options.set_timeout_ms(5000);
	p2p::peer first = p2p::create_peer(first_backend, options);
	p2p::peer second = p2p::create_peer(second_backend, options);
	p2p::channel outgoing = first.open_channel("sdk", "test/1", true, -1, -1);
	first.start_offer();

	p2p::channel incoming = nullptr;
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
	p2p::message text = nullptr;
	p2p::message binary = nullptr;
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
