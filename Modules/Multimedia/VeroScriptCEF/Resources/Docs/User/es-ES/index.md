# CEF

## Usar el servicio

`VeroScript::Cef` proporciona un servicio de navegador Chromium Embedded Framework (CEF) fuera de pantalla (`cef` / `veroscript.cef` / `0.1.0`) sin requerir una ventana hija nativa.

Utiliza `FBrowserService::ProbeRuntime(Config)` para verificar la disponibilidad del ejecutable auxiliar y de los recursos de CEF; a continuación, llama a `Initialize(Config, Error)`, impulsa `DoMessageLoopWork()` (con `OnScheduleMessagePumpWork` para despertares en inactividad) y crea instancias de `IBrowserSession` con `CreateSession(Options, Error)`. Las sesiones entregan búferes BGRA8 `FPaintFrame` propios con `DirtyRects` y `DeviceScaleFactor`, y admiten `Navigate`, `Reload`, `StopLoad`, `GoBack`, `GoForward`, `Resize`, `SetHidden`, `SetFocus`, `PostMessageToPage`, `ExecuteJavaScript` y reenvío de entrada de ratón/rueda/teclado.

## SDK e integración

```cmake
find_package(VeroScriptCEF 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::CEF)
```

Nombre del paquete: `vs-cef`. Habilítalo con `-DVEROSCRIPT_BUILD_CEF=ON` (valor predeterminado `OFF`; habilitado automáticamente cuando `VEROSCRIPT_BUILD_GUI_CEF=ON`) y apunta `-DVEROSCRIPT_CEF_ROOT=<path>` a una distribución binaria aislada de CEF. Compila `VeroScript::CEF` y el ejecutable del subproceso `VeroScriptCefHelper` (preparando los binarios del entorno de ejecución de CEF y `Resources/` junto al auxiliar). Sin `VEROSCRIPT_CEF_ROOT`, el módulo compila una reserva diagnóstica (`VEROSCRIPT_CEF_HAS_SDK=0`).

- [GUI CEF](../../../../../VeroScriptGuiCEF/Resources/Docs/User/es-ES/index.md) · [WebView](../../../../../VeroScriptWebView/Resources/Docs/User/es-ES/index.md)
- [GUI](../../../../../VeroScriptGui/Resources/Docs/User/es-ES/index.md)

## Compatibilidad de plataformas y licencias

Compatible con Windows de escritorio (`Release/libcef.lib`), macOS (`Release/Chromium Embedded Framework.framework`) y Linux (`Release/libcef.so`). El código de VeroScript tiene licencia MIT (`LICENSE`). CEF tiene licencia BSD 3-Clause e incluye Chromium y componentes de terceros; las aplicaciones que distribuyen binarios del entorno de ejecución de CEF deben incluir el archivo `LICENSE.txt` de CEF y los créditos/avisos de Chromium de su distribución de CEF elegida (consulta [`NOTICE.txt`](../../../../Resources/Licenses/NOTICE.txt)).

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
