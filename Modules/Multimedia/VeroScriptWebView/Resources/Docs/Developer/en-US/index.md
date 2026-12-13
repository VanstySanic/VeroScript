# Maintaining VeroScriptWebView

## Source ownership and boundaries

This module owns the backend-independent WebView contract (`FNativeParentHost`, `FBounds`, `FCapabilities`, `FSessionEventGuard`, `ISession`, `IService`, and `FProviderRegistry`). Its public API is declared in [`Public/VeroScriptWebView.h`](../../../../Public/VeroScriptWebView.h) and must never link WebView2, WebKit, GTK, GUI, or Core.

## Build, targets, and verification

Built as static library `VeroScriptWebView` (`VeroScript::WebView`) behind `VEROSCRIPT_BUILD_WEBVIEW=OFF` (auto-enabled by `VEROSCRIPT_BUILD_WEBVIEW_BACKEND` or `VEROSCRIPT_BUILD_GUI_WEBVIEW`). Installs under component `VeroScriptWebView` with exact-version `VeroScriptWebViewConfig.cmake`. Contract tests live in [`Resources/Tests/WebViewContractTests.cpp`](../../../Tests/WebViewContractTests.cpp) (`VeroScriptWebViewContractTests`).

Shared provider boundaries, rebuild requirements, verification and legal-resource handling are maintained in [Multimedia maintenance](../../../../../../../Resources/Docs/Developer/en-US/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [User guide](../../User/en-US/index.md)
- [Standards](../../../../../../../Resources/Docs/Standards/en-US/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/en-US/index.md)

[en-US](index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
