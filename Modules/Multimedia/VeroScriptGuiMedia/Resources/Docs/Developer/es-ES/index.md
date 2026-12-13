# Mantenimiento de VeroScriptGuiMedia

## Propiedad del código fuente y límites

Esta extensión de GUI es propietaria de `FMediaPlayerWidget` ([`Public/VeroScriptGuiMedia.h`](../../../../Public/VeroScriptGuiMedia.h)), el punto de entrada del módulo dinámico (`Private/VeroScriptGuiMediaModule.cpp`, `PackageName = "vs-gui-media"`), las declaraciones de scripts (`Resources/Scripts/GuiMedia/VeroScriptGuiMedia.vs`) y los metadatos de enlaces (`Resources/Metadata/bindings.json`). Debe permanecer independiente en el enlazado de `VeroScriptMediaGStreamer` y de cualquier otro proveedor multimedia concreto.

## Compilación, objetivos y verificación

Controlado por `VEROSCRIPT_BUILD_GUI_MEDIA=OFF` (requiere `VEROSCRIPT_BUILD_GUI=ON`), compila `VeroScriptGuiMedia` (`VeroScript::GuiMedia`) y `VeroScriptGuiMediaModule` (`VeroScript::GuiMediaModule`). Instala bibliotecas, cabeceras, scripts, metadatos y `VeroScriptGuiMediaConfig.cmake` de versión exacta bajo el componente `VeroScriptGuiMedia`. Las pruebas residen en [`Resources/Tests/GuiMediaTests.cpp`](../../../Tests/GuiMediaTests.cpp) (`VeroScriptGuiMediaTests`), ejercitando opcionalmente GStreamer cuando `VeroScript::MediaGStreamer` también está habilitado.

Los límites compartidos de proveedores, los requisitos de recompilación, la verificación y el manejo de recursos legales se mantienen en [Mantenimiento de Multimedia](../../../../../../../Resources/Docs/Developer/es-ES/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Guía de usuario](../../User/es-ES/index.md)
- [Estándares](../../../../../../../Resources/Docs/Standards/es-ES/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
