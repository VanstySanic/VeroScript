# GUI WebView

## Dienst verwenden

`VeroScript::Gui::WebViewExt` stellt `FWebViewWidget` (`WebView`) bereit, ein GUI-Bereichs-Widget, das eine native `VeroScript::WebView`-Kindansicht aufnimmt und an Layout-Grenzen sowie die Viewport-DPI-Skalierung anpasst.

Erstellen Sie Instanzen mit `FWebViewWidget::Create(Host, Options, Error)`, halten Sie die Geometrie über `SyncBoundsFromLayout` oder `ApplyBounds` synchron und steuern Sie Navigation sowie Nachrichtenübermittlung über `Navigate`, `Reload`, `Stop`, `GoBack`, `GoForward`, `PostMessageToPage`, `ExecuteScript`, `SetVisible` und `Focus`. Wenn modale Dialoge den Bereich auf Backends ohne Overlay-Komposition verdecken, blendet `SetModalOccluded(true)` die native Kindansicht bis zur Aufhebung aus, und `ReturnFocusToBaseGui` / `FocusFallbackTarget` geben den Tab-Fokus sauber an die Basis-GUI-Widgets zurück. Verwenden Sie in VeroScript-UI-Skripten (`VeroScriptGuiWebView.vs`) `VS::Gui::WebView::WebView`.

## SDK und Integration

```cmake
find_package(VeroScriptGuiWebView 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::GuiWebView)
```

Paketname: `vs-gui-webview`. Aktivieren Sie das Modul mit `-DVEROSCRIPT_BUILD_GUI=ON -DVEROSCRIPT_BUILD_GUI_WEBVIEW=ON` (Standard `OFF`; aktiviert automatisch `VeroScriptWebView`). Hängt ausschließlich von `VeroScript::Gui` und `VeroScript::WebView` ab und bleibt linkunabhängig von WebView2, WKWebView und WebKitGTK. Baut außerdem die dynamische GUI-Erweiterung `VeroScriptGuiWebViewModule` (`VeroScript::GuiWebViewModule`), die `veroscript_gui_extension_query` für `FGuiExtensionRegistry` exportiert.

- [WebView](../../../../../VeroScriptWebView/Resources/Docs/User/de-DE/index.md) · [WebView Backend](../../../../../Backend/VeroScriptWebViewBackend/Resources/Docs/User/de-DE/index.md)
- [GUI CEF](../../../../../VeroScriptGuiCEF/Resources/Docs/User/de-DE/index.md) · [GUI](../../../../../VeroScriptGui/Resources/Docs/User/de-DE/index.md)

## Plattformunterstützung und Lizenzierung

Unterstützt auf Desktop-Windows, macOS und Linux, sofern `VeroScriptGui` und `VeroScriptWebView` aktiviert sind. Natives Browser-Rendering erfordert einen registrierten `WebView::IService`-Provider (wie `VeroScriptWebViewBackend`) sowie einen gültigen `FNativeParentHost`. Der VeroScript-Code steht unter der MIT-Lizenz (`LICENSE`); plattformspezifische WebView-Hinweise gelten über `VeroScriptWebViewBackend`.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
