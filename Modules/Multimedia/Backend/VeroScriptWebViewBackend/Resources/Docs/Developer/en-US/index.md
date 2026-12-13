# Maintaining VeroScriptWebViewBackend

## Source ownership and boundaries

This backend module owns the platform WebView implementations: `Private/VeroScriptWebViewWin32.cpp` (WebView2), `Private/VeroScriptWebViewMacOS.mm` (WKWebView, Objective-C++17 with ARC), and `Private/VeroScriptWebViewLinux.cpp` (WebKitGTK). Its public surface is declared in [`Public/VeroScriptWebViewBackend.h`](../../../../Public/VeroScriptWebViewBackend.h), keeping all platform headers private.

## Build, targets, and verification

Controlled by `VEROSCRIPT_BUILD_WEBVIEW_BACKEND=OFF`, building static library `VeroScriptWebViewBackend` (`VeroScript::WebViewBackend`, linking `VeroScript::WebView`). Probes `VEROSCRIPT_WEBVIEW2_ROOT` (selecting `x64`/`arm64`/`x86` `WebView2LoaderStatic.lib`) on Windows and `pkg-config` (`webkit2gtk-4.1`, `gtk+-3.0`) on Linux, with clean diagnostic fallbacks when absent. Installs under component `VeroScriptWebViewBackend` along with `NOTICE.WebView2.txt` and `NOTICE.WebKitGTK.txt`. Tests live in [`Resources/Tests/WebViewBackendTests.cpp`](../../../Tests/WebViewBackendTests.cpp) (`VeroScriptWebViewBackendTests`).

Shared provider boundaries, rebuild requirements, verification and legal-resource handling are maintained in [Multimedia maintenance](../../../../../../../../Resources/Docs/Developer/en-US/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [User guide](../../User/en-US/index.md)
- [Standards](../../../../../../../../Resources/Docs/Standards/en-US/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/Developer/en-US/index.md)

[en-US](index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
