# Maintenance de VeroScriptGuiWebView

## Responsabilités et frontières du module

Cette extension GUI maintient `FWebViewWidget` ([`Public/VeroScriptGuiWebView.h`](../../../../Public/VeroScriptGuiWebView.h)), le module dynamique (`Private/VeroScriptGuiWebViewModule.cpp`, `PackageName = "vs-gui-webview"`), les scripts (`Resources/Scripts/GuiWebView/VeroScriptGuiWebView.vs`) et les métadonnées (`Resources/Metadata/bindings.json`). Elle doit rester indépendante de `VeroScriptWebViewBackend` et de tout SDK WebView natif à l’édition de liens.

## Compilation, cibles et vérification

Contrôlée par `VEROSCRIPT_BUILD_GUI_WEBVIEW=OFF` (exige `VEROSCRIPT_BUILD_GUI=ON`), compilant `VeroScriptGuiWebView` (`VeroScript::GuiWebView`) et `VeroScriptGuiWebViewModule` (`VeroScript::GuiWebViewModule`). Installée sous le composant `VeroScriptGuiWebView` avec `VeroScriptGuiWebViewConfig.cmake`. Les tests se trouvent dans [`Resources/Tests/GuiWebViewTests.cpp`](../../../Tests/GuiWebViewTests.cpp) (`VeroScriptGuiWebViewTests`) et [`Resources/Tests/GuiExtensionsCombinedTests.cpp`](../../../Tests/GuiExtensionsCombinedTests.cpp) (`VeroScriptGuiExtensionsCombinedTests`).

Les frontières communes des fournisseurs, les reconstructions requises, les vérifications et les ressources légales sont décrites dans [Maintenance multimédia](../../../../../../../Resources/Docs/Developer/fr-FR/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Guide utilisateur](../../User/fr-FR/index.md)
- [Standards](../../../../../../../Resources/Docs/Standards/fr-FR/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/fr-FR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
