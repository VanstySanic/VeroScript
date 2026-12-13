# GUI WebView

## Usar el servicio

`VeroScript::Gui::WebViewExt` proporciona `FWebViewWidget` (`WebView`), un widget de región GUI que aloja una vista hija nativa `VeroScript::WebView` alineada con los límites de disposición y la escala DPI del viewport.

Crea instancias con `FWebViewWidget::Create(Host, Options, Error)`, mantén sincronizada la geometría con `SyncBoundsFromLayout` o `ApplyBounds`, y controla la navegación y mensajería con `Navigate`, `Reload`, `Stop`, `GoBack`, `GoForward`, `PostMessageToPage`, `ExecuteScript`, `SetVisible` y `Focus`. Cuando los diálogos modales ocultan la región en backends sin composición superpuesta, `SetModalOccluded(true)` oculta la vista hija nativa hasta que se desactive, y `ReturnFocusToBaseGui` / `FocusFallbackTarget` devuelven limpiamente el foco de Tab a los widgets base de GUI. En scripts de interfaz de usuario de VeroScript (`VeroScriptGuiWebView.vs`), utiliza `VS::Gui::WebView::WebView`.

## SDK e integración

```cmake
find_package(VeroScriptGuiWebView 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::GuiWebView)
```

Nombre del paquete: `vs-gui-webview`. Habilítalo con `-DVEROSCRIPT_BUILD_GUI=ON -DVEROSCRIPT_BUILD_GUI_WEBVIEW=ON` (valor predeterminado `OFF`; habilita automáticamente `VeroScriptWebView`). Depende solo de `VeroScript::Gui` y `VeroScript::WebView`, permaneciendo independiente en el enlazado de WebView2, WKWebView y WebKitGTK. También compila la extensión dinámica de GUI `VeroScriptGuiWebViewModule` (`VeroScript::GuiWebViewModule`) que exporta `veroscript_gui_extension_query` para `FGuiExtensionRegistry`.

- [WebView](../../../../../VeroScriptWebView/Resources/Docs/User/es-ES/index.md) · [WebView Backend](../../../../../Backend/VeroScriptWebViewBackend/Resources/Docs/User/es-ES/index.md)
- [GUI CEF](../../../../../VeroScriptGuiCEF/Resources/Docs/User/es-ES/index.md) · [GUI](../../../../../VeroScriptGui/Resources/Docs/User/es-ES/index.md)

## Compatibilidad de plataformas y licencias

Compatible con Windows, macOS y Linux de escritorio donde estén habilitados `VeroScriptGui` y `VeroScriptWebView`. El renderizado nativo de navegador requiere un proveedor `WebView::IService` registrado (como `VeroScriptWebViewBackend`) y un `FNativeParentHost` válido. El código de VeroScript tiene licencia MIT (`LICENSE`); los avisos de WebView de plataforma se aplican mediante `VeroScriptWebViewBackend`.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
