# WebView Backend

## Dienst verwenden

`VeroScript::WebView::Backend` stellt den nativen Plattform-WebView-Provider für `VeroScript::WebView` bereit: `webview2` (Edge WebView2) unter Windows, `wkwebview` (`WKWebView`) unter macOS und `webkitgtk` (`WebKitGTK`) unter Linux.

Rufen Sie `ProbeNativeRuntime(BrowserExecutableFolder)` auf, um `FNativeRuntimeInfo` zu prüfen (unterstützte Plattform, Laufzeitverfügbarkeit, Provider-ID, erforderlicher Host-Handle-Typ, Laufzeitversion und Diagnoseinformationen). Verwenden Sie `CreateNativeService(Error, BrowserExecutableFolder)`, um den nativen Dienst direkt zu instanziieren, oder `RegisterNativeProvider()`, um ihn in `WebView::GetGlobalProviderRegistry()` zu registrieren.

## SDK und Integration

```cmake
find_package(VeroScriptWebViewBackend 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::WebViewBackend)
```

Paketname: `vs-webview-backend`. Aktivieren Sie das Modul mit `-DVEROSCRIPT_BUILD_WEBVIEW_BACKEND=ON` (Standard `OFF`). Übergeben Sie unter Windows `-DVEROSCRIPT_WEBVIEW2_ROOT=<path>` mit dem Pfad zu einem entpackten `Microsoft.Web.WebView2`-NuGet-Paket (`WebView2.h` und `WebView2LoaderStatic.lib`); unter macOS werden die System-Frameworks `Cocoa` und `WebKit` gelinkt; unter Linux werden `webkit2gtk-4.1` und `gtk+-3.0` über `pkg-config` ermittelt. Fehlt das Plattform-SDK unter Windows oder Linux, baut das Modul einen Diagnose-Fallback (`VEROSCRIPT_WEBVIEW2_HAS_SDK=0` / `VEROSCRIPT_WEBKITGTK_HAS_SDK=0`).

- [WebView](../../../../../../VeroScriptWebView/Resources/Docs/User/de-DE/index.md) · [GUI WebView](../../../../../../VeroScriptGuiWebView/Resources/Docs/User/de-DE/index.md)
- [CEF](../../../../../../VeroScriptCEF/Resources/Docs/User/de-DE/index.md) · [GUI](../../../../../../VeroScriptGui/Resources/Docs/User/de-DE/index.md)

## Plattformunterstützung und Lizenzierung

Windows erfordert einen Win32-STA-`HWND`-Eltern-Host und die Microsoft Edge WebView2 Runtime; macOS erfordert eine Cocoa-`NSView` auf dem Hauptthread; Linux erfordert einen GTK3-`GtkWidget`-Container mit `webkit2gtk-4.1`. Der VeroScript-Code steht unter der MIT-Lizenz (`LICENSE`). Das Microsoft Edge WebView2 SDK unterliegt den Microsoft WebView2 SDK License Terms ([`NOTICE.WebView2.txt`](../../../../Resources/Licenses/NOTICE.WebView2.txt)), und WebKitGTK / GTK+ 3 stehen unter LGPL-2.1-or-later sowie BSD-ähnlichen Lizenzen ([`NOTICE.WebKitGTK.txt`](../../../../Resources/Licenses/NOTICE.WebKitGTK.txt)).

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
