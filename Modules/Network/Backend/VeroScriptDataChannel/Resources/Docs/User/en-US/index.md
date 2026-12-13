# WebRTC DataChannel backend

The optional `vs-datachannel` package provides the `datachannel` backend for [P2P](../../../../../../VeroScriptP2P/Resources/Docs/User/en-US/index.md). Use it for WebRTC text and binary data channels. Install or enable it in the same project as `vs-p2p` and its dependencies. If you name `"datachannel"` explicitly when creating peers, the project must have a compatible provider enabled.

## Signaling and connection paths

The application supplies its own signaling service to exchange SDP offers and answers and ICE candidates. This service is separate from the data channel and from ICE servers. Configure each peer with `add_ice_server(url)` before creating it, according to the network on that side.

Set ICE URLs and relay policy on each peer's options. The provider rejects a nonempty project service configuration.

- **Direct.** Without ICE servers, the backend can attempt a direct connection using locally available addresses. Whether it connects depends on the peers' networks and firewalls.
- **STUN.** A server such as `stun:stun.example:3478` helps a peer discover its public-facing address for a possible direct ICE path. Application messages do not travel through STUN.
- **TURN.** An independently operated and reachable TURN service relays data when ICE selects a relay path. Use authenticated TURN over UDP, for example `turn:USER:PASSWORD@turn.example:3478`. Use your deployment's host and credentials. For relay-only behavior, set `set_relay_only(true)` and configure a TURN server on each peer to which the policy applies.

This backend accepts up to one STUN and two TURN servers. TURN over TCP and TLS is unsupported. ICE URLs may be up to 2,048 bytes. The backend allows up to 32 live channels per peer, counting inbound channels awaiting acceptance. It bounds the local signal queue and the early remote-candidate queue at 256 entries each. SDP is limited to 128 KiB, an ICE candidate to 2,048 bytes, and its media ID to 256 bytes. The negotiated maximum message size can reduce the configured send limit.

Read `path()` after the connection is established. A value of `1` means direct (including a direct path found with STUN), `2` means relayed, and `0` means the path is unknown. For recovery and flow control, follow the [P2P guide](../../../../../../VeroScriptP2P/Resources/Docs/User/en-US/index.md).

P2P and DataChannel ship as desktop packages, with optional Android and iOS mobile SDKs available in 0.6.1 (see below). Native module and SDK consumer tests ran on Windows x64, Windows x86 under WoW64, AlmaLinux 9.6 x64 under WSL, and macOS x64 (Intel). The Windows x64 and x86 candidates also passed package installation, CLI, and LSP checks. Windows ARM64 passed cross-build, SDK link, and SDK archive checks. Target execution on Windows ARM64, Apple Silicon, and the remaining desktop architectures is pending. STUN and TURN tests used local services. Public NAT deployment is still unverified. The results apply to the specific builds tested.

<a id="cpp-sdk"></a>

## Native C++ SDK

Use the compatible DataChannel SDK and its P2P and Network dependencies. Make the SDK prefix visible to CMake and link your existing executable target.

```cmake
find_package(VeroScriptDataChannel CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::DataChannel)
```

Pass the concrete provider to the P2P frontend. This example opens a local channel and starts the offer. Keep the peer and channel handles and exchange `FSignal` values with the remote side before sending.

```cpp
#include <VeroScriptDataChannel.h>

int main()
{
	using namespace VeroScript;
	auto Peer = P2P::CreatePeer(DataChannel::CreateService());
	P2P::FChannelOptions Options;
	Options.Label = "native-sdk";
	auto Channel = Peer->OpenChannel(Options);
	Peer->StartOffer();

	// Keep Peer and Channel alive while exchanging signals and messages.
	Peer->Close();
}
```

The CMake target carries the P2P SDK dependency. When deploying the application, keep the installed DataChannel shared library and its runtime dependencies available to the process. The script binding components are needed only if the host also loads those bindings.

## Mobile optional SDK availability (0.6.1)

DataChannel is also available as an optional Android and iOS mobile SDK (`MOBILE-01`, disabled by default in base mobile SDKs), including Android 16 KiB page-size ABI builds and iOS device/simulator slices.

<!-- docs-navigation -->

---

[en-US](index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
