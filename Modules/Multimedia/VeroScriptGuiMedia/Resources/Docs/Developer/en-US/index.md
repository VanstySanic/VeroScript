# Maintaining VeroScriptGuiMedia

## Source ownership and boundaries

This GUI extension owns `FMediaPlayerWidget` ([`Public/VeroScriptGuiMedia.h`](../../../../Public/VeroScriptGuiMedia.h)), the dynamic module entry point (`Private/VeroScriptGuiMediaModule.cpp`, `PackageName = "vs-gui-media"`), script declarations (`Resources/Scripts/GuiMedia/VeroScriptGuiMedia.vs`), and binding metadata (`Resources/Metadata/bindings.json`). It must remain link-independent of `VeroScriptMediaGStreamer` and any other concrete media provider.

## Build, targets, and verification

Controlled by `VEROSCRIPT_BUILD_GUI_MEDIA=OFF` (requires `VEROSCRIPT_BUILD_GUI=ON`), building `VeroScriptGuiMedia` (`VeroScript::GuiMedia`) and `VeroScriptGuiMediaModule` (`VeroScript::GuiMediaModule`). Installs libraries, headers, scripts, metadata, and exact-version `VeroScriptGuiMediaConfig.cmake` under component `VeroScriptGuiMedia`. Tests live in [`Resources/Tests/GuiMediaTests.cpp`](../../../Tests/GuiMediaTests.cpp) (`VeroScriptGuiMediaTests`), optionally exercising GStreamer when `VeroScript::MediaGStreamer` is also enabled.

Shared provider boundaries, rebuild requirements, verification and legal-resource handling are maintained in [Multimedia maintenance](../../../../../../../Resources/Docs/Developer/en-US/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [User guide](../../User/en-US/index.md)
- [Standards](../../../../../../../Resources/Docs/Standards/en-US/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/en-US/index.md)

[en-US](index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
