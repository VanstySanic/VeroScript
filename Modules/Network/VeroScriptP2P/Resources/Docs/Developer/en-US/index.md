# P2P frontend maintenance

`VeroScriptP2P.h` defines the provider-neutral C++ contract. The `p2p` service uses `veroscript.p2p.data-transport` version `0.1.1`. Treat this independently of the module version. `CreatePeer` retains the provider and serializes peer operations. Returned channels retain their own provider lease. Construct the replacement transport before closing the old one on restart.

Enable `VEROSCRIPT_BUILD_P2P` to build the frontend. The [DataChannel provider](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/Developer/en-US/index.md) enables it as a dependency and registers the transport separately. With `VEROSCRIPT_NETWORK_BUILD_BINDINGS` enabled, request the CMake `Bindings` component with the matching Core build. Keep `p2p.binding` and its `{0}` argument in all locale resources under `Resources/Localization`.

The module-package and SDK consumer checks use `Resources/Tests/PeerExchange.vs` to cover automatic and explicit backend selection, text and binary exchange, and channel closure. See the [Network maintenance guide](../../../../../VeroScriptNetwork/Resources/Docs/Developer/en-US/index.md) for shared provider registration and resources.

<!-- docs-navigation -->

---

[en-US](index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
