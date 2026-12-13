# Wartung von VeroScriptGuiMedia

## Quellcode-Verantwortung und Grenzen

Diese GUI-Erweiterung verwaltet `FMediaPlayerWidget` ([`Public/VeroScriptGuiMedia.h`](../../../../Public/VeroScriptGuiMedia.h)), den Einstiegspunkt des dynamischen Moduls (`Private/VeroScriptGuiMediaModule.cpp`, `PackageName = "vs-gui-media"`), Skriptdeklarationen (`Resources/Scripts/GuiMedia/VeroScriptGuiMedia.vs`) und Binding-Metadaten (`Resources/Metadata/bindings.json`). Sie muss linkunabhängig von `VeroScriptMediaGStreamer` und jedem anderen konkreten Media-Provider bleiben.

## Build, Ziele und Verifikation

Gesteuert über `VEROSCRIPT_BUILD_GUI_MEDIA=OFF` (erfordert `VEROSCRIPT_BUILD_GUI=ON`), werden `VeroScriptGuiMedia` (`VeroScript::GuiMedia`) und `VeroScriptGuiMediaModule` (`VeroScript::GuiMediaModule`) gebaut. Installiert Bibliotheken, Header, Skripte, Metadaten und das exakt versionierte `VeroScriptGuiMediaConfig.cmake` unter der Komponente `VeroScriptGuiMedia`. Tests befinden sich in [`Resources/Tests/GuiMediaTests.cpp`](../../../Tests/GuiMediaTests.cpp) (`VeroScriptGuiMediaTests`) und prüfen optional GStreamer, wenn `VeroScript::MediaGStreamer` ebenfalls aktiviert ist.

Gemeinsame Provider-Grenzen, Rebuild-Anforderungen, Verifikation und der Umgang mit rechtlichen Ressourcen werden in der [Multimedia-Wartung](../../../../../../../Resources/Docs/Developer/de-DE/multimedia.md) gepflegt.

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Benutzerhandbuch](../../User/de-DE/index.md)
- [Standards](../../../../../../../Resources/Docs/Standards/de-DE/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
