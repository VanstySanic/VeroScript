# WebView

## Usar el servicio

`VeroScript::WebView` define el contrato del servicio nativo de WebView independiente del backend (`webview` / `veroscript.webview` / `0.1.0`). Los hosts seleccionan un proveedor mediante `WebView::GetGlobalProviderRegistry()` y adjuntan sesiones a un identificador padre nativo (`FNativeParentHost` con `EHostHandleKind::Win32Hwnd`, `CocoaNSView` o `GtkWidget`).

`ISession` cubre `Navigate`, `Reload`, `Stop`, `GoBack`, `GoForward`, `PostMessageToPage`, `ExecuteScript`, `SetBounds` (con `FBounds::DisplayScale`), `SetVisible`, `Focus`, `NotifyParentClosing` y `Close`. `FCapabilities` expone restricciones de plataforma (incluidas `bRequiresMainUiThread` y `bSupportsOverlayComposition`), mientras que `FSessionEventGuard` aplica el filtrado de navegaciones obsoletas y la supresión de devoluciones de llamada tras el cierre.

## SDK e integración

```cmake
find_package(VeroScriptWebView 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::WebView)
```

Nombre del paquete: `vs-webview`. Habilítalo con `-DVEROSCRIPT_BUILD_WEBVIEW=ON` (valor predeterminado `OFF`; habilitado automáticamente cuando `VEROSCRIPT_BUILD_WEBVIEW_BACKEND=ON` o `VEROSCRIPT_BUILD_GUI_WEBVIEW=ON`). La biblioteca estática nativa de C++17 no tiene dependencias de Core, GUI ni SDK de navegadores de plataforma y puede usarse de forma independiente.

- [WebView Backend](../../../../../Backend/VeroScriptWebViewBackend/Resources/Docs/User/es-ES/index.md) · [GUI WebView](../../../../../VeroScriptGuiWebView/Resources/Docs/User/es-ES/index.md)
- [CEF](../../../../../VeroScriptCEF/Resources/Docs/User/es-ES/index.md) · [GUI](../../../../../VeroScriptGui/Resources/Docs/User/es-ES/index.md)

## Compatibilidad de plataformas y licencias

Compatible con todas las plataformas C++17 de escritorio (Windows, macOS, Linux) como biblioteca pura de contrato y guarda de eventos. La incrustación concreta de navegadores nativos requiere un proveedor registrado como `VeroScriptWebViewBackend`. Con licencia MIT (`LICENSE`); los términos del entorno de ejecución del navegador de plataforma se rigen por el backend activo.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
