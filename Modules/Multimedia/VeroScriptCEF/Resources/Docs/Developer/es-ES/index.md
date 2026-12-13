# Mantenimiento de VeroScriptCEF

## Propiedad del código fuente y límites

Este módulo es propietario del servicio CEF fuera de pantalla (`FBrowserService`, `IBrowserSession`, `FPaintFrame`) y del punto de entrada del subproceso (`Private/VeroScriptCefHelperMain.cpp`). Su API pública está declarada en [`Public/VeroScriptCef.h`](../../../../Public/VeroScriptCef.h), manteniendo privadas para el módulo todas las cabeceras de CEF y `libcef_dll_wrapper` (`VeroScriptCefWrapper`, compilado con C++20 y la CRT coincidente del host).

## Compilación, objetivos y verificación

Controlado por `VEROSCRIPT_BUILD_CEF=OFF` (habilitado automáticamente por `VEROSCRIPT_BUILD_GUI_CEF=ON`) y `-DVEROSCRIPT_CEF_ROOT=<path>`. Instala `VeroScriptCEF`, `VeroScriptCefHelper`, el opcional `VeroScriptCefWrapper`, los recursos/entorno de ejecución preparados de CEF y `Resources/Licenses/NOTICE.txt` (`licenses/CEF`) bajo el componente `VeroScriptCEF`. Las pruebas residen en [`Resources/Tests/CefTests.cpp`](../../../Tests/CefTests.cpp) (`VeroScriptCefTests`) y se ejecutan tanto en compilaciones con SDK como en compilaciones de reserva diagnóstica.

Los límites compartidos de proveedores, los requisitos de recompilación, la verificación y el manejo de recursos legales se mantienen en [Mantenimiento de Multimedia](../../../../../../../Resources/Docs/Developer/es-ES/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Guía de usuario](../../User/es-ES/index.md)
- [Estándares](../../../../../../../Resources/Docs/Standards/es-ES/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
