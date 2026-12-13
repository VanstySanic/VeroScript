# Mantenimiento de VeroScriptGuiWebView

## Propiedad del código fuente y límites

Esta extensión de GUI es propietaria de `FWebViewWidget` ([`Public/VeroScriptGuiWebView.h`](../../../../Public/VeroScriptGuiWebView.h)), el punto de entrada del módulo dinámico (`Private/VeroScriptGuiWebViewModule.cpp`, `PackageName = "vs-gui-webview"`), las declaraciones de scripts (`Resources/Scripts/GuiWebView/VeroScriptGuiWebView.vs`) y los metadatos de enlaces (`Resources/Metadata/bindings.json`). Debe permanecer independiente en el enlazado de `VeroScriptWebViewBackend` y de todos los SDK de WebView de plataforma.

## Compilación, objetivos y verificación

Controlado por `VEROSCRIPT_BUILD_GUI_WEBVIEW=OFF` (requiere `VEROSCRIPT_BUILD_GUI=ON`), compila `VeroScriptGuiWebView` (`VeroScript::GuiWebView`) y `VeroScriptGuiWebViewModule` (`VeroScript::GuiWebViewModule`). Instala bibliotecas, cabeceras, scripts, metadatos y `VeroScriptGuiWebViewConfig.cmake` de versión exacta bajo el componente `VeroScriptGuiWebView`. Las pruebas residen en [`Resources/Tests/GuiWebViewTests.cpp`](../../../Tests/GuiWebViewTests.cpp) (`VeroScriptGuiWebViewTests`) y [`Resources/Tests/GuiExtensionsCombinedTests.cpp`](../../../Tests/GuiExtensionsCombinedTests.cpp) (`VeroScriptGuiExtensionsCombinedTests` cuando están habilitadas las tres extensiones de GUI).

Los límites compartidos de proveedores, los requisitos de recompilación, la verificación y el manejo de recursos legales se mantienen en [Mantenimiento de Multimedia](../../../../../../../Resources/Docs/Developer/es-ES/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Guía de usuario](../../User/es-ES/index.md)
- [Estándares](../../../../../../../Resources/Docs/Standards/es-ES/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
