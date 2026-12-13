# 维护 VeroScriptMedia

## 源码归属与模块边界

本模块维护后端无关的媒体播放契约（`IService`、`ISession`、`FVideoFrame`、`IAudioOutputSink`、`FSessionDeliveryGuard` 与 `FProviderRegistry`）。公开接口声明于 [`Public/VeroScriptMedia.h`](../../../../Public/VeroScriptMedia.h)，不得引入 GStreamer、FFmpeg、GUI 或 Core 依赖，以确保提供方与界面扩展保持解耦。

## 构建、目标与验证

构建为静态库 `VeroScriptMedia`（`VeroScript::Media`），通过 `VEROSCRIPT_BUILD_MEDIA` 开关控制（默认 `OFF`，启用 `VEROSCRIPT_BUILD_MEDIA_GSTREAMER` 或 `VEROSCRIPT_BUILD_GUI_MEDIA` 时自动加入）。安装组件为 `VeroScriptMedia`，导出精确版本 `VeroScriptMediaConfig.cmake`。契约测试位于 [`Resources/Tests/MediaContractTests.cpp`](../../../Tests/MediaContractTests.cpp)（`VeroScriptMediaContractTests`）。

共享的提供方边界、重编要求、验证流程和法务资源处理均在 [多媒体维护指南](../../../../../../../Resources/Docs/Developer/zh-CN/multimedia.md) 中维护。

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [用户文档](../../User/zh-CN/index.md)
- [开发规范](../../../../../../../Resources/Docs/Standards/zh-CN/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/zh-CN/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](index.md) · [zh-TW](../zh-TW/index.md)
