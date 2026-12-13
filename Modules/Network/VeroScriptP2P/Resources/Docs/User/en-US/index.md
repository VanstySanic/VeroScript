# Peer-to-peer messaging

Install compatible `vs-p2p` and `vs-datachannel` packages for your Runtime and target in the same project. Their dependencies include `vs-network`. See [package installation](../../../../../../../VeroScriptPackageManager/Resources/Docs/User/en-US/index.md) for project and offline installation. The native binding exposes `VS::P2P` to scripts in that project. `VS::P2P::create_peer("", options)` follows the [project service selection](../../../../../VeroScriptNetwork/Resources/Docs/User/en-US/index.md#backend-selection) for `p2p`. With no configured default, it selects an enabled compatible backend automatically. Use `VS::P2P::create_peer("datachannel", options)` to request the [DataChannel backend](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/User/en-US/index.md) explicitly.

For offline installation, list the paths to the matching `vs-network`, `vs-p2p` and `vs-datachannel` `.vspkg` files in `p2p-packages.txt`, one per line. From the project directory run `veroscript install -r p2p-packages.txt --offline`.

## Connect and exchange messages

1. Create both peers. On the offerer, open a local channel before calling `start_offer()`. Only one side starts the offer. The other side generates the answer when it applies the offer.
2. On each peer, drain `next_signal()` until it returns `nullptr`. Send the kind, text and media ID to the other peer through your application's signaling service, and pass them unchanged to `apply_signal(kind, text, mid)`. Kinds are `0` (SDP offer), `1` (SDP answer) and `2` (ICE candidate). The media ID is empty for SDP and required for a candidate. Associate each signal with the correct connection attempt.
3. Poll `accept_channel()` on the receiving peer until it returns a channel. Wait for `is_open()` before sending. `open_channel(label, protocol, true, -1, -1)` requests ordered, reliable delivery. Use `false` for unordered delivery. Either partial-reliability limit can be set from 0 to 65,535 (retransmissions or milliseconds). Leave the other at `-1`.
4. Use `send(data, false)` for text and `send(data, true)` for binary bytes in a string. `receive()` returns `nullptr` when the queue is empty. Read `data()` and `is_binary()` on a received message. Use `label()` and `protocol()` to identify channels.

Save this single-process loopback example as `main.vs` in the project and run `veroscript main.vs` there. It forwards signaling in memory and exits with code 0 after receiving `"hello"`. For separate processes, replace the in-memory forwarding with your signaling transport.

```cpp
void forward_signals(VS::P2P::peer source, VS::P2P::peer destination)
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

int main()
{
	VS::P2P::peer_options options = VS::P2P::make_peer_options();
	options.set_timeout_ms(5000);
	VS::P2P::peer first = VS::P2P::create_peer("", options);
	VS::P2P::peer second = VS::P2P::create_peer("datachannel", options);
	VS::P2P::channel outgoing = first.open_channel("demo", "", true, -1, -1);
	first.start_offer();

	VS::P2P::channel incoming = nullptr;
	for (int attempt = 0; attempt < 5000; ++attempt)
	{
		forward_signals(first, second);
		forward_signals(second, first);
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

	bool sent = outgoing.send("hello", false);
	assert(sent);
	VS::P2P::message received = nullptr;
	for (int attempt = 0; attempt < 5000; ++attempt)
	{
		received = incoming.receive();
		if (received != nullptr)
		{
			break;
		}
		std::this_thread::sleep(1);
	}
	assert(received != nullptr && received.data() == "hello" && !received.is_binary());
	first.close();
	second.close();
	return 0;
}
```

## Limits and recovery

`make_peer_options()` starts with no ICE servers, relay-only mode off, a 30-second negotiation deadline, a 64 KiB message limit, a 1 MiB per-channel buffer limit and 256 queued incoming messages per channel. `set_timeout_ms(ms)` accepts 1 to 3,600,000. `set_limits(message_bytes, buffer_bytes, pending_messages)` accepts up to 16 MiB, 64 MiB and 4,096 respectively. Each must be positive and the buffer must fit at least one maximum-sized message. `add_ice_server(url)` and `set_relay_only(bool)` configure ICE within the [backend's limits](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/User/en-US/index.md).

`send()` returns `true` when locally accepted for transmission. If it returns `false`, local capacity was exhausted and the message was never enqueued. Check `buffered_bytes()` and retry while the channel is open. Sending on an unopened or closed channel, or exceeding the effective message size limit, raises a diagnostic. The actual message limit can be smaller than the configured limit. DataChannel closes a channel on receive-queue overflow and reports the reason in `failure()`.

`state()` returns `0` fresh, `1` connecting, `2` connected, `3` disconnected, `4` failed, `5` closed or `6` timed out. `path()` returns `0` unknown, `1` direct or `2` relayed. Poll `state()` during negotiation and use peer or channel `failure()` for error details. The timeout covers negotiation, starting at the offer or when processing a remote offer. Established channels stay open independently of that deadline.

Use channel `close()` to close one channel or peer `close()` to end the connection and close its channels. To reconnect, have the application coordinate both sides. Call `restart()` or create fresh peers, then open a new channel and exchange new signals. A successful restart keeps the options, closes the old channels and discards old signals. Discard stale signals in your signaling service too. Resend application data explicitly if needed.

## C++ SDK

Include `<VeroScriptP2P.h>` and link `VeroScript::P2P` from `find_package(VeroScriptP2P CONFIG REQUIRED)`. Pass a compatible `std::shared_ptr<const VeroScript::P2P::IService>` to `VeroScript::P2P::CreatePeer` with optional `FPeerOptions`. Follow the same offer, signal and channel sequence with `IPeer`, `FSignal` and `IChannel`. `NextSignal()` and `Receive()` return empty optionals when their queues are empty. `AcceptChannel()` returns a null pointer when there is no pending channel. `TrySend()` uses the same capacity result. See the [DataChannel SDK example](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/User/en-US/index.md#cpp-sdk) for a concrete provider.

## Mobile optional SDK availability (0.6.1)

In addition to desktop targets, P2P is available as an optional Android and iOS mobile SDK (`MOBILE-01`). It remains disabled by default in base mobile SDKs and is opted in separately alongside the matching DataChannel mobile SDK.

<!-- docs-navigation -->

---

[en-US](index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
