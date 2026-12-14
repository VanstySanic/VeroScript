# Media

## Uso del servizio

`VeroScript::Media` definisce il contratto del servizio di riproduzione multimediale indipendente dal backend (`media` / `veroscript.media` / `0.1.0`). Le applicazioni ottengono un servizio da `Media::GetGlobalProviderRegistry()` (come `gstreamer`) e creano istanze `ISession` con `FSessionOptions`.

Le sessioni gestiscono `Load`, `Play`, `Pause`, `Seek`, `SetVolume`, `SetMuted` e `Close`, consegnando payload `FVideoFrame` RGBA8 di proprietà con canale alfa non premoltiplicato limitati a `MaxFrameWidth` / `MaxFrameHeight` (16.384) e `MaxFrameBytes` (128 MiB). Ogni frame separa `MediaPositionNanoseconds` da `PresentationTimestampNanoseconds` e porta una `SegmentGeneration` applicata da `FSessionDeliveryGuard` su una coda di frame limitata (`MaxQueuedFrames` in 1..32). Gli host possono collegare opzionalmente un `IAudioOutputSink` (`bUseHostAudioSink = true`) con `FAudioClockReading` per la riproduzione audio esterna e la sincronizzazione del clock A/V.

## SDK e integrazione

```cmake
find_package(VeroScriptMedia 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Media)
```

Nome del pacchetto: `vs-media`. Abilitare in una build radice VeroScript con `-DVEROSCRIPT_BUILD_MEDIA=ON` (predefinito `OFF`; abilitato automaticamente quando `VEROSCRIPT_BUILD_MEDIA_GSTREAMER=ON` o `VEROSCRIPT_BUILD_GUI_MEDIA=ON`). L’SDK statico nativo C++17 non ha dipendenze da Core né da backend multimediali di terze parti e può essere utilizzato in modo autonomo.

- [Media GStreamer](../../../../../Backend/VeroScriptMediaGStreamer/Resources/Docs/User/it-IT/index.md) · [GUI Media](../../../../../VeroScriptGuiMedia/Resources/Docs/User/it-IT/index.md)
- [Audio](../../../../../VeroScriptAudio/Resources/Docs/User/it-IT/index.md) · [GUI](../../../../../VeroScriptGui/Resources/Docs/User/it-IT/index.md)

## Supporto piattaforme e licenze

Supportato su tutte le piattaforme desktop C++17 (Windows, macOS, Linux) come pura libreria di contratto e delivery-guard. La decodifica effettiva di codec/contenitori richiede un provider registrato come `VeroScriptMediaGStreamer`. Distribuito con licenza MIT (`LICENSE`); gli obblighi relativi a codec o pipeline di terze parti sono regolati dal provider scelto.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
