# Mantenimiento de VeroScriptMediaGStreamer

## Propiedad del código fuente y límites

Este módulo backend es propietario de la implementación `gstreamer` de `VeroScript::Media`. Su superficie pública está declarada en [`Public/VeroScriptMediaGStreamer.h`](../../../../Public/VeroScriptMediaGStreamer.h), y todas las cabeceras y bibliotecas de GStreamer permanecen privadas en `Private/VeroScriptMediaGStreamer.cpp`. El descubrimiento del SDK sondea `VEROSCRIPT_GSTREAMER_ROOT`, las variables de Windows `GSTREAMER_1_0_ROOT_MSVC_{X86_64,ARM64,X86}`, `pkg-config` (`gstreamer-1.0`, `gstreamer-app-1.0`, `gstreamer-video-1.0`, `gstreamer-audio-1.0`, `gstreamer-pbutils-1.0`) y los prefijos de framework/Homebrew en macOS.

## Compilación, objetivos y verificación

Se compila como biblioteca estática `VeroScriptMediaGStreamer` (`VeroScript::MediaGStreamer`, enlazando con `VeroScript::Media`) detrás de `VEROSCRIPT_BUILD_MEDIA_GSTREAMER=OFF`, compilando limpiamente tanto en modo respaldado por SDK (`VEROSCRIPT_GSTREAMER_HAS_SDK=1`) como en modo de reserva diagnóstica (`0`). Se instala bajo el componente `VeroScriptMediaGStreamer` junto con `Resources/Licenses/NOTICE.txt` (`licenses/GStreamer`). Las pruebas residen en [`Resources/Tests/MediaGStreamerTests.cpp`](../../../Tests/MediaGStreamerTests.cpp) (`VeroScriptMediaGStreamerTests`), con las variables `PATH` y `GST_PLUGIN_PATH` de prueba en Windows configuradas automáticamente cuando se encuentra el SDK.

Los límites compartidos de proveedores, los requisitos de recompilación, la verificación y el manejo de recursos legales se mantienen en [Mantenimiento de Multimedia](../../../../../../../../Resources/Docs/Developer/es-ES/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Guía de usuario](../../User/es-ES/index.md)
- [Estándares](../../../../../../../../Resources/Docs/Standards/es-ES/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/Developer/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
