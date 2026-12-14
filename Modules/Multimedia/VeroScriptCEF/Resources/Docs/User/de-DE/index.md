# CEF

## Dienst verwenden

`VeroScript::Cef` stellt einen Offscreen-Browserdienst auf Basis des Chromium Embedded Framework (CEF) (`cef` / `veroscript.cef` / `0.1.0`) bereit, ohne ein natives Kindfenster zu benötigen.

Verwenden Sie `FBrowserService::ProbeRuntime(Config)`, um die Verfügbarkeit der Helper-Programmdatei und der CEF-Ressourcen zu prüfen, rufen Sie anschließend `Initialize(Config, Error)` auf, treiben Sie `DoMessageLoopWork()` an (mit `OnScheduleMessagePumpWork` für Leerlauf-Aufweckungen) und erstellen Sie `IBrowserSession`-Instanzen über `CreateSession(Options, Error)`. Sitzungen liefern eigene BGRA8-`FPaintFrame`-Puffer mit `DirtyRects` und `DeviceScaleFactor` und unterstützen `Navigate`, `Reload`, `StopLoad`, `GoBack`, `GoForward`, `Resize`, `SetHidden`, `SetFocus`, `PostMessageToPage`, `ExecuteJavaScript` sowie die Weiterleitung von Maus-, Mausrad- und Tastatureingaben.

## SDK und Integration

```cmake
find_package(VeroScriptCEF 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::CEF)
```

Paketname: `vs-cef`. Aktivieren Sie das Modul mit `-DVEROSCRIPT_BUILD_CEF=ON` (Standard `OFF`; automatisch aktiviert, wenn `VEROSCRIPT_BUILD_GUI_CEF=ON`) und verweisen Sie `-DVEROSCRIPT_CEF_ROOT=<path>` auf eine isolierte CEF-Binärdistribution. Baut `VeroScript::CEF` und die Subprozess-Programmdatei `VeroScriptCefHelper` (wobei CEF-Laufzeitbinärdateien und `Resources/` neben dem Helper bereitgestellt werden). Ohne `VEROSCRIPT_CEF_ROOT` baut das Modul einen Diagnose-Fallback (`VEROSCRIPT_CEF_HAS_SDK=0`).

- [GUI CEF](../../../../../VeroScriptGuiCEF/Resources/Docs/User/de-DE/index.md) · [WebView](../../../../../VeroScriptWebView/Resources/Docs/User/de-DE/index.md)
- [GUI](../../../../../VeroScriptGui/Resources/Docs/User/de-DE/index.md)

## Plattformunterstützung und Lizenzierung

Unterstützt Desktop-Windows (`Release/libcef.lib`), macOS (`Release/Chromium Embedded Framework.framework`) und Linux (`Release/libcef.so`). Der VeroScript-Code steht unter der MIT-Lizenz (`LICENSE`). CEF steht unter der BSD-3-Clause-Lizenz und bündelt Chromium sowie Drittanbieter-Komponenten; Anwendungen, die CEF-Laufzeitbinärdateien ausliefern, müssen die CEF-Datei `LICENSE.txt` sowie die Chromium-Danksagungen und -Hinweise ihrer gewählten CEF-Distribution beifügen (siehe [`NOTICE.txt`](../../../../Resources/Licenses/NOTICE.txt)).

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
