# Maintenance de VeroScriptMedia

## Responsabilités et frontières du module

Ce module maintient le contrat de lecture multimédia indépendant du moteur (`IService`, `ISession`, `FVideoFrame`, `IAudioOutputSink`, `FSessionDeliveryGuard` et `FProviderRegistry`). Sa surface publique est déclarée dans [`Public/VeroScriptMedia.h`](../../../../Public/VeroScriptMedia.h) et doit rester exempte de toute dépendance GStreamer, FFmpeg, GUI ou Core afin de préserver le découplage.

## Compilation, cibles et vérification

Compilé en bibliothèque statique `VeroScriptMedia` (`VeroScript::Media`), activable par `VEROSCRIPT_BUILD_MEDIA=OFF` (activé automatiquement par `VEROSCRIPT_BUILD_MEDIA_GSTREAMER` ou `VEROSCRIPT_BUILD_GUI_MEDIA`). Installé sous le composant `VeroScriptMedia` avec `VeroScriptMediaConfig.cmake` à version exacte. Les tests de contrat se trouvent dans [`Resources/Tests/MediaContractTests.cpp`](../../../Tests/MediaContractTests.cpp) (`VeroScriptMediaContractTests`).

Les frontières communes des fournisseurs, les reconstructions requises, les vérifications et les ressources légales sont décrites dans [Maintenance multimédia](../../../../../../../Resources/Docs/Developer/fr-FR/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Guide utilisateur](../../User/fr-FR/index.md)
- [Standards](../../../../../../../Resources/Docs/Standards/fr-FR/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/fr-FR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
