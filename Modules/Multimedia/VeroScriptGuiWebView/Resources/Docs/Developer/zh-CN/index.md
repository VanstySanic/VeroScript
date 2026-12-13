# 维护 VeroScriptGuiWebView

## 源码归属与模块边界

本 GUI 扩展维护 `FWebViewWidget`（[`Public/VeroScriptGuiWebView.h`](../../../../Public/VeroScriptGuiWebView.h)）、动态模块入口（`Private/VeroScriptGuiWebViewModule.cpp`，`PackageName = "vs-gui-webview"`）、脚本声明（`Resources/Scripts/GuiWebView/VeroScriptGuiWebView.vs`）与绑定元数据（`Resources/Metadata/bindings.json`）。链接期必须与 `VeroScriptWebViewBackend` 及所有平台 WebView SDK 保持独立。

## 构建、目标与验证

由 `VEROSCRIPT_BUILD_GUI_WEBVIEW=OFF` 控制（要求 `VEROSCRIPT_BUILD_GUI=ON`），构建 `VeroScriptGuiWebView`（`VeroScript::GuiWebView`）与 `VeroScriptGuiWebViewModule`（`VeroScript::GuiWebViewModule`）。安装组件为 `VeroScriptGuiWebView`，包含库、头文件、脚本、元数据与精确版本 `VeroScriptGuiWebViewConfig.cmake`。测试位于 [`Resources/Tests/GuiWebViewTests.cpp`](../../../Tests/GuiWebViewTests.cpp)（`VeroScriptGuiWebViewTests`）与 [`Resources/Tests/GuiExtensionsCombinedTests.cpp`](../../../Tests/GuiExtensionsCombinedTests.cpp)（当三项 GUI 扩展同时启用时运行 `VeroScriptGuiExtensionsCombinedTests`）。

共享的提供方边界、重编要求、验证流程和法务资源处理均在 [多媒体维护指南](../../../../../../../Resources/Docs/Developer/zh-CN/multimedia.md) 中维护。

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [用户文档](../../User/zh-CN/index.md)
- [开发规范](../../../../../../../Resources/Docs/Standards/zh-CN/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/zh-CN/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](index.md) · [zh-TW](../zh-TW/index.md)
