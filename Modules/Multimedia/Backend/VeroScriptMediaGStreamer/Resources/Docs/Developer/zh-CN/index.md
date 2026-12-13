# 维护 VeroScriptMediaGStreamer

## 源码归属与模块边界

本后端模块维护 `VeroScript::Media` 的 `gstreamer` 实现。公开接口声明于 [`Public/VeroScriptMediaGStreamer.h`](../../../../Public/VeroScriptMediaGStreamer.h)，所有 GStreamer 头文件与库均私有隔离于 `Private/VeroScriptMediaGStreamer.cpp`。SDK 探测依次检查 `VEROSCRIPT_GSTREAMER_ROOT`、Windows `GSTREAMER_1_0_ROOT_MSVC_{X86_64,ARM64,X86}`、`pkg-config` 以及 macOS Framework / Homebrew 前缀。

## 构建、目标与验证

由 `VEROSCRIPT_BUILD_MEDIA_GSTREAMER=OFF` 控制，构建静态库 `VeroScriptMediaGStreamer`（`VeroScript::MediaGStreamer`，链接 `VeroScript::Media`），同时兼容 SDK 模式（`VEROSCRIPT_GSTREAMER_HAS_SDK=1`）与诊断回退模式（`0`）。安装组件为 `VeroScriptMediaGStreamer`，同时安装 `Resources/Licenses/NOTICE.txt`（至 `licenses/GStreamer`）。测试位于 [`Resources/Tests/MediaGStreamerTests.cpp`](../../../Tests/MediaGStreamerTests.cpp)（`VeroScriptMediaGStreamerTests`）。

共享的提供方边界、重编要求、验证流程和法务资源处理均在 [多媒体维护指南](../../../../../../../../Resources/Docs/Developer/zh-CN/multimedia.md) 中维护。

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [用户文档](../../User/zh-CN/index.md)
- [开发规范](../../../../../../../../Resources/Docs/Standards/zh-CN/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/Developer/zh-CN/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](index.md) · [zh-TW](../zh-TW/index.md)
