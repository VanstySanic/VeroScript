# Wartung von VeroScriptGuiWebView

## Quellcode-Verantwortung und Grenzen

Diese GUI-Erweiterung verwaltet `FWebViewWidget` ([`Public/VeroScriptGuiWebView.h`](../../../../Public/VeroScriptGuiWebView.h)), den Einstiegspunkt des dynamischen Moduls (`Private/VeroScriptGuiWebViewModule.cpp`, `PackageName = "vs-gui-webview"`), Skriptdeklarationen (`Resources/Scripts/GuiWebView/VeroScriptGuiWebView.vs`) und Binding-Metadaten (`Resources/Metadata/bindings.json`). Sie muss linkunabhängig von `VeroScriptWebViewBackend` und allen plattformspezifischen WebView-SDKs bleiben.

## Build, Ziele und Verifikation

Gesteuert über `VEROSCRIPT_BUILD_GUI_WEBVIEW=OFF` (erfordert `VEROSCRIPT_BUILD_GUI=ON`), werden `VeroScriptGuiWebView` (`VeroScript::GuiWebView`) und `VeroScriptGuiWebViewModule` (`VeroScript::GuiWebViewModule`) gebaut. Installiert Bibliotheken, Header, Skripte, Metadaten und das exakt versionierte `VeroScriptGuiWebViewConfig.cmake` unter der Komponente `VeroScriptGuiWebView`. Tests befinden sich in [`Resources/Tests/GuiWebViewTests.cpp`](../../../Tests/GuiWebViewTests.cpp) (`VeroScriptGuiWebViewTests`) sowie [`Resources/Tests/GuiExtensionsCombinedTests.cpp`](../../../Tests/GuiExtensionsCombinedTests.cpp) (`VeroScriptGuiExtensionsCombinedTests`, wenn alle drei GUI-Erweiterungen aktiviert sind).

Gemeinsame Provider-Grenzen, Rebuild-Anforderungen, Verifikation und der Umgang mit rechtlichen Ressourcen werden in der [Multimedia-Wartung](../../../../../../../Resources/Docs/Developer/de-DE/multimedia.md) gepflegt.

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Benutzerhandbuch](../../User/de-DE/index.md)
- [Standards](../../../../../../../Resources/Docs/Standards/de-DE/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
