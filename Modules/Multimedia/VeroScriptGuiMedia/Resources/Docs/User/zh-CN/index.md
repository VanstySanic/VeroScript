# GUI Media

## 使用服务

`VeroScript::Gui::MediaExt` 提供 `FMediaPlayerWidget`（`MediaPlayer`），集成视频渲染表面（`FExternalTextureSurface` + `FPaintContext::DrawTexture` 与 `RequestFrame()` 唤醒）、播放/暂停按钮、进度条、时间显示与缺失提供方诊断占位。

通过 `FMediaPlayerWidget::Create(Host, Options, Error)` 创建实例，调用 `BindGraphicsDevice` 绑定图形设备并在所属线程调用 `Synchronize`，支持 `Load`、`Play`、`Pause`、`TogglePlayPause`、`Seek`、`SeekNormalized` 与 `SetAspectRatioMode`（`Contain`、`Cover`、`Stretch`）。通过 `AttachExternalSession` 挂载的应用自有 `Media::ISession` 在控件解绑或卸载后仍会独立运行。在脚本（`VeroScriptGuiMedia.vs`）中可使用 `VS::Gui::Media::MediaPlayer` 与 `VS::Gui::Media::AspectRatioMode`。

## SDK 与集成

```cmake
find_package(VeroScriptGuiMedia 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::GuiMedia)
```

包名：`vs-gui-media`。通过 `-DVEROSCRIPT_BUILD_GUI=ON -DVEROSCRIPT_BUILD_GUI_MEDIA=ON`（默认 `OFF`）启用。仅依赖 `VeroScript::Gui`、`VeroScript::Media` 与 `VeroScript::Graphics`，在链接期与具体媒体提供方（如 `VeroScriptMediaGStreamer`）完全解耦。同时构建动态 GUI 扩展 `VeroScriptGuiMediaModule`（`VeroScript::GuiMediaModule`），导出 `veroscript_gui_extension_query` 供 `FGuiExtensionRegistry` 加载。

- [Media](../../../../../VeroScriptMedia/Resources/Docs/User/zh-CN/index.md) · [Media GStreamer](../../../../../Backend/VeroScriptMediaGStreamer/Resources/Docs/User/zh-CN/index.md)
- [GUI](../../../../../VeroScriptGui/Resources/Docs/User/zh-CN/index.md)

## 平台支持与许可

支持启用 `VeroScriptGui` 与 `VeroScriptMedia` 的桌面平台（Windows、macOS、Linux）。实际播放依赖已注册或注入的 `Media::IService` 提供方；无可用提供方时会安全显示诊断状态。本模块采用 MIT 许可（`LICENSE`）。

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/zh-CN/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](index.md) · [zh-TW](../zh-TW/index.md)
