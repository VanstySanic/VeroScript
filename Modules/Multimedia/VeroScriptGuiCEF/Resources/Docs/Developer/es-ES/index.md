# Mantenimiento de VeroScriptGuiCEF

## Propiedad del código fuente y límites

Esta extensión de GUI es propietaria de `FCefViewWidget` ([`Public/VeroScriptGuiCef.h`](../../../../Public/VeroScriptGuiCef.h)), el punto de entrada del módulo dinámico (`Private/VeroScriptGuiCefModule.cpp`, `PackageName = "vs-gui-cef"`), las declaraciones de scripts (`Resources/Scripts/GuiCEF/VeroScriptGuiCEF.vs`) y los metadatos de enlaces (`Resources/Metadata/bindings.json`). Consume `VeroScript::CEF` estrictamente a través de su contrato de servicio público sin incluir cabeceras sin procesar de CEF.

## Compilación, objetivos y verificación

Controlado por `VEROSCRIPT_BUILD_GUI_CEF=OFF` (requiere `VEROSCRIPT_BUILD_GUI=ON`), compila `VeroScriptGuiCEF` (`VeroScript::GuiCEF`) y `VeroScriptGuiCEFModule` (`VeroScript::GuiCEFModule`). Instala bibliotecas, cabeceras, scripts, metadatos y `VeroScriptGuiCEFConfig.cmake` de versión exacta bajo el componente `VeroScriptGuiCEF`. Las pruebas residen en [`Resources/Tests/GuiCefTests.cpp`](../../../Tests/GuiCefTests.cpp) (`VeroScriptGuiCefTests`) y verifican tanto la ruta con SDK como la ruta de reserva.

Los límites compartidos de proveedores, los requisitos de recompilación, la verificación y el manejo de recursos legales se mantienen en [Mantenimiento de Multimedia](../../../../../../../Resources/Docs/Developer/es-ES/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Guía de usuario](../../User/es-ES/index.md)
- [Estándares](../../../../../../../Resources/Docs/Standards/es-ES/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
