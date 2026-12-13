# GUI Media

## Use the service

`VeroScript::Gui::MediaExt` provides `FMediaPlayerWidget` (`MediaPlayer`), a GUI media player combining a video surface (`FExternalTextureSurface` + `FPaintContext::DrawTexture` with `RequestFrame()` wakeup), play/pause button, seek/progress bar, time display, and missing-provider diagnostics.

Create instances with `FMediaPlayerWidget::Create(Host, Options, Error)`, bind a graphics device via `BindGraphicsDevice`, drive `Synchronize` on the owner thread, and control playback with `Load`, `Play`, `Pause`, `TogglePlayPause`, `Seek`, `SeekNormalized`, and `SetAspectRatioMode` (`Contain`, `Cover`, `Stretch`). App-owned `Media::ISession` instances attached via `AttachExternalSession` keep playing when the widget unbinds or unmounts. In VeroScript UI scripts (`VeroScriptGuiMedia.vs`), import `VS::Gui::Media::MediaPlayer` and `VS::Gui::Media::AspectRatioMode`.

## SDK and integration

```cmake
find_package(VeroScriptGuiMedia 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::GuiMedia)
```

Package name: `vs-gui-media`. Enable with `-DVEROSCRIPT_BUILD_GUI=ON -DVEROSCRIPT_BUILD_GUI_MEDIA=ON` (default `OFF`). Links `VeroScript::Gui`, `VeroScript::Media`, and `VeroScript::Graphics`, and stays link-independent of concrete providers such as `VeroScriptMediaGStreamer`. Also builds the dynamic GUI extension `VeroScriptGuiMediaModule` (`VeroScript::GuiMediaModule`) exporting `veroscript_gui_extension_query` for `FGuiExtensionRegistry`.

- [Media](../../../../../VeroScriptMedia/Resources/Docs/User/en-US/index.md) · [Media GStreamer](../../../../../Backend/VeroScriptMediaGStreamer/Resources/Docs/User/en-US/index.md)
- [GUI](../../../../../VeroScriptGui/Resources/Docs/User/en-US/index.md)

## Platform support and licensing

Supported on desktop platforms where `VeroScriptGui` and `VeroScriptMedia` are enabled (Windows, macOS, Linux). Playback requires a registered `Media::IService` provider (such as `VeroScriptMediaGStreamer`) or an injected service/session; otherwise the widget renders a diagnostic placeholder. Licensed under the MIT License (`LICENSE`).

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/en-US/index.md)

[en-US](index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
