# Maintaining VeroScriptMedia

## Source ownership and boundaries

This module owns the backend-independent media playback contract (`IService`, `ISession`, `FVideoFrame`, `IAudioOutputSink`, `FSessionDeliveryGuard`, and `FProviderRegistry`). Its public surface is declared in [`Public/VeroScriptMedia.h`](../../../../Public/VeroScriptMedia.h) and must remain free of GStreamer, FFmpeg, GUI, or Core dependencies so providers and UI extensions stay cleanly decoupled.

## Build, targets, and verification

Built as static library `VeroScriptMedia` (`VeroScript::Media`), opt-in via `VEROSCRIPT_BUILD_MEDIA=OFF` (auto-enabled by `VEROSCRIPT_BUILD_MEDIA_GSTREAMER` or `VEROSCRIPT_BUILD_GUI_MEDIA`). Installs under component `VeroScriptMedia` with exact-version CMake config `VeroScriptMediaConfig.cmake`. Contract tests live in [`Resources/Tests/MediaContractTests.cpp`](../../../Tests/MediaContractTests.cpp) (`VeroScriptMediaContractTests`).

Shared provider boundaries, rebuild requirements, verification and legal-resource handling are maintained in [Multimedia maintenance](../../../../../../../Resources/Docs/Developer/en-US/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [User guide](../../User/en-US/index.md)
- [Standards](../../../../../../../Resources/Docs/Standards/en-US/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/en-US/index.md)

[en-US](index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
