# GUI CEF

## Usar el servicio

`VeroScript::Gui::CefExt` proporciona `FCefViewWidget` (`CefView`), que incrusta un navegador fuera de pantalla `VeroScript::Cef` dentro de un árbol de widgets GUI con carga de BGRA8 a RGBA8 mediante `FExternalTextureSurface` y `FPaintContext::DrawTexture` recortado.

Crea instancias con `FCefViewWidget::Create(Host, Service, Options, Error)`, enlaza un dispositivo gráfico mediante `BindGraphicsDevice`, llama a `SyncLayoutToSession` y `Synchronize` en el hilo propietario, y controla la navegación o el scripting con `Navigate`, `Reload`, `StopLoad`, `GoBack`, `GoForward`, `Resize`, `SetHidden`, `SetFocus`, `PostMessageToPage` y `ExecuteJavaScript`. Cerrar un `FCefViewWidget` descarta limpiamente los repintados tardíos y devoluciones de llamada sin interrumpir vistas CEF hermanas. En scripts de interfaz de usuario de VeroScript (`VeroScriptGuiCEF.vs`), utiliza `VS::Gui::Cef::CefView`.

## SDK e integración

```cmake
find_package(VeroScriptGuiCEF 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::GuiCEF)
```

Nombre del paquete: `vs-gui-cef`. Habilítalo con `-DVEROSCRIPT_BUILD_GUI=ON -DVEROSCRIPT_BUILD_GUI_CEF=ON` (valor predeterminado `OFF`; habilita automáticamente `VeroScriptCEF`). Enlaza `VeroScript::Gui`, `VeroScript::CEF` y `VeroScript::Graphics`, y compila la extensión dinámica de GUI `VeroScriptGuiCEFModule` (`VeroScript::GuiCEFModule`) que exporta `veroscript_gui_extension_query` para `FGuiExtensionRegistry`.

- [CEF](../../../../../VeroScriptCEF/Resources/Docs/User/es-ES/index.md) · [GUI WebView](../../../../../VeroScriptGuiWebView/Resources/Docs/User/es-ES/index.md)
- [GUI](../../../../../VeroScriptGui/Resources/Docs/User/es-ES/index.md)

## Compatibilidad de plataformas y licencias

Compatible con Windows, macOS y Linux de escritorio donde se compilen `VeroScriptGui` y `VeroScriptCEF`. Pasa `-DVEROSCRIPT_CEF_ROOT=<path>` para habilitar el renderizado Chromium en vivo; sin él, el servicio subyacente `VeroScriptCEF` opera en modo de reserva diagnóstica. El código de VeroScript tiene licencia MIT (`LICENSE`); los avisos de redistribución de CEF/Chromium se aplican mediante `VeroScriptCEF`.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
