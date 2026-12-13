# Maintaining VeroScriptMediaGStreamer

## Source ownership and boundaries

This backend module owns the `gstreamer` implementation of `VeroScript::Media`. Its public surface is declared in [`Public/VeroScriptMediaGStreamer.h`](../../../../Public/VeroScriptMediaGStreamer.h), and all GStreamer headers and libraries stay private to `Private/VeroScriptMediaGStreamer.cpp`. SDK discovery probes `VEROSCRIPT_GSTREAMER_ROOT`, Windows `GSTREAMER_1_0_ROOT_MSVC_{X86_64,ARM64,X86}`, `pkg-config` (`gstreamer-1.0`, `gstreamer-app-1.0`, `gstreamer-video-1.0`, `gstreamer-audio-1.0`, `gstreamer-pbutils-1.0`), and macOS framework/Homebrew prefixes.

## Build, targets, and verification

Built as static library `VeroScriptMediaGStreamer` (`VeroScript::MediaGStreamer`, linking `VeroScript::Media`) behind `VEROSCRIPT_BUILD_MEDIA_GSTREAMER=OFF`, compiling cleanly in both SDK-backed (`VEROSCRIPT_GSTREAMER_HAS_SDK=1`) and diagnostic-fallback (`0`) modes. Installs under component `VeroScriptMediaGStreamer` alongside `Resources/Licenses/NOTICE.txt` (`licenses/GStreamer`). Tests live in [`Resources/Tests/MediaGStreamerTests.cpp`](../../../Tests/MediaGStreamerTests.cpp) (`VeroScriptMediaGStreamerTests`), with Windows test `PATH` and `GST_PLUGIN_PATH` configured automatically when the SDK is found.

Shared provider boundaries, rebuild requirements, verification and legal-resource handling are maintained in [Multimedia maintenance](../../../../../../../../Resources/Docs/Developer/en-US/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [User guide](../../User/en-US/index.md)
- [Standards](../../../../../../../../Resources/Docs/Standards/en-US/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/Developer/en-US/index.md)

[en-US](index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
