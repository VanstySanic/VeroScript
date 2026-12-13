# Maintaining VeroScriptGuiCEF

## Source ownership and boundaries

This GUI extension owns `FCefViewWidget` ([`Public/VeroScriptGuiCef.h`](../../../../Public/VeroScriptGuiCef.h)), the dynamic module entry point (`Private/VeroScriptGuiCefModule.cpp`, `PackageName = "vs-gui-cef"`), script declarations (`Resources/Scripts/GuiCEF/VeroScriptGuiCEF.vs`), and binding metadata (`Resources/Metadata/bindings.json`). It consumes `VeroScript::CEF` strictly through its public service contract without including raw CEF headers.

## Build, targets, and verification

Controlled by `VEROSCRIPT_BUILD_GUI_CEF=OFF` (requires `VEROSCRIPT_BUILD_GUI=ON`), building `VeroScriptGuiCEF` (`VeroScript::GuiCEF`) and `VeroScriptGuiCEFModule` (`VeroScript::GuiCEFModule`). Installs libraries, headers, scripts, metadata, and exact-version `VeroScriptGuiCEFConfig.cmake` under component `VeroScriptGuiCEF`. Tests live in [`Resources/Tests/GuiCefTests.cpp`](../../../Tests/GuiCefTests.cpp) (`VeroScriptGuiCefTests`) and verify both SDK and fallback paths.

Shared provider boundaries, rebuild requirements, verification and legal-resource handling are maintained in [Multimedia maintenance](../../../../../../../Resources/Docs/Developer/en-US/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [User guide](../../User/en-US/index.md)
- [Standards](../../../../../../../Resources/Docs/Standards/en-US/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/en-US/index.md)

[en-US](index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
