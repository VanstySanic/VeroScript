# Media GStreamer

## Use the service

`VeroScript::Media::GStreamer` supplies the `gstreamer` provider for `VeroScript::Media` using a `playbin3` pipeline with `videoconvert ! video/x-raw,format=RGBA ! appsink` and message-bus event handling.

Call `ProbeRuntime()` to inspect `FRuntimeDiagnostics` (SDK availability, initialized GStreamer version, and any missing plugins), `CreateService(Options, Error)` to instantiate a service directly, or `RegisterProvider()` to register `gstreamer` in `Media::GetGlobalProviderRegistry()`. `FProviderOptions` configures `AudioSinkElementName`, `AppSinkMaxBuffers` (default 3), and `bSyncVideoToClock` (default `true`). When a session supplies an `IAudioOutputSink`, decoded PCM is routed to the host sink instead of GStreamer’s default audio sink.

## SDK and integration

```cmake
find_package(VeroScriptMediaGStreamer 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::MediaGStreamer)
```

Package name: `vs-media-gstreamer`. Enable with `-DVEROSCRIPT_BUILD_MEDIA_GSTREAMER=ON` (default `OFF`) and supply `-DVEROSCRIPT_GSTREAMER_ROOT=<path>` to link against an isolated GStreamer SDK (or let `pkg-config` / macOS frameworks discover a system install). When no GStreamer SDK is present at configure time, the module builds a runtime-diagnostic fallback (`VEROSCRIPT_GSTREAMER_HAS_SDK=0`) that reports clear missing-SDK errors without breaking the build.

- [Media](../../../../../../VeroScriptMedia/Resources/Docs/User/en-US/index.md) · [GUI Media](../../../../../../VeroScriptGuiMedia/Resources/Docs/User/en-US/index.md)
- [Audio](../../../../../../VeroScriptAudio/Resources/Docs/User/en-US/index.md) · [GUI](../../../../../../VeroScriptGui/Resources/Docs/User/en-US/index.md)

## Platform support and licensing

Supports Windows (MSVC `x86_64` / `arm64` / `x86` via `VEROSCRIPT_GSTREAMER_ROOT` or `GSTREAMER_1_0_ROOT_MSVC_*`), Linux (`pkg-config`), and macOS (`pkg-config`, `/Library/Frameworks/GStreamer.framework`, Homebrew, or `VEROSCRIPT_GSTREAMER_ROOT`). VeroScript wrapper code is MIT-licensed (`LICENSE`). GStreamer core and plugins are primarily licensed under LGPL-2.1-or-later (with optional plugin sets under other open-source licenses); applications bundling GStreamer binaries must comply with the license terms of their chosen GStreamer distribution (see [`NOTICE.txt`](../../../../Resources/Licenses/NOTICE.txt)).

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/en-US/index.md)

[en-US](index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
