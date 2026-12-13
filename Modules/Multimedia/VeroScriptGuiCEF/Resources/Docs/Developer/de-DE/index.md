# Wartung von VeroScriptGuiCEF

## Quellcode-Verantwortung und Grenzen

Diese GUI-Erweiterung verwaltet `FCefViewWidget` ([`Public/VeroScriptGuiCef.h`](../../../../Public/VeroScriptGuiCef.h)), den Einstiegspunkt des dynamischen Moduls (`Private/VeroScriptGuiCefModule.cpp`, `PackageName = "vs-gui-cef"`), Skriptdeklarationen (`Resources/Scripts/GuiCEF/VeroScriptGuiCEF.vs`) und Binding-Metadaten (`Resources/Metadata/bindings.json`). Sie konsumiert `VeroScript::CEF` strikt über dessen öffentlichen Dienstvertrag, ohne rohe CEF-Header einzubinden.

## Build, Ziele und Verifikation

Gesteuert über `VEROSCRIPT_BUILD_GUI_CEF=OFF` (erfordert `VEROSCRIPT_BUILD_GUI=ON`), werden `VeroScriptGuiCEF` (`VeroScript::GuiCEF`) und `VeroScriptGuiCEFModule` (`VeroScript::GuiCEFModule`) gebaut. Installiert Bibliotheken, Header, Skripte, Metadaten und das exakt versionierte `VeroScriptGuiCEFConfig.cmake` unter der Komponente `VeroScriptGuiCEF`. Tests befinden sich in [`Resources/Tests/GuiCefTests.cpp`](../../../Tests/GuiCefTests.cpp) (`VeroScriptGuiCefTests`) und prüfen sowohl SDK- als auch Fallback-Pfade.

Gemeinsame Provider-Grenzen, Rebuild-Anforderungen, Verifikation und der Umgang mit rechtlichen Ressourcen werden in der [Multimedia-Wartung](../../../../../../../Resources/Docs/Developer/de-DE/multimedia.md) gepflegt.

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Benutzerhandbuch](../../User/de-DE/index.md)
- [Standards](../../../../../../../Resources/Docs/Standards/de-DE/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
