# GUI CEF

## Use the service

`VeroScript::Gui::CefExt` provides `FCefViewWidget` (`CefView`), embedding an off-screen `VeroScript::Cef` browser inside a GUI widget tree with BGRA8-to-RGBA8 upload through `FExternalTextureSurface` and clipped `FPaintContext::DrawTexture`.

Create instances with `FCefViewWidget::Create(Host, Service, Options, Error)`, bind a graphics device via `BindGraphicsDevice`, call `SyncLayoutToSession` and `Synchronize` on the owner thread, and control navigation or scripting with `Navigate`, `Reload`, `StopLoad`, `GoBack`, `GoForward`, `Resize`, `SetHidden`, `SetFocus`, `PostMessageToPage`, and `ExecuteJavaScript`. Closing one `FCefViewWidget` discards late repaints and callbacks cleanly without interrupting sibling CEF views. In VeroScript UI scripts (`VeroScriptGuiCEF.vs`), use `VS::Gui::Cef::CefView`.

## SDK and integration

```cmake
find_package(VeroScriptGuiCEF 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::GuiCEF)
```

Package name: `vs-gui-cef`. Enable with `-DVEROSCRIPT_BUILD_GUI=ON -DVEROSCRIPT_BUILD_GUI_CEF=ON` (default `OFF`; automatically enables `VeroScriptCEF`). Links `VeroScript::Gui`, `VeroScript::CEF`, and `VeroScript::Graphics`, and builds the dynamic GUI extension `VeroScriptGuiCEFModule` (`VeroScript::GuiCEFModule`) exporting `veroscript_gui_extension_query` for `FGuiExtensionRegistry`.

- [CEF](../../../../../VeroScriptCEF/Resources/Docs/User/en-US/index.md) · [GUI WebView](../../../../../VeroScriptGuiWebView/Resources/Docs/User/en-US/index.md)
- [GUI](../../../../../VeroScriptGui/Resources/Docs/User/en-US/index.md)

## Platform support and licensing

Supported on desktop Windows, macOS, and Linux where `VeroScriptGui` and `VeroScriptCEF` are built. Pass `-DVEROSCRIPT_CEF_ROOT=<path>` to enable live Chromium rendering; without it, the underlying `VeroScriptCEF` service operates in diagnostic-fallback mode. VeroScript code is MIT-licensed (`LICENSE`); CEF/Chromium redistribution notices apply via `VeroScriptCEF`.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/en-US/index.md)

[en-US](index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
