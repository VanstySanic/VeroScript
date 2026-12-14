# GUI WebView

## Use the service

`VeroScript::Gui::WebViewExt` provides `FWebViewWidget` (`WebView`), a GUI region widget hosting a native `VeroScript::WebView` child view aligned to layout bounds and viewport DPI scale.

Create instances with `FWebViewWidget::Create(Host, Options, Error)`, keep geometry synchronized with `SyncBoundsFromLayout` or `ApplyBounds`, and control navigation and messaging with `Navigate`, `Reload`, `Stop`, `GoBack`, `GoForward`, `PostMessageToPage`, `ExecuteScript`, `SetVisible`, and `Focus`. When modal dialogs occlude the region on backends without overlay composition, `SetModalOccluded(true)` hides the native child view until cleared, and `ReturnFocusToBaseGui` / `FocusFallbackTarget` hand Tab focus back to base GUI widgets cleanly. In VeroScript UI scripts (`VeroScriptGuiWebView.vs`), use `VS::Gui::WebView::WebView`.

## SDK and integration

```cmake
find_package(VeroScriptGuiWebView 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::GuiWebView)
```

Package name: `vs-gui-webview`. Enable with `-DVEROSCRIPT_BUILD_GUI=ON -DVEROSCRIPT_BUILD_GUI_WEBVIEW=ON` (default `OFF`; automatically enables `VeroScriptWebView`). Depends only on `VeroScript::Gui` and `VeroScript::WebView`, remaining link-independent of WebView2, WKWebView, and WebKitGTK. Also builds the dynamic GUI extension `VeroScriptGuiWebViewModule` (`VeroScript::GuiWebViewModule`) exporting `veroscript_gui_extension_query` for `FGuiExtensionRegistry`.

- [WebView](../../../../../VeroScriptWebView/Resources/Docs/User/en-US/index.md) · [WebView Backend](../../../../../Backend/VeroScriptWebViewBackend/Resources/Docs/User/en-US/index.md)
- [GUI CEF](../../../../../VeroScriptGuiCEF/Resources/Docs/User/en-US/index.md) · [GUI](../../../../../VeroScriptGui/Resources/Docs/User/en-US/index.md)

## Platform support and licensing

Supported on desktop Windows, macOS, and Linux where `VeroScriptGui` and `VeroScriptWebView` are enabled. Native browser rendering requires a registered `WebView::IService` provider (such as `VeroScriptWebViewBackend`) and a valid `FNativeParentHost`. VeroScript code is MIT-licensed (`LICENSE`); platform WebView notices apply via `VeroScriptWebViewBackend`.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/en-US/index.md)

[en-US](index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
