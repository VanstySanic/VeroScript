# CEF

## Uso del servizio

`VeroScript::Cef` fornisce un servizio browser Chromium Embedded Framework (CEF) off-screen (`cef` / `veroscript.cef` / `0.1.0`) senza richiedere una finestra figlia nativa.

Usare `FBrowserService::ProbeRuntime(Config)` per verificare la disponibilità dell’eseguibile helper e delle risorse CEF, quindi chiamare `Initialize(Config, Error)`, guidare `DoMessageLoopWork()` (con `OnScheduleMessagePumpWork` per i risvegli in inattività) e creare istanze `IBrowserSession` con `CreateSession(Options, Error)`. Le sessioni consegnano buffer BGRA8 `FPaintFrame` di proprietà con `DirtyRects` e `DeviceScaleFactor`, supportano `Navigate`, `Reload`, `StopLoad`, `GoBack`, `GoForward`, `Resize`, `SetHidden`, `SetFocus`, `PostMessageToPage`, `ExecuteJavaScript` e l’inoltro degli input di mouse, rotella e tastiera.

## SDK e integrazione

```cmake
find_package(VeroScriptCEF 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::CEF)
```

Nome del pacchetto: `vs-cef`. Abilitare con `-DVEROSCRIPT_BUILD_CEF=ON` (predefinito `OFF`; abilitato automaticamente quando `VEROSCRIPT_BUILD_GUI_CEF=ON`) e puntare `-DVEROSCRIPT_CEF_ROOT=<path>` a una distribuzione binaria CEF isolata. Compila `VeroScript::CEF` e l’eseguibile sottoprocesso `VeroScriptCefHelper` (preparando i binari runtime CEF e `Resources/` accanto all’helper). Senza `VEROSCRIPT_CEF_ROOT`, il modulo compila un fallback diagnostico (`VEROSCRIPT_CEF_HAS_SDK=0`).

- [GUI CEF](../../../../../VeroScriptGuiCEF/Resources/Docs/User/it-IT/index.md) · [WebView](../../../../../VeroScriptWebView/Resources/Docs/User/it-IT/index.md)
- [GUI](../../../../../VeroScriptGui/Resources/Docs/User/it-IT/index.md)

## Supporto piattaforme e licenze

Supporta desktop Windows (`Release/libcef.lib`), macOS (`Release/Chromium Embedded Framework.framework`) e Linux (`Release/libcef.so`). Il codice VeroScript è distribuito con licenza MIT (`LICENSE`). CEF è distribuito con licenza BSD 3-Clause e include Chromium e componenti di terze parti; le applicazioni che distribuiscono binari runtime CEF devono includere `LICENSE.txt` di CEF e i crediti/avvisi di Chromium della distribuzione CEF scelta (vedere [`NOTICE.txt`](../../../../Resources/Licenses/NOTICE.txt)).

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
