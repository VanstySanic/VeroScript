# WebView Backend

## Uso del servizio

`VeroScript::WebView::Backend` fornisce il provider WebView nativo di piattaforma per `VeroScript::WebView`: `webview2` (Edge WebView2) su Windows, `wkwebview` (`WKWebView`) su macOS e `webkitgtk` (`WebKitGTK`) su Linux.

Chiamare `ProbeNativeRuntime(BrowserExecutableFolder)` per ispezionare `FNativeRuntimeInfo` (piattaforma supportata, disponibilità del runtime, ID provider, tipo di handle host richiesto, versione del runtime e diagnostica). Usare `CreateNativeService(Error, BrowserExecutableFolder)` per istanziare direttamente il servizio nativo oppure `RegisterNativeProvider()` per registrarlo in `WebView::GetGlobalProviderRegistry()`.

## SDK e integrazione

```cmake
find_package(VeroScriptWebViewBackend 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::WebViewBackend)
```

Nome del pacchetto: `vs-webview-backend`. Abilitare con `-DVEROSCRIPT_BUILD_WEBVIEW_BACKEND=ON` (predefinito `OFF`). Su Windows, passare `-DVEROSCRIPT_WEBVIEW2_ROOT=<path>` puntando a un pacchetto NuGet `Microsoft.Web.WebView2` estratto (`WebView2.h` e `WebView2LoaderStatic.lib`); su macOS collega i framework di sistema `Cocoa` e `WebKit`; su Linux rileva `webkit2gtk-4.1` e `gtk+-3.0` tramite `pkg-config`. Quando l’SDK di piattaforma è assente su Windows o Linux, il modulo compila un fallback diagnostico (`VEROSCRIPT_WEBVIEW2_HAS_SDK=0` / `VEROSCRIPT_WEBKITGTK_HAS_SDK=0`).

- [WebView](../../../../../../VeroScriptWebView/Resources/Docs/User/it-IT/index.md) · [GUI WebView](../../../../../../VeroScriptGuiWebView/Resources/Docs/User/it-IT/index.md)
- [CEF](../../../../../../VeroScriptCEF/Resources/Docs/User/it-IT/index.md) · [GUI](../../../../../../VeroScriptGui/Resources/Docs/User/it-IT/index.md)

## Supporto piattaforme e licenze

Windows richiede un host genitore Win32 STA `HWND` e Microsoft Edge WebView2 Runtime; macOS richiede una `NSView` Cocoa sul thread principale; Linux richiede un contenitore GTK3 `GtkWidget` con `webkit2gtk-4.1`. Il codice VeroScript è distribuito con licenza MIT (`LICENSE`). Microsoft Edge WebView2 SDK è regolato dai Microsoft WebView2 SDK License Terms ([`NOTICE.WebView2.txt`](../../../../Resources/Licenses/NOTICE.WebView2.txt)), mentre WebKitGTK / GTK+ 3 sono distribuiti sotto licenze LGPL-2.1-or-later e BSD-style ([`NOTICE.WebKitGTK.txt`](../../../../Resources/Licenses/NOTICE.WebKitGTK.txt)).

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
