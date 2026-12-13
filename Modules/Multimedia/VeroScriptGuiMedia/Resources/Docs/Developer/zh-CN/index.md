# 维护 VeroScriptGuiMedia

## 源码归属与模块边界

本 GUI 扩展维护 `FMediaPlayerWidget`（[`Public/VeroScriptGuiMedia.h`](../../../../Public/VeroScriptGuiMedia.h)）、动态模块入口（`Private/VeroScriptGuiMediaModule.cpp`，`PackageName = "vs-gui-media"`）、脚本声明（`Resources/Scripts/GuiMedia/VeroScriptGuiMedia.vs`）与绑定元数据（`Resources/Metadata/bindings.json`）。链接期必须与 `VeroScriptMediaGStreamer` 等具体媒体提供方保持独立。

## 构建、目标与验证

由 `VEROSCRIPT_BUILD_GUI_MEDIA=OFF` 控制（要求 `VEROSCRIPT_BUILD_GUI=ON`），构建 `VeroScriptGuiMedia`（`VeroScript::GuiMedia`）与 `VeroScriptGuiMediaModule`（`VeroScript::GuiMediaModule`）。安装组件为 `VeroScriptGuiMedia`，包含库、头文件、脚本、元数据与精确版本 `VeroScriptGuiMediaConfig.cmake`。测试位于 [`Resources/Tests/GuiMediaTests.cpp`](../../../Tests/GuiMediaTests.cpp)（`VeroScriptGuiMediaTests`）。

共享的提供方边界、重编要求、验证流程和法务资源处理均在 [多媒体维护指南](../../../../../../../Resources/Docs/Developer/zh-CN/multimedia.md) 中维护。

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [用户文档](../../User/zh-CN/index.md)
- [开发规范](../../../../../../../Resources/Docs/Standards/zh-CN/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/zh-CN/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](index.md) · [zh-TW](../zh-TW/index.md)
