# Media

## Dienst verwenden

`VeroScript::Media` definiert den backendunabhängigen Dienstvertrag für die Medienwiedergabe (`media` / `veroscript.media` / `0.1.0`). Anwendungen beziehen einen Dienst über `Media::GetGlobalProviderRegistry()` (etwa `gstreamer`) und erstellen `ISession`-Instanzen mit `FSessionOptions`.

Sitzungen verwalten `Load`, `Play`, `Pause`, `Seek`, `SetVolume`, `SetMuted` und `Close` und liefern eigene Straight-Alpha-RGBA8-`FVideoFrame`-Nutzdaten, begrenzt auf `MaxFrameWidth` / `MaxFrameHeight` (16.384) sowie `MaxFrameBytes` (128 MiB). Jedes Frame trennt `MediaPositionNanoseconds` von `PresentationTimestampNanoseconds` und trägt eine `SegmentGeneration`, die durch `FSessionDeliveryGuard` über eine begrenzte Frame-Warteschlange (`MaxQueuedFrames` in 1..32) durchgesetzt wird. Hosts können optional einen `IAudioOutputSink` (`bUseHostAudioSink = true`) mit `FAudioClockReading` für externe Audiowiedergabe und A/V-Taktsynchronisation anhängen.

## SDK und Integration

```cmake
find_package(VeroScriptMedia 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Media)
```

Paketname: `vs-media`. Aktivieren Sie das Modul in einem Root-VeroScript-Build mit `-DVEROSCRIPT_BUILD_MEDIA=ON` (Standard `OFF`; wird automatisch aktiviert, wenn `VEROSCRIPT_BUILD_MEDIA_GSTREAMER=ON` oder `VEROSCRIPT_BUILD_GUI_MEDIA=ON`). Das native statische C++17-SDK hat keine Abhängigkeit zu Core oder einem Drittanbieter-Medien-Backend und kann eigenständig verwendet werden.

- [Media GStreamer](../../../../../Backend/VeroScriptMediaGStreamer/Resources/Docs/User/de-DE/index.md) · [GUI Media](../../../../../VeroScriptGuiMedia/Resources/Docs/User/de-DE/index.md)
- [Audio](../../../../../VeroScriptAudio/Resources/Docs/User/de-DE/index.md) · [GUI](../../../../../VeroScriptGui/Resources/Docs/User/de-DE/index.md)

## Plattformunterstützung und Lizenzierung

Unterstützt auf allen Desktop-C++17-Plattformen (Windows, macOS, Linux) als reine Vertrags- und Delivery-Guard-Bibliothek. Die eigentliche Codec-/Container-Decodierung erfordert einen registrierten Provider wie `VeroScriptMediaGStreamer`. Lizenziert unter der MIT-Lizenz (`LICENSE`); Verpflichtungen für Drittanbieter-Codecs oder -Pipelines richten sich nach dem gewählten Provider.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
