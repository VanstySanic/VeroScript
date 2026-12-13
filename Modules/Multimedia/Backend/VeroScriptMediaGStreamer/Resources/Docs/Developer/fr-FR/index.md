# Maintenance de VeroScriptMediaGStreamer

## Responsabilités et frontières du module

Ce module backend maintient l’implémentation `gstreamer` de `VeroScript::Media`. Sa surface publique est déclarée dans [`Public/VeroScriptMediaGStreamer.h`](../../../../Public/VeroScriptMediaGStreamer.h) et tous les en-têtes/bibliothèques GStreamer restent privés à `Private/VeroScriptMediaGStreamer.cpp`. La détection du SDK sonde `VEROSCRIPT_GSTREAMER_ROOT`, les variables Windows `GSTREAMER_1_0_ROOT_MSVC_{X86_64,ARM64,X86}`, `pkg-config` et les préfixes macOS.

## Compilation, cibles et vérification

Compilé en bibliothèque statique `VeroScriptMediaGStreamer` (`VeroScript::MediaGStreamer`, liée à `VeroScript::Media`) via `VEROSCRIPT_BUILD_MEDIA_GSTREAMER=OFF`, en mode SDK (`VEROSCRIPT_GSTREAMER_HAS_SDK=1`) ou repli diagnostique (`0`). Installé sous le composant `VeroScriptMediaGStreamer` avec `Resources/Licenses/NOTICE.txt` (`licenses/GStreamer`). Les tests se trouvent dans [`Resources/Tests/MediaGStreamerTests.cpp`](../../../Tests/MediaGStreamerTests.cpp) (`VeroScriptMediaGStreamerTests`).

Les frontières communes des fournisseurs, les reconstructions requises, les vérifications et les ressources légales sont décrites dans [Maintenance multimédia](../../../../../../../../Resources/Docs/Developer/fr-FR/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Guide utilisateur](../../User/fr-FR/index.md)
- [Standards](../../../../../../../../Resources/Docs/Standards/fr-FR/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/Developer/fr-FR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
