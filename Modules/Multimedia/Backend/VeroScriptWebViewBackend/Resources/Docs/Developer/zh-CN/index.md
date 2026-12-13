# 维护 VeroScriptWebViewBackend

## 源码归属与模块边界

本后端模块维护各平台原生 WebView 实现：`Private/VeroScriptWebViewWin32.cpp`（WebView2）、`Private/VeroScriptWebViewMacOS.mm`（WKWebView，Objective-C++17 ARC）与 `Private/VeroScriptWebViewLinux.cpp`（WebKitGTK）。公开接口声明于 [`Public/VeroScriptWebViewBackend.h`](../../../../Public/VeroScriptWebViewBackend.h)，所有平台头文件均私有隔离。

## 构建、目标与验证

由 `VEROSCRIPT_BUILD_WEBVIEW_BACKEND=OFF` 控制，构建静态库 `VeroScriptWebViewBackend`（`VeroScript::WebViewBackend`，链接 `VeroScript::WebView`）。Windows 探测 `VEROSCRIPT_WEBVIEW2_ROOT`（按架构选择 `WebView2LoaderStatic.lib`），Linux 通过 `pkg-config` 探测 `webkit2gtk-4.1` 与 `gtk+-3.0`，缺失时均平滑回退。安装组件 `VeroScriptWebViewBackend` 同时安装 `NOTICE.WebView2.txt` 与 `NOTICE.WebKitGTK.txt`；测试位于 [`Resources/Tests/WebViewBackendTests.cpp`](../../../Tests/WebViewBackendTests.cpp)（`VeroScriptWebViewBackendTests`）。

共享的提供方边界、重编要求、验证流程和法务资源处理均在 [多媒体维护指南](../../../../../../../../Resources/Docs/Developer/zh-CN/multimedia.md) 中维护。

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [用户文档](../../User/zh-CN/index.md)
- [开发规范](../../../../../../../../Resources/Docs/Standards/zh-CN/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/Developer/zh-CN/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](index.md) · [zh-TW](../zh-TW/index.md)
