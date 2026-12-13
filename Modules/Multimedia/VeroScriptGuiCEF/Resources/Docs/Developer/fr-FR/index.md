# Maintenance de VeroScriptGuiCEF

## Responsabilités et frontières du module

Cette extension GUI maintient `FCefViewWidget` ([`Public/VeroScriptGuiCef.h`](../../../../Public/VeroScriptGuiCef.h)), le module dynamique (`Private/VeroScriptGuiCefModule.cpp`, `PackageName = "vs-gui-cef"`), les scripts (`Resources/Scripts/GuiCEF/VeroScriptGuiCEF.vs`) et les métadonnées (`Resources/Metadata/bindings.json`). Elle utilise uniquement le contrat public de `VeroScript::CEF` sans inclure d’en-têtes CEF natifs.

## Compilation, cibles et vérification

Contrôlée par `VEROSCRIPT_BUILD_GUI_CEF=OFF` (exige `VEROSCRIPT_BUILD_GUI=ON`), compilant `VeroScriptGuiCEF` (`VeroScript::GuiCEF`) et `VeroScriptGuiCEFModule` (`VeroScript::GuiCEFModule`). Installée sous le composant `VeroScriptGuiCEF` avec `VeroScriptGuiCEFConfig.cmake`. Les tests se trouvent dans [`Resources/Tests/GuiCefTests.cpp`](../../../Tests/GuiCefTests.cpp) (`VeroScriptGuiCefTests`).

Les frontières communes des fournisseurs, les reconstructions requises, les vérifications et les ressources légales sont décrites dans [Maintenance multimédia](../../../../../../../Resources/Docs/Developer/fr-FR/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Guide utilisateur](../../User/fr-FR/index.md)
- [Standards](../../../../../../../Resources/Docs/Standards/fr-FR/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/fr-FR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
