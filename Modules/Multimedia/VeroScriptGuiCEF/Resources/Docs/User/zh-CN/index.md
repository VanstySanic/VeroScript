# GUI CEF

## 使用服务

`VeroScript::Gui::CefExt` 提供 `FCefViewWidget`（`CefView`），将离屏 `VeroScript::Cef` 浏览器嵌入 GUI 控件树，通过 `FExternalTextureSurface` 与带裁剪的 `FPaintContext::DrawTexture` 上传并绘制 BGRA8 帧，同时配合 `RequestFrame()` 唤醒宿主。

通过 `FCefViewWidget::Create(Host, Service, Options, Error)` 创建实例，使用 `BindGraphicsDevice` 绑定图形设备并在所属线程调用 `SyncLayoutToSession` 与 `Synchronize`，支持 `Navigate`、`Reload`、`StopLoad`、`GoBack`、`GoForward`、`Resize`、`SetHidden`、`SetFocus`、`PostMessageToPage` 与 `ExecuteJavaScript`。关闭单个 `FCefViewWidget` 会安全丢弃迟到重绘与回调，不影响同进程内的其他 CEF 视图。在脚本（`VeroScriptGuiCEF.vs`）中可使用 `VS::Gui::Cef::CefView`。

## SDK 与集成

```cmake
find_package(VeroScriptGuiCEF 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::GuiCEF)
```

包名：`vs-gui-cef`。通过 `-DVEROSCRIPT_BUILD_GUI=ON -DVEROSCRIPT_BUILD_GUI_CEF=ON`（默认 `OFF`，自动启用 `VeroScriptCEF`）启用。依赖 `VeroScript::Gui`、`VeroScript::CEF` 与 `VeroScript::Graphics`，并构建动态 GUI 扩展 `VeroScriptGuiCEFModule`（`VeroScript::GuiCEFModule`）供 `FGuiExtensionRegistry` 加载。

- [CEF](../../../../../VeroScriptCEF/Resources/Docs/User/zh-CN/index.md) · [GUI WebView](../../../../../VeroScriptGuiWebView/Resources/Docs/User/zh-CN/index.md)
- [GUI](../../../../../VeroScriptGui/Resources/Docs/User/zh-CN/index.md)

## 平台支持与许可

支持构建 `VeroScriptGui` 与 `VeroScriptCEF` 的桌面端 Windows、macOS 与 Linux。提供 `-DVEROSCRIPT_CEF_ROOT=<path>` 可启用完整 Chromium 离屏渲染；未提供时底层 `VeroScriptCEF` 运行于诊断回退模式。VeroScript 代码采用 MIT 许可（`LICENSE`）；CEF/Chromium 再分发声明义务沿用 `VeroScriptCEF`。

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/zh-CN/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](index.md) · [zh-TW](../zh-TW/index.md)
