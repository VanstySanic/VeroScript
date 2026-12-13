# Manutenzione di VeroScriptGuiMedia

## Proprietà del codice e confini

Questa estensione GUI detiene `FMediaPlayerWidget` ([`Public/VeroScriptGuiMedia.h`](../../../../Public/VeroScriptGuiMedia.h)), il punto di ingresso del modulo dinamico (`Private/VeroScriptGuiMediaModule.cpp`, `PackageName = "vs-gui-media"`), le dichiarazioni script (`Resources/Scripts/GuiMedia/VeroScriptGuiMedia.vs`) e i metadati dei binding (`Resources/Metadata/bindings.json`). Deve rimanere indipendente a livello di linking da `VeroScriptMediaGStreamer` e da qualsiasi altro provider multimediale concreto.

## Compilazione, target e verifica

Controllato da `VEROSCRIPT_BUILD_GUI_MEDIA=OFF` (richiede `VEROSCRIPT_BUILD_GUI=ON`), compila `VeroScriptGuiMedia` (`VeroScript::GuiMedia`) e `VeroScriptGuiMediaModule` (`VeroScript::GuiMediaModule`). Installa librerie, header, script, metadati e `VeroScriptGuiMediaConfig.cmake` a versione esatta sotto il componente `VeroScriptGuiMedia`. I test risiedono in [`Resources/Tests/GuiMediaTests.cpp`](../../../Tests/GuiMediaTests.cpp) (`VeroScriptGuiMediaTests`), verificando opzionalmente GStreamer quando è abilitato anche `VeroScript::MediaGStreamer`.

I confini condivisi dei provider, i requisiti di ricompilazione, la verifica e la gestione delle risorse legali sono descritti in [Manutenzione multimediale](../../../../../../../Resources/Docs/Developer/it-IT/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Guida utente](../../User/it-IT/index.md)
- [Standard](../../../../../../../Resources/Docs/Standards/it-IT/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
