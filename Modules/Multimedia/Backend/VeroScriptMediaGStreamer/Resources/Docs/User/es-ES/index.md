# Media GStreamer

## Usar el servicio

`VeroScript::Media::GStreamer` proporciona el proveedor `gstreamer` para `VeroScript::Media` utilizando una canalización `playbin3` con `videoconvert ! video/x-raw,format=RGBA ! appsink` y manejo de eventos en el bus de mensajes.

Llama a `ProbeRuntime()` para inspeccionar `FRuntimeDiagnostics` (disponibilidad del SDK, versión inicializada de GStreamer y cualquier complemento faltante), a `CreateService(Options, Error)` para instanciar un servicio directamente, o a `RegisterProvider()` para registrar `gstreamer` en `Media::GetGlobalProviderRegistry()`. `FProviderOptions` configura `AudioSinkElementName`, `AppSinkMaxBuffers` (valor predeterminado 3) y `bSyncVideoToClock` (valor predeterminado `true`). Cuando una sesión proporciona un `IAudioOutputSink`, el PCM decodificado se enruta al destino del host en lugar del destino de audio predeterminado de GStreamer.

## SDK e integración

```cmake
find_package(VeroScriptMediaGStreamer 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::MediaGStreamer)
```

Nombre del paquete: `vs-media-gstreamer`. Habilítalo con `-DVEROSCRIPT_BUILD_MEDIA_GSTREAMER=ON` (valor predeterminado `OFF`) y proporciona `-DVEROSCRIPT_GSTREAMER_ROOT=<path>` para enlazar contra un SDK de GStreamer aislado (o deja que `pkg-config` / los frameworks de macOS descubran una instalación del sistema). Cuando no hay ningún SDK de GStreamer presente en el momento de la configuración, el módulo compila una reserva de diagnóstico en tiempo de ejecución (`VEROSCRIPT_GSTREAMER_HAS_SDK=0`) que informa errores claros de ausencia de SDK sin romper la compilación.

- [Media](../../../../../../VeroScriptMedia/Resources/Docs/User/es-ES/index.md) · [GUI Media](../../../../../../VeroScriptGuiMedia/Resources/Docs/User/es-ES/index.md)
- [Audio](../../../../../../VeroScriptAudio/Resources/Docs/User/es-ES/index.md) · [GUI](../../../../../../VeroScriptGui/Resources/Docs/User/es-ES/index.md)

## Compatibilidad de plataformas y licencias

Compatible con Windows (MSVC `x86_64` / `arm64` / `x86` mediante `VEROSCRIPT_GSTREAMER_ROOT` o `GSTREAMER_1_0_ROOT_MSVC_*`), Linux (`pkg-config`) y macOS (`pkg-config`, `/Library/Frameworks/GStreamer.framework`, Homebrew o `VEROSCRIPT_GSTREAMER_ROOT`). El código envoltorio de VeroScript tiene licencia MIT (`LICENSE`). El núcleo y los complementos de GStreamer tienen licencia principalmente bajo LGPL-2.1-or-later (con conjuntos de complementos opcionales bajo otras licencias de código abierto); las aplicaciones que empaquetan binarios de GStreamer deben cumplir los términos de licencia de su distribución de GStreamer elegida (consulta [`NOTICE.txt`](../../../../Resources/Licenses/NOTICE.txt)).

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
