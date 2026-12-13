# Manutenzione di VeroScriptGuiWebView

## Proprietà del codice e confini

Questa estensione GUI detiene `FWebViewWidget` ([`Public/VeroScriptGuiWebView.h`](../../../../Public/VeroScriptGuiWebView.h)), il punto di ingresso del modulo dinamico (`Private/VeroScriptGuiWebViewModule.cpp`, `PackageName = "vs-gui-webview"`), le dichiarazioni script (`Resources/Scripts/GuiWebView/VeroScriptGuiWebView.vs`) e i metadati dei binding (`Resources/Metadata/bindings.json`). Deve rimanere indipendente a livello di linking da `VeroScriptWebViewBackend` e da tutti gli SDK WebView di piattaforma.

## Compilazione, target e verifica

Controllato da `VEROSCRIPT_BUILD_GUI_WEBVIEW=OFF` (richiede `VEROSCRIPT_BUILD_GUI=ON`), compila `VeroScriptGuiWebView` (`VeroScript::GuiWebView`) e `VeroScriptGuiWebViewModule` (`VeroScript::GuiWebViewModule`). Installa librerie, header, script, metadati e `VeroScriptGuiWebViewConfig.cmake` a versione esatta sotto il componente `VeroScriptGuiWebView`. I test risiedono in [`Resources/Tests/GuiWebViewTests.cpp`](../../../Tests/GuiWebViewTests.cpp) (`VeroScriptGuiWebViewTests`) e [`Resources/Tests/GuiExtensionsCombinedTests.cpp`](../../../Tests/GuiExtensionsCombinedTests.cpp) (`VeroScriptGuiExtensionsCombinedTests` quando tutte e tre le estensioni GUI sono abilitate).

I confini condivisi dei provider, i requisiti di ricompilazione, la verifica e la gestione delle risorse legali sono descritti in [Manutenzione multimediale](../../../../../../../Resources/Docs/Developer/it-IT/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Guida utente](../../User/it-IT/index.md)
- [Standard](../../../../../../../Resources/Docs/Standards/it-IT/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
