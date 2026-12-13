# 维护 VeroScriptWebView

## 源码归属与模块边界

本模块维护后端无关的 WebView 契约（`FNativeParentHost`、`FBounds`、`FCapabilities`、`FSessionEventGuard`、`ISession`、`IService` 与 `FProviderRegistry`）。公开接口声明于 [`Public/VeroScriptWebView.h`](../../../../Public/VeroScriptWebView.h)，绝不链接 WebView2、WebKit、GTK、GUI 或 Core。

## 构建、目标与验证

由 `VEROSCRIPT_BUILD_WEBVIEW=OFF` 控制（启用 `VEROSCRIPT_BUILD_WEBVIEW_BACKEND` 或 `VEROSCRIPT_BUILD_GUI_WEBVIEW` 时自动开启），构建为静态库 `VeroScriptWebView`（`VeroScript::WebView`）。安装组件为 `VeroScriptWebView`，导出精确版本 `VeroScriptWebViewConfig.cmake`。契约测试位于 [`Resources/Tests/WebViewContractTests.cpp`](../../../Tests/WebViewContractTests.cpp)（`VeroScriptWebViewContractTests`）。

共享的提供方边界、重编要求、验证流程和法务资源处理均在 [多媒体维护指南](../../../../../../../Resources/Docs/Developer/zh-CN/multimedia.md) 中维护。

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [用户文档](../../User/zh-CN/index.md)
- [开发规范](../../../../../../../Resources/Docs/Standards/zh-CN/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/zh-CN/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](index.md) · [zh-TW](../zh-TW/index.md)
