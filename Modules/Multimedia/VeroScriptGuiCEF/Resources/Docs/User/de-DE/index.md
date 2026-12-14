# GUI CEF

## Dienst verwenden

`VeroScript::Gui::CefExt` stellt `FCefViewWidget` (`CefView`) bereit und bettet einen Offscreen-`VeroScript::Cef`-Browser in einen GUI-Widget-Baum mit BGRA8-zu-RGBA8-Upload über `FExternalTextureSurface` und geclipptem `FPaintContext::DrawTexture` ein.

Erstellen Sie Instanzen mit `FCefViewWidget::Create(Host, Service, Options, Error)`, binden Sie ein Grafikgerät über `BindGraphicsDevice`, rufen Sie `SyncLayoutToSession` und `Synchronize` auf dem Owner-Thread auf und steuern Sie Navigation oder Skriptausführung über `Navigate`, `Reload`, `StopLoad`, `GoBack`, `GoForward`, `Resize`, `SetHidden`, `SetFocus`, `PostMessageToPage` und `ExecuteJavaScript`. Das Schließen eines `FCefViewWidget` verwirft verspätete Neuzeichnungen und Callbacks sauber, ohne benachbarte CEF-Ansichten zu beeinträchtigen. Verwenden Sie in VeroScript-UI-Skripten (`VeroScriptGuiCEF.vs`) `VS::Gui::Cef::CefView`.

## SDK und Integration

```cmake
find_package(VeroScriptGuiCEF 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::GuiCEF)
```

Paketname: `vs-gui-cef`. Aktivieren Sie das Modul mit `-DVEROSCRIPT_BUILD_GUI=ON -DVEROSCRIPT_BUILD_GUI_CEF=ON` (Standard `OFF`; aktiviert automatisch `VeroScriptCEF`). Linkt `VeroScript::Gui`, `VeroScript::CEF` und `VeroScript::Graphics` und baut die dynamische GUI-Erweiterung `VeroScriptGuiCEFModule` (`VeroScript::GuiCEFModule`), die `veroscript_gui_extension_query` für `FGuiExtensionRegistry` exportiert.

- [CEF](../../../../../VeroScriptCEF/Resources/Docs/User/de-DE/index.md) · [GUI WebView](../../../../../VeroScriptGuiWebView/Resources/Docs/User/de-DE/index.md)
- [GUI](../../../../../VeroScriptGui/Resources/Docs/User/de-DE/index.md)

## Plattformunterstützung und Lizenzierung

Unterstützt auf Desktop-Windows, macOS und Linux, sofern `VeroScriptGui` und `VeroScriptCEF` gebaut werden. Übergeben Sie `-DVEROSCRIPT_CEF_ROOT=<path>`, um Live-Chromium-Rendering zu aktivieren; ohne diese Angabe arbeitet der zugrunde liegende `VeroScriptCEF`-Dienst im Diagnose-Fallback-Modus. Der VeroScript-Code steht unter der MIT-Lizenz (`LICENSE`); Weiterverbreitungshinweise für CEF/Chromium gelten über `VeroScriptCEF`.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
