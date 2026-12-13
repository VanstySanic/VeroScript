# Media

## Utiliser le service

`VeroScript::Media` définit le contrat de service de lecture multimédia indépendant du moteur (`media` / `veroscript.media` / `0.1.0`). Les applications sélectionnent un fournisseur via `Media::GetGlobalProviderRegistry()` (par exemple `gstreamer`) puis créent des instances `ISession` avec `FSessionOptions`.

Les sessions gèrent `Load`, `Play`, `Pause`, `Seek`, `SetVolume`, `SetMuted` et `Close`, et livrent des trames vidéo RGBA8 à alpha droit (`FVideoFrame`) bornées à `MaxFrameWidth` / `MaxFrameHeight` (16 384) et `MaxFrameBytes` (128 Mio). Chaque trame distingue `MediaPositionNanoseconds` de `PresentationTimestampNanoseconds` et porte un `SegmentGeneration` contrôlé par `FSessionDeliveryGuard` sur une file bornée (`MaxQueuedFrames` de 1 à 32). L’hôte peut aussi injecter un `IAudioOutputSink` (`bUseHostAudioSink = true`) avec `FAudioClockReading` pour la sortie PCM et la synchronisation d’horloge audio/vidéo.

## SDK et intégration

```cmake
find_package(VeroScriptMedia 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Media)
```

Nom du paquet : `vs-media`. Activez le module dans une compilation racine avec `-DVEROSCRIPT_BUILD_MEDIA=ON` (`OFF` par défaut ; activé automatiquement si `VEROSCRIPT_BUILD_MEDIA_GSTREAMER=ON` ou `VEROSCRIPT_BUILD_GUI_MEDIA=ON`). Le SDK natif C++17 statique ne dépend ni de Core ni d’un moteur multimédia tiers et s’utilise de manière autonome.

- [Media GStreamer](../../../../../Backend/VeroScriptMediaGStreamer/Resources/Docs/User/fr-FR/index.md) · [GUI Media](../../../../../VeroScriptGuiMedia/Resources/Docs/User/fr-FR/index.md)
- [Audio](../../../../../VeroScriptAudio/Resources/Docs/User/fr-FR/index.md) · [GUI](../../../../../VeroScriptGui/Resources/Docs/User/fr-FR/index.md)

## Prise en charge des plateformes et licences

Pris en charge sur toutes les plateformes de bureau C++17 (Windows, macOS, Linux) en tant que bibliothèque de contrat et de garde de livraison. Le décodage effectif des conteneurs et codecs exige un fournisseur enregistré tel que `VeroScriptMediaGStreamer`. Distribué sous licence MIT (`LICENSE`) ; les obligations liées aux codecs tiers dépendent du fournisseur choisi.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/fr-FR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
