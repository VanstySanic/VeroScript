# Media GStreamer

## 使用服务

`VeroScript::Media::GStreamer` 基于 `playbin3` 管线、消息总线与 `videoconvert ! video/x-raw,format=RGBA ! appsink`，为 `VeroScript::Media` 提供 `gstreamer` 媒体提供方。

可调用 `ProbeRuntime()` 获取 `FRuntimeDiagnostics`（检查 SDK 编译状态、已初始化的 GStreamer 版本与缺失插件），通过 `CreateService(Options, Error)` 直接创建服务，或调用 `RegisterProvider()` 注册到 `Media::GetGlobalProviderRegistry()`。`FProviderOptions` 支持配置 `AudioSinkElementName`、`AppSinkMaxBuffers`（默认 3）和 `bSyncVideoToClock`（默认 `true`）。当会话提供 `IAudioOutputSink` 时，解码后的 PCM 音频会路由至宿主音频接收端。

## SDK 与集成

```cmake
find_package(VeroScriptMediaGStreamer 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::MediaGStreamer)
```

包名：`vs-media-gstreamer`。通过 `-DVEROSCRIPT_BUILD_MEDIA_GSTREAMER=ON`（默认 `OFF`）启用，并可通过 `-DVEROSCRIPT_GSTREAMER_ROOT=<path>` 指定隔离的 GStreamer SDK（Linux/macOS 亦支持 `pkg-config` 与系统框架探测）。配置时未找到 GStreamer SDK 时，模块会以运行时诊断回退模式构建（`VEROSCRIPT_GSTREAMER_HAS_SDK=0`），在不破坏构建的前提下返回清晰的缺失诊断。

- [Media](../../../../../../VeroScriptMedia/Resources/Docs/User/zh-CN/index.md) · [GUI Media](../../../../../../VeroScriptGuiMedia/Resources/Docs/User/zh-CN/index.md)
- [Audio](../../../../../../VeroScriptAudio/Resources/Docs/User/zh-CN/index.md) · [GUI](../../../../../../VeroScriptGui/Resources/Docs/User/zh-CN/index.md)

## 平台支持与许可

支持 Windows（通过 `VEROSCRIPT_GSTREAMER_ROOT` 或 `GSTREAMER_1_0_ROOT_MSVC_*` 适配 MSVC `x86_64` / `arm64` / `x86`）、Linux（`pkg-config`）与 macOS（`pkg-config`、`/Library/Frameworks/GStreamer.framework`、Homebrew 或 `VEROSCRIPT_GSTREAMER_ROOT`）。VeroScript 封装代码采用 MIT 许可（`LICENSE`）。GStreamer 核心与插件主要采用 LGPL-2.1-or-later（部分可选插件集适用其他开源许可）；随应用分发 GStreamer 二进制时须遵守所选 GStreamer 发行版的许可条款（详见 [`NOTICE.txt`](../../../../Resources/Licenses/NOTICE.txt)）。

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/zh-CN/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](index.md) · [zh-TW](../zh-TW/index.md)
