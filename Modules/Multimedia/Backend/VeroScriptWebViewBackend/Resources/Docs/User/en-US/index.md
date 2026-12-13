# WebView Backend

## Use the service

`VeroScript::WebView::Backend` provides the native platform WebView provider for `VeroScript::WebView`: `webview2` (Edge WebView2) on Windows, `wkwebview` (`WKWebView`) on macOS, and `webkitgtk` (`WebKitGTK`) on Linux.

Call `ProbeNativeRuntime(BrowserExecutableFolder)` to inspect `FNativeRuntimeInfo` (supported platform, runtime availability, provider ID, required host handle kind, runtime version, and diagnostics). Use `CreateNativeService(Error, BrowserExecutableFolder)` to instantiate the native service directly or `RegisterNativeProvider()` to register it in `WebView::GetGlobalProviderRegistry()`.

## SDK and integration

```cmake
find_package(VeroScriptWebViewBackend 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::WebViewBackend)
```

Package name: `vs-webview-backend`. Enable with `-DVEROSCRIPT_BUILD_WEBVIEW_BACKEND=ON` (default `OFF`). On Windows, pass `-DVEROSCRIPT_WEBVIEW2_ROOT=<path>` pointing to an extracted `Microsoft.Web.WebView2` NuGet package (`WebView2.h` and `WebView2LoaderStatic.lib`); on macOS it links the system `Cocoa` and `WebKit` frameworks; on Linux it discovers `webkit2gtk-4.1` and `gtk+-3.0` via `pkg-config`. When the platform SDK is absent on Windows or Linux, the module builds a diagnostic fallback (`VEROSCRIPT_WEBVIEW2_HAS_SDK=0` / `VEROSCRIPT_WEBKITGTK_HAS_SDK=0`).

- [WebView](../../../../../../VeroScriptWebView/Resources/Docs/User/en-US/index.md) · [GUI WebView](../../../../../../VeroScriptGuiWebView/Resources/Docs/User/en-US/index.md)
- [CEF](../../../../../../VeroScriptCEF/Resources/Docs/User/en-US/index.md) · [GUI](../../../../../../VeroScriptGui/Resources/Docs/User/en-US/index.md)

## Platform support and licensing

Windows requires a Win32 STA `HWND` parent host and the Microsoft Edge WebView2 Runtime; macOS requires a Cocoa main-thread `NSView`; Linux requires a GTK3 `GtkWidget` container with `webkit2gtk-4.1`. VeroScript code is MIT-licensed (`LICENSE`). Microsoft Edge WebView2 SDK is governed by the Microsoft WebView2 SDK License Terms ([`NOTICE.WebView2.txt`](../../../../Resources/Licenses/NOTICE.WebView2.txt)), and WebKitGTK / GTK+ 3 are licensed under LGPL-2.1-or-later and BSD-style licenses ([`NOTICE.WebKitGTK.txt`](../../../../Resources/Licenses/NOTICE.WebKitGTK.txt)).

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/en-US/index.md)

[en-US](index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
