# WebView Backend

## Usar el servicio

`VeroScript::WebView::Backend` proporciona el proveedor nativo de WebView por plataforma para `VeroScript::WebView`: `webview2` (Edge WebView2) en Windows, `wkwebview` (`WKWebView`) en macOS y `webkitgtk` (`WebKitGTK`) en Linux.

Llama a `ProbeNativeRuntime(BrowserExecutableFolder)` para inspeccionar `FNativeRuntimeInfo` (plataforma compatible, disponibilidad del entorno de ejecución, ID del proveedor, tipo de identificador de host requerido, versión del entorno de ejecución y diagnósticos). Utiliza `CreateNativeService(Error, BrowserExecutableFolder)` para instanciar el servicio nativo directamente o `RegisterNativeProvider()` para registrarlo en `WebView::GetGlobalProviderRegistry()`.

## SDK e integración

```cmake
find_package(VeroScriptWebViewBackend 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::WebViewBackend)
```

Nombre del paquete: `vs-webview-backend`. Habilítalo con `-DVEROSCRIPT_BUILD_WEBVIEW_BACKEND=ON` (valor predeterminado `OFF`). En Windows, pasa `-DVEROSCRIPT_WEBVIEW2_ROOT=<path>` apuntando a un paquete NuGet `Microsoft.Web.WebView2` extraído (`WebView2.h` y `WebView2LoaderStatic.lib`); en macOS enlaza los frameworks del sistema `Cocoa` y `WebKit`; en Linux descubre `webkit2gtk-4.1` y `gtk+-3.0` mediante `pkg-config`. Cuando falta el SDK de la plataforma en Windows o Linux, el módulo compila una reserva de diagnóstico (`VEROSCRIPT_WEBVIEW2_HAS_SDK=0` / `VEROSCRIPT_WEBKITGTK_HAS_SDK=0`).

- [WebView](../../../../../../VeroScriptWebView/Resources/Docs/User/es-ES/index.md) · [GUI WebView](../../../../../../VeroScriptGuiWebView/Resources/Docs/User/es-ES/index.md)
- [CEF](../../../../../../VeroScriptCEF/Resources/Docs/User/es-ES/index.md) · [GUI](../../../../../../VeroScriptGui/Resources/Docs/User/es-ES/index.md)

## Compatibilidad de plataformas y licencias

Windows requiere un host padre Win32 STA `HWND` y Microsoft Edge WebView2 Runtime; macOS requiere una vista `NSView` de Cocoa en el hilo principal; Linux requiere un contenedor GTK3 `GtkWidget` con `webkit2gtk-4.1`. El código de VeroScript tiene licencia MIT (`LICENSE`). El SDK de Microsoft Edge WebView2 se rige por los Términos de Licencia del SDK de Microsoft WebView2 ([`NOTICE.WebView2.txt`](../../../../Resources/Licenses/NOTICE.WebView2.txt)), y WebKitGTK / GTK+ 3 tienen licencia LGPL-2.1-or-later y licencias estilo BSD ([`NOTICE.WebKitGTK.txt`](../../../../Resources/Licenses/NOTICE.WebKitGTK.txt)).

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
