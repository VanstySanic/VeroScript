# GUI WebView

## 使用服务

`VeroScript::Gui::WebViewExt` 提供 `FWebViewWidget`（`WebView`），在 GUI 布局区域内托管原生 `VeroScript::WebView` 子视图，并同步轴对齐边界与视口 DPI 缩放。

通过 `FWebViewWidget::Create(Host, Options, Error)` 创建实例，调用 `SyncBoundsFromLayout` 或 `ApplyBounds` 同步几何位置，支持 `Navigate`、`Reload`、`Stop`、`GoBack`、`GoForward`、`PostMessageToPage`、`ExecuteScript`、`SetVisible` 与 `Focus`。当后端不支持安全叠加合成且存在模态遮挡时，`SetModalOccluded(true)` 会自动隐藏原生子视图直至遮挡解除；`ReturnFocusToBaseGui` 与 `FocusFallbackTarget` 确保 Tab 焦点平稳交还至基础 GUI。在脚本（`VeroScriptGuiWebView.vs`）中可使用 `VS::Gui::WebView::WebView`。

## SDK 与集成

```cmake
find_package(VeroScriptGuiWebView 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::GuiWebView)
```

包名：`vs-gui-webview`。通过 `-DVEROSCRIPT_BUILD_GUI=ON -DVEROSCRIPT_BUILD_GUI_WEBVIEW=ON`（默认 `OFF`，自动启用 `VeroScriptWebView`）启用。仅依赖 `VeroScript::Gui` 与 `VeroScript::WebView`，在链接期与 WebView2、WKWebView、WebKitGTK 完全解耦。同时构建动态 GUI 扩展 `VeroScriptGuiWebViewModule`（`VeroScript::GuiWebViewModule`），导出 `veroscript_gui_extension_query` 供 `FGuiExtensionRegistry` 加载。

- [WebView](../../../../../VeroScriptWebView/Resources/Docs/User/zh-CN/index.md) · [WebView Backend](../../../../../Backend/VeroScriptWebViewBackend/Resources/Docs/User/zh-CN/index.md)
- [GUI CEF](../../../../../VeroScriptGuiCEF/Resources/Docs/User/zh-CN/index.md) · [GUI](../../../../../VeroScriptGui/Resources/Docs/User/zh-CN/index.md)

## 平台支持与许可

支持启用 `VeroScriptGui` 与 `VeroScriptWebView` 的桌面端 Windows、macOS 与 Linux。实际原生渲染依赖已注册的 `WebView::IService` 提供方（如 `VeroScriptWebViewBackend`）及有效的 `FNativeParentHost`。VeroScript 代码采用 MIT 许可（`LICENSE`）；平台 WebView 声明义务沿用 `VeroScriptWebViewBackend`。

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/zh-CN/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](index.md) · [zh-TW](../zh-TW/index.md)
