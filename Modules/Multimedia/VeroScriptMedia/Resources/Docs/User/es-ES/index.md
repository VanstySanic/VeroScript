# Media

## Usar el servicio

`VeroScript::Media` define el contrato del servicio de reproducción multimedia independiente del backend (`media` / `veroscript.media` / `0.1.0`). Las aplicaciones obtienen un servicio desde `Media::GetGlobalProviderRegistry()` (como `gstreamer`) y crean instancias de `ISession` con `FSessionOptions`.

Las sesiones gestionan `Load`, `Play`, `Pause`, `Seek`, `SetVolume`, `SetMuted` y `Close`, entregando cargas útiles propias `FVideoFrame` en RGBA8 con alfa directo acotadas a `MaxFrameWidth` / `MaxFrameHeight` (16,384) y `MaxFrameBytes` (128 MiB). Cada fotograma separa `MediaPositionNanoseconds` de `PresentationTimestampNanoseconds` y lleva un `SegmentGeneration` impuesto por `FSessionDeliveryGuard` a través de una cola acotada de fotogramas (`MaxQueuedFrames` entre 1..32). Los hosts pueden adjuntar opcionalmente un `IAudioOutputSink` (`bUseHostAudioSink = true`) con `FAudioClockReading` para reproducción de audio externa y sincronización del reloj A/V.

## SDK e integración

```cmake
find_package(VeroScriptMedia 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Media)
```

Nombre del paquete: `vs-media`. Habilítalo en una compilación raíz de VeroScript con `-DVEROSCRIPT_BUILD_MEDIA=ON` (valor predeterminado `OFF`; habilitado automáticamente cuando `VEROSCRIPT_BUILD_MEDIA_GSTREAMER=ON` o `VEROSCRIPT_BUILD_GUI_MEDIA=ON`). El SDK estático nativo de C++17 no tiene dependencias de Core ni de backends multimedia de terceros y puede consumirse de forma independiente.

- [Media GStreamer](../../../../../Backend/VeroScriptMediaGStreamer/Resources/Docs/User/es-ES/index.md) · [GUI Media](../../../../../VeroScriptGuiMedia/Resources/Docs/User/es-ES/index.md)
- [Audio](../../../../../VeroScriptAudio/Resources/Docs/User/es-ES/index.md) · [GUI](../../../../../VeroScriptGui/Resources/Docs/User/es-ES/index.md)

## Compatibilidad de plataformas y licencias

Compatible con todas las plataformas C++17 de escritorio (Windows, macOS, Linux) como biblioteca pura de contrato y guarda de entrega. La decodificación real de códecs/contenedores requiere un proveedor registrado como `VeroScriptMediaGStreamer`. Con licencia MIT (`LICENSE`); las obligaciones de códecs o canalizaciones de terceros se rigen por el proveedor elegido.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
