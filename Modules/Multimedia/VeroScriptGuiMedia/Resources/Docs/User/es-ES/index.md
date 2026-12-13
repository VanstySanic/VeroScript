# GUI Media

## Usar el servicio

`VeroScript::Gui::MediaExt` proporciona `FMediaPlayerWidget` (`MediaPlayer`), un reproductor multimedia GUI que combina una superficie de vídeo (`FExternalTextureSurface` + `FPaintContext::DrawTexture` con despertar mediante `RequestFrame()`), botón de reproducción/pausa, barra de búsqueda/progreso, visualización de tiempo y diagnósticos de proveedor faltante.

Crea instancias con `FMediaPlayerWidget::Create(Host, Options, Error)`, enlaza un dispositivo gráfico mediante `BindGraphicsDevice`, impulsa `Synchronize` en el hilo propietario y controla la reproducción con `Load`, `Play`, `Pause`, `TogglePlayPause`, `Seek`, `SeekNormalized` y `SetAspectRatioMode` (`Contain`, `Cover`, `Stretch`). Las instancias `Media::ISession` propiedad de la aplicación adjuntadas mediante `AttachExternalSession` siguen reproduciéndose cuando el widget se desenlaza o se desmonta. En scripts de interfaz de usuario de VeroScript (`VeroScriptGuiMedia.vs`), importa `VS::Gui::Media::MediaPlayer` y `VS::Gui::Media::AspectRatioMode`.

## SDK e integración

```cmake
find_package(VeroScriptGuiMedia 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::GuiMedia)
```

Nombre del paquete: `vs-gui-media`. Habilítalo con `-DVEROSCRIPT_BUILD_GUI=ON -DVEROSCRIPT_BUILD_GUI_MEDIA=ON` (valor predeterminado `OFF`). Enlaza `VeroScript::Gui`, `VeroScript::Media` y `VeroScript::Graphics`, y permanece independiente en el enlazado de proveedores concretos como `VeroScriptMediaGStreamer`. También compila la extensión dinámica de GUI `VeroScriptGuiMediaModule` (`VeroScript::GuiMediaModule`) que exporta `veroscript_gui_extension_query` para `FGuiExtensionRegistry`.

- [Media](../../../../../VeroScriptMedia/Resources/Docs/User/es-ES/index.md) · [Media GStreamer](../../../../../Backend/VeroScriptMediaGStreamer/Resources/Docs/User/es-ES/index.md)
- [GUI](../../../../../VeroScriptGui/Resources/Docs/User/es-ES/index.md)

## Compatibilidad de plataformas y licencias

Compatible con plataformas de escritorio donde estén habilitados `VeroScriptGui` y `VeroScriptMedia` (Windows, macOS, Linux). La reproducción requiere un proveedor `Media::IService` registrado (como `VeroScriptMediaGStreamer`) o un servicio/sesión inyectado; de lo contrario, el widget renderiza un marcador de posición de diagnóstico. Con licencia MIT (`LICENSE`).

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
