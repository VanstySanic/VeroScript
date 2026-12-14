# GUI CEF

## Uso del servizio

`VeroScript::Gui::CefExt` fornisce `FCefViewWidget` (`CefView`), che incorpora un browser off-screen `VeroScript::Cef` dentro un albero di widget GUI con caricamento BGRA8-to-RGBA8 tramite `FExternalTextureSurface` e `FPaintContext::DrawTexture` con clipping.

Creare istanze con `FCefViewWidget::Create(Host, Service, Options, Error)`, associare un dispositivo grafico tramite `BindGraphicsDevice`, chiamare `SyncLayoutToSession` e `Synchronize` sul thread proprietario e controllare navigazione o scripting con `Navigate`, `Reload`, `StopLoad`, `GoBack`, `GoForward`, `Resize`, `SetHidden`, `SetFocus`, `PostMessageToPage` ed `ExecuteJavaScript`. La chiusura di un `FCefViewWidget` scarta in modo pulito i repaint e le callback tardivi senza interrompere le viste CEF sorelle. Negli script UI VeroScript (`VeroScriptGuiCEF.vs`), usare `VS::Gui::Cef::CefView`.

## SDK e integrazione

```cmake
find_package(VeroScriptGuiCEF 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::GuiCEF)
```

Nome del pacchetto: `vs-gui-cef`. Abilitare con `-DVEROSCRIPT_BUILD_GUI=ON -DVEROSCRIPT_BUILD_GUI_CEF=ON` (predefinito `OFF`; abilita automaticamente `VeroScriptCEF`). Collega `VeroScript::Gui`, `VeroScript::CEF` e `VeroScript::Graphics`, e compila l’estensione GUI dinamica `VeroScriptGuiCEFModule` (`VeroScript::GuiCEFModule`) che esporta `veroscript_gui_extension_query` per `FGuiExtensionRegistry`.

- [CEF](../../../../../VeroScriptCEF/Resources/Docs/User/it-IT/index.md) · [GUI WebView](../../../../../VeroScriptGuiWebView/Resources/Docs/User/it-IT/index.md)
- [GUI](../../../../../VeroScriptGui/Resources/Docs/User/it-IT/index.md)

## Supporto piattaforme e licenze

Supportato su desktop Windows, macOS e Linux dove sono compilati `VeroScriptGui` e `VeroScriptCEF`. Passare `-DVEROSCRIPT_CEF_ROOT=<path>` per abilitare il rendering Chromium live; senza di esso, il servizio `VeroScriptCEF` sottostante opera in modalità fallback diagnostico. Il codice VeroScript è distribuito con licenza MIT (`LICENSE`); gli avvisi di ridistribuzione CEF/Chromium si applicano tramite `VeroScriptCEF`.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
