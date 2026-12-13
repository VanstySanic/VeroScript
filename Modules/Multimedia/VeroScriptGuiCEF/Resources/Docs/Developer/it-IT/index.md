# Manutenzione di VeroScriptGuiCEF

## Proprietà del codice e confini

Questa estensione GUI detiene `FCefViewWidget` ([`Public/VeroScriptGuiCef.h`](../../../../Public/VeroScriptGuiCef.h)), il punto di ingresso del modulo dinamico (`Private/VeroScriptGuiCefModule.cpp`, `PackageName = "vs-gui-cef"`), le dichiarazioni script (`Resources/Scripts/GuiCEF/VeroScriptGuiCEF.vs`) e i metadati dei binding (`Resources/Metadata/bindings.json`). Consuma `VeroScript::CEF` esclusivamente tramite il suo contratto di servizio pubblico senza includere header CEF grezzi.

## Compilazione, target e verifica

Controllato da `VEROSCRIPT_BUILD_GUI_CEF=OFF` (richiede `VEROSCRIPT_BUILD_GUI=ON`), compila `VeroScriptGuiCEF` (`VeroScript::GuiCEF`) e `VeroScriptGuiCEFModule` (`VeroScript::GuiCEFModule`). Installa librerie, header, script, metadati e `VeroScriptGuiCEFConfig.cmake` a versione esatta sotto il componente `VeroScriptGuiCEF`. I test risiedono in [`Resources/Tests/GuiCefTests.cpp`](../../../Tests/GuiCefTests.cpp) (`VeroScriptGuiCefTests`) e verificano sia il percorso SDK sia il percorso di fallback.

I confini condivisi dei provider, i requisiti di ricompilazione, la verifica e la gestione delle risorse legali sono descritti in [Manutenzione multimediale](../../../../../../../Resources/Docs/Developer/it-IT/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Guida utente](../../User/it-IT/index.md)
- [Standard](../../../../../../../Resources/Docs/Standards/it-IT/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
