# Maintenance de VeroScriptCEF

## Responsabilités et frontières du module

Ce module maintient le service CEF hors écran (`FBrowserService`, `IBrowserSession`, `FPaintFrame`) et le sous-processus (`Private/VeroScriptCefHelperMain.cpp`). Sa surface publique est déclarée dans [`Public/VeroScriptCef.h`](../../../../Public/VeroScriptCef.h), gardant les en-têtes CEF et `VeroScriptCefWrapper` (C++20, même CRT que l’hôte) strictement privés.

## Compilation, cibles et vérification

Contrôlé par `VEROSCRIPT_BUILD_CEF=OFF` (activé automatiquement par `VEROSCRIPT_BUILD_GUI_CEF=ON`) et `-DVEROSCRIPT_CEF_ROOT=<path>`. Installe `VeroScriptCEF`, `VeroScriptCefHelper`, `VeroScriptCefWrapper` (si SDK présent), les ressources CEF et `Resources/Licenses/NOTICE.txt` (`licenses/CEF`) sous le composant `VeroScriptCEF`. Les tests se trouvent dans [`Resources/Tests/CefTests.cpp`](../../../Tests/CefTests.cpp) (`VeroScriptCefTests`).

Les frontières communes des fournisseurs, les reconstructions requises, les vérifications et les ressources légales sont décrites dans [Maintenance multimédia](../../../../../../../Resources/Docs/Developer/fr-FR/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Guide utilisateur](../../User/fr-FR/index.md)
- [Standards](../../../../../../../Resources/Docs/Standards/fr-FR/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/fr-FR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
