# WebView

## Dienst verwenden

`VeroScript::WebView` definiert den backendunabhängigen nativen WebView-Dienstvertrag (`webview` / `veroscript.webview` / `0.1.0`). Hosts wählen einen Provider über `WebView::GetGlobalProviderRegistry()` aus und hängen Sitzungen an ein natives Eltern-Handle an (`FNativeParentHost` mit `EHostHandleKind::Win32Hwnd`, `CocoaNSView` oder `GtkWidget`).

`ISession` umfasst `Navigate`, `Reload`, `Stop`, `GoBack`, `GoForward`, `PostMessageToPage`, `ExecuteScript`, `SetBounds` (mit `FBounds::DisplayScale`), `SetVisible`, `Focus`, `NotifyParentClosing` und `Close`. `FCapabilities` legt Plattformbeschränkungen offen (einschließlich `bRequiresMainUiThread` und `bSupportsOverlayComposition`), während `FSessionEventGuard` die Filterung veralteter Navigationen sowie die Unterdrückung von Callbacks nach dem Schließen durchsetzt.

## SDK und Integration

```cmake
find_package(VeroScriptWebView 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::WebView)
```

Paketname: `vs-webview`. Aktivieren Sie das Modul mit `-DVEROSCRIPT_BUILD_WEBVIEW=ON` (Standard `OFF`; wird automatisch aktiviert, wenn `VEROSCRIPT_BUILD_WEBVIEW_BACKEND=ON` oder `VEROSCRIPT_BUILD_GUI_WEBVIEW=ON`). Die native statische C++17-Bibliothek hat keine Abhängigkeit zu Core, GUI oder einem Plattform-Browser-SDK und kann eigenständig verwendet werden.

- [WebView Backend](../../../../../Backend/VeroScriptWebViewBackend/Resources/Docs/User/de-DE/index.md) · [GUI WebView](../../../../../VeroScriptGuiWebView/Resources/Docs/User/de-DE/index.md)
- [CEF](../../../../../VeroScriptCEF/Resources/Docs/User/de-DE/index.md) · [GUI](../../../../../VeroScriptGui/Resources/Docs/User/de-DE/index.md)

## Plattformunterstützung und Lizenzierung

Unterstützt auf allen Desktop-C++17-Plattformen (Windows, macOS, Linux) als reine Vertrags- und Event-Guard-Bibliothek. Die konkrete native Browser-Einbettung erfordert einen registrierten Provider wie `VeroScriptWebViewBackend`. Lizenziert unter der MIT-Lizenz (`LICENSE`); die Nutzungsbedingungen der Plattform-Browser-Laufzeit richten sich nach dem aktiven Backend.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
