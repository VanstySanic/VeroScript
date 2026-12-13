# WebView

## Use the service

`VeroScript::WebView` defines the backend-independent native WebView service contract (`webview` / `veroscript.webview` / `0.1.0`). Hosts select a provider via `WebView::GetGlobalProviderRegistry()` and attach sessions to a native parent handle (`FNativeParentHost` with `EHostHandleKind::Win32Hwnd`, `CocoaNSView`, or `GtkWidget`).

`ISession` covers `Navigate`, `Reload`, `Stop`, `GoBack`, `GoForward`, `PostMessageToPage`, `ExecuteScript`, `SetBounds` (with `FBounds::DisplayScale`), `SetVisible`, `Focus`, `NotifyParentClosing`, and `Close`. `FCapabilities` exposes platform constraints (including `bRequiresMainUiThread` and `bSupportsOverlayComposition`), while `FSessionEventGuard` enforces stale-navigation filtering and post-close callback suppression.

## SDK and integration

```cmake
find_package(VeroScriptWebView 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::WebView)
```

Package name: `vs-webview`. Enable with `-DVEROSCRIPT_BUILD_WEBVIEW=ON` (default `OFF`; auto-enabled when `VEROSCRIPT_BUILD_WEBVIEW_BACKEND=ON` or `VEROSCRIPT_BUILD_GUI_WEBVIEW=ON`). The native C++17 static library has no Core, GUI, or platform browser SDK dependency and can be used standalone.

- [WebView Backend](../../../../../Backend/VeroScriptWebViewBackend/Resources/Docs/User/en-US/index.md) · [GUI WebView](../../../../../VeroScriptGuiWebView/Resources/Docs/User/en-US/index.md)
- [CEF](../../../../../VeroScriptCEF/Resources/Docs/User/en-US/index.md) · [GUI](../../../../../VeroScriptGui/Resources/Docs/User/en-US/index.md)

## Platform support and licensing

Supported on all desktop C++17 platforms (Windows, macOS, Linux) as a pure contract and event-guard library. Concrete native browser embedding requires a registered provider such as `VeroScriptWebViewBackend`. Licensed under the MIT License (`LICENSE`); platform browser runtime terms are governed by the active backend.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/en-US/index.md)

[en-US](index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
