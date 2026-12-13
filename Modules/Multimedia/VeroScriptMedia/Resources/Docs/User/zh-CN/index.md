# Media

## 使用服务

`VeroScript::Media` 定义了与后端无关的媒体播放服务契约（`media` / `veroscript.media` / `0.1.0`）。应用通过 `Media::GetGlobalProviderRegistry()` 获取提供方（例如 `gstreamer`），并使用 `FSessionOptions` 创建 `ISession` 会话。

会话管理 `Load`、`Play`、`Pause`、`Seek`、`SetVolume`、`SetMuted` 与 `Close` 生命周期，交付受 `MaxFrameWidth` / `MaxFrameHeight`（16,384）和 `MaxFrameBytes`（128 MiB）限制的自持有直通 Alpha RGBA8 `FVideoFrame`。每帧将 `MediaPositionNanoseconds` 与 `PresentationTimestampNanoseconds` 分离，并由 `FSessionDeliveryGuard` 在有界帧队列（`MaxQueuedFrames` 范围 1..32）中执行 `SegmentGeneration` 世代隔离与关闭后回调抑制。宿主还可按需挂载 `IAudioOutputSink`（`bUseHostAudioSink = true`）与 `FAudioClockReading`，实现外部 PCM 音频输出与音画时钟同步。

## SDK 与集成

```cmake
find_package(VeroScriptMedia 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Media)
```

包名：`vs-media`。在根构建中通过 `-DVEROSCRIPT_BUILD_MEDIA=ON` 启用（默认 `OFF`；启用 `VEROSCRIPT_BUILD_MEDIA_GSTREAMER=ON` 或 `VEROSCRIPT_BUILD_GUI_MEDIA=ON` 时自动开启）。该原生 C++17 静态 SDK 不依赖 Core 或任何第三方媒体后端，可独立集成。

- [Media GStreamer](../../../../../Backend/VeroScriptMediaGStreamer/Resources/Docs/User/zh-CN/index.md) · [GUI Media](../../../../../VeroScriptGuiMedia/Resources/Docs/User/zh-CN/index.md)
- [Audio](../../../../../VeroScriptAudio/Resources/Docs/User/zh-CN/index.md) · [GUI](../../../../../VeroScriptGui/Resources/Docs/User/zh-CN/index.md)

## 平台支持与许可

作为纯契约与交付守卫库，支持 Windows、macOS 与 Linux 等桌面 C++17 平台。实际封装与编解码需配合已注册的提供方（如 `VeroScriptMediaGStreamer`）。本模块采用 MIT 许可（`LICENSE`）；第三方编解码器或管线许可义务由所选提供方决定。

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/zh-CN/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](index.md) · [zh-TW](../zh-TW/index.md)
