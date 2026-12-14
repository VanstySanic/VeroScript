# Media

## Use the service

`VeroScript::Media` defines the backend-independent media playback service contract (`media` / `veroscript.media` / `0.1.0`). Applications obtain a service from `Media::GetGlobalProviderRegistry()` (such as `gstreamer`) and create `ISession` instances with `FSessionOptions`.

Sessions manage `Load`, `Play`, `Pause`, `Seek`, `SetVolume`, `SetMuted`, and `Close`, delivering owned straight-alpha RGBA8 `FVideoFrame` payloads bounded to `MaxFrameWidth` / `MaxFrameHeight` (16,384) and `MaxFrameBytes` (128 MiB). Each frame separates `MediaPositionNanoseconds` from `PresentationTimestampNanoseconds` and carries a `SegmentGeneration` enforced by `FSessionDeliveryGuard` across a bounded frame queue (`MaxQueuedFrames` in 1..32). Hosts may optionally attach an `IAudioOutputSink` (`bUseHostAudioSink = true`) with `FAudioClockReading` for external audio playback and A/V clock synchronization.

## SDK and integration

```cmake
find_package(VeroScriptMedia 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Media)
```

Package name: `vs-media`. Enable in a root VeroScript build with `-DVEROSCRIPT_BUILD_MEDIA=ON` (default `OFF`; enabled automatically when `VEROSCRIPT_BUILD_MEDIA_GSTREAMER=ON` or `VEROSCRIPT_BUILD_GUI_MEDIA=ON`). The native C++17 static SDK has no Core or third-party media backend dependency and can be consumed standalone.

- [Media GStreamer](../../../../../Backend/VeroScriptMediaGStreamer/Resources/Docs/User/en-US/index.md) · [GUI Media](../../../../../VeroScriptGuiMedia/Resources/Docs/User/en-US/index.md)
- [Audio](../../../../../VeroScriptAudio/Resources/Docs/User/en-US/index.md) · [GUI](../../../../../VeroScriptGui/Resources/Docs/User/en-US/index.md)

## Platform support and licensing

Supported on all desktop C++17 platforms (Windows, macOS, Linux) as a pure contract and delivery-guard library. Actual codec/container decoding requires a registered provider such as `VeroScriptMediaGStreamer`. Licensed under the MIT License (`LICENSE`); third-party codec or pipeline obligations are governed by the chosen provider.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/en-US/index.md)

[en-US](index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
