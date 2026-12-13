# Mantenimiento de VeroScriptMedia

## Propiedad del código fuente y límites

Este módulo es propietario del contrato de reproducción multimedia independiente del backend (`IService`, `ISession`, `FVideoFrame`, `IAudioOutputSink`, `FSessionDeliveryGuard` y `FProviderRegistry`). Su superficie pública está declarada en [`Public/VeroScriptMedia.h`](../../../../Public/VeroScriptMedia.h) y debe permanecer libre de dependencias de GStreamer, FFmpeg, GUI o Core para que los proveedores y las extensiones de interfaz de usuario permanezcan limpiamente desacoplados.

## Compilación, objetivos y verificación

Se compila como biblioteca estática `VeroScriptMedia` (`VeroScript::Media`), opcional mediante `VEROSCRIPT_BUILD_MEDIA=OFF` (habilitada automáticamente por `VEROSCRIPT_BUILD_MEDIA_GSTREAMER` o `VEROSCRIPT_BUILD_GUI_MEDIA`). Se instala bajo el componente `VeroScriptMedia` con la configuración CMake de versión exacta `VeroScriptMediaConfig.cmake`. Las pruebas de contrato residen en [`Resources/Tests/MediaContractTests.cpp`](../../../Tests/MediaContractTests.cpp) (`VeroScriptMediaContractTests`).

Los límites compartidos de proveedores, los requisitos de recompilación, la verificación y el manejo de recursos legales se mantienen en [Mantenimiento de Multimedia](../../../../../../../Resources/Docs/Developer/es-ES/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Guía de usuario](../../User/es-ES/index.md)
- [Estándares](../../../../../../../Resources/Docs/Standards/es-ES/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
