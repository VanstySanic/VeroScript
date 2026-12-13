# DataChannel backend maintenance

`VeroScriptDataChannel` owns the WebRTC transport and the `datachannel` provider registration for the [P2P contract](../../../../../../VeroScriptP2P/Resources/Docs/Developer/en-US/index.md). Keep provider lifetime separate from peer and channel lifetime. Preserve the bounds on active channels, signals and receive queues when changing callbacks or teardown. The provider reads ICE settings from each peer's options.

Enable `VEROSCRIPT_BUILD_DATACHANNEL` for the native shared library. This also builds P2P and Network. The build uses the pinned libdatachannel tree and OpenSSL 3.0 or later, with media and WebSocket support disabled in libdatachannel. Keep the pinned inventory, patches and dependency licenses with the provider package. Request the CMake `Bindings` component for the matching Core build when assembling script bindings.

`VeroScriptP2PDirectTests` and `VeroScriptP2PTurnTests` cover loopback and local relay. Keep the SDK and installed-package consumer checks in the release review to exercise the real loader and dependency layout.

<!-- docs-navigation -->

---

[en-US](index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
