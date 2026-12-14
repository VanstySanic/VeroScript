# Media GStreamer

## Utiliser le service

`VeroScript::Media::GStreamer` fournit le moteur `gstreamer` pour `VeroScript::Media` à l’aide d’un pipeline `playbin3` avec `videoconvert ! video/x-raw,format=RGBA ! appsink` et un bus de messages.

Appelez `ProbeRuntime()` pour consulter `FRuntimeDiagnostics` (présence du SDK, version GStreamer initialisée et greffons manquants), `CreateService(Options, Error)` pour instancier le service directement, ou `RegisterProvider()` pour enregistrer `gstreamer` dans `Media::GetGlobalProviderRegistry()`. `FProviderOptions` règle `AudioSinkElementName`, `AppSinkMaxBuffers` (3 par défaut) et `bSyncVideoToClock` (`true` par défaut). Si une session fournit un `IAudioOutputSink`, le PCM décodé est dirigé vers la sortie audio de l’hôte.

## SDK et intégration

```cmake
find_package(VeroScriptMediaGStreamer 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::MediaGStreamer)
```

Nom du paquet : `vs-media-gstreamer`. Activez avec `-DVEROSCRIPT_BUILD_MEDIA_GSTREAMER=ON` (`OFF` par défaut) et indiquez `-DVEROSCRIPT_GSTREAMER_ROOT=<path>` pour lier un SDK GStreamer isolé (ou utilisez `pkg-config` / les frameworks macOS). En l’absence de SDK GStreamer lors de la configuration, le module compile un mode de repli diagnostique (`VEROSCRIPT_GSTREAMER_HAS_SDK=0`) signalant clairement l’absence du SDK.

- [Media](../../../../../../VeroScriptMedia/Resources/Docs/User/fr-FR/index.md) · [GUI Media](../../../../../../VeroScriptGuiMedia/Resources/Docs/User/fr-FR/index.md)
- [Audio](../../../../../../VeroScriptAudio/Resources/Docs/User/fr-FR/index.md) · [GUI](../../../../../../VeroScriptGui/Resources/Docs/User/fr-FR/index.md)

## Prise en charge des plateformes et licences

Prend en charge Windows (MSVC `x86_64` / `arm64` / `x86` via `VEROSCRIPT_GSTREAMER_ROOT` ou `GSTREAMER_1_0_ROOT_MSVC_*`), Linux (`pkg-config`) et macOS (`pkg-config`, `/Library/Frameworks/GStreamer.framework`, Homebrew ou `VEROSCRIPT_GSTREAMER_ROOT`). Le code VeroScript est sous licence MIT (`LICENSE`). Le cœur et les greffons GStreamer relèvent principalement de la licence LGPL-2.1-or-later ; les applications distribuant des binaires GStreamer doivent respecter les licences de leur distribution (voir [`NOTICE.txt`](../../../../Resources/Licenses/NOTICE.txt)).

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/fr-FR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
