# Maintenance de VeroScriptGuiMedia

## Responsabilités et frontières du module

Cette extension GUI maintient `FMediaPlayerWidget` ([`Public/VeroScriptGuiMedia.h`](../../../../Public/VeroScriptGuiMedia.h)), le module dynamique (`Private/VeroScriptGuiMediaModule.cpp`, `PackageName = "vs-gui-media"`), les scripts (`Resources/Scripts/GuiMedia/VeroScriptGuiMedia.vs`) et les métadonnées (`Resources/Metadata/bindings.json`). Elle doit rester indépendante de `VeroScriptMediaGStreamer` à l’édition de liens.

## Compilation, cibles et vérification

Contrôlée par `VEROSCRIPT_BUILD_GUI_MEDIA=OFF` (exige `VEROSCRIPT_BUILD_GUI=ON`), compilant `VeroScriptGuiMedia` (`VeroScript::GuiMedia`) et `VeroScriptGuiMediaModule` (`VeroScript::GuiMediaModule`). Installée sous le composant `VeroScriptGuiMedia` avec `VeroScriptGuiMediaConfig.cmake`. Les tests se trouvent dans [`Resources/Tests/GuiMediaTests.cpp`](../../../Tests/GuiMediaTests.cpp) (`VeroScriptGuiMediaTests`).

Les frontières communes des fournisseurs, les reconstructions requises, les vérifications et les ressources légales sont décrites dans [Maintenance multimédia](../../../../../../../Resources/Docs/Developer/fr-FR/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Guide utilisateur](../../User/fr-FR/index.md)
- [Standards](../../../../../../../Resources/Docs/Standards/fr-FR/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/fr-FR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
