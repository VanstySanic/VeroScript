# Wartung von VeroScriptCEF

## Quellcode-Verantwortung und Grenzen

Dieses Modul verwaltet den Offscreen-CEF-Dienst (`FBrowserService`, `IBrowserSession`, `FPaintFrame`) sowie den Subprozess-Einstiegspunkt (`Private/VeroScriptCefHelperMain.cpp`). Seine öffentliche API ist in [`Public/VeroScriptCef.h`](../../../../Public/VeroScriptCef.h) deklariert, wobei sämtliche CEF-Header und `libcef_dll_wrapper` (`VeroScriptCefWrapper`, kompiliert mit C++20 und passender Host-CRT) privat im Modul bleiben.

## Build, Ziele und Verifikation

Gesteuert über `VEROSCRIPT_BUILD_CEF=OFF` (automatisch aktiviert durch `VEROSCRIPT_BUILD_GUI_CEF=ON`) und `-DVEROSCRIPT_CEF_ROOT=<path>`. Installiert `VeroScriptCEF`, `VeroScriptCefHelper`, optional `VeroScriptCefWrapper`, bereitgestellte CEF-Laufzeit/Ressourcen sowie `Resources/Licenses/NOTICE.txt` (`licenses/CEF`) unter der Komponente `VeroScriptCEF`. Tests befinden sich in [`Resources/Tests/CefTests.cpp`](../../../Tests/CefTests.cpp) (`VeroScriptCefTests`) und laufen sowohl in SDK- als auch in Diagnose-Fallback-Builds.

Gemeinsame Provider-Grenzen, Rebuild-Anforderungen, Verifikation und der Umgang mit rechtlichen Ressourcen werden in der [Multimedia-Wartung](../../../../../../../Resources/Docs/Developer/de-DE/multimedia.md) gepflegt.

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Benutzerhandbuch](../../User/de-DE/index.md)
- [Standards](../../../../../../../Resources/Docs/Standards/de-DE/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
