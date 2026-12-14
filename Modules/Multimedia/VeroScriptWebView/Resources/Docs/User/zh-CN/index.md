# WebView

## 使用服务

`VeroScript::WebView` 定义了与后端无关的原生 WebView 服务契约（`webview` / `veroscript.webview` / `0.1.0`）。宿主通过 `WebView::GetGlobalProviderRegistry()` 选择提供方，并将原生父句柄（含 `EHostHandleKind::Win32Hwnd`、`CocoaNSView` 或 `GtkWidget` 的 `FNativeParentHost`）传入会话。

`ISession` 提供 `Navigate`、`Reload`、`Stop`、`GoBack`、`GoForward`、`PostMessageToPage`、`ExecuteScript`、`SetBounds`（含 `FBounds::DisplayScale`）、`SetVisible`、`Focus`、`NotifyParentClosing` 与 `Close`。`FCapabilities` 暴露平台能力约束（如 `bRequiresMainUiThread` 与 `bSupportsOverlayComposition`），`FSessionEventGuard` 负责过滤过期导航结果并抑制关闭后的回调。

## SDK 与集成

```cmake
find_package(VeroScriptWebView 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::WebView)
```

包名：`vs-webview`。通过 `-DVEROSCRIPT_BUILD_WEBVIEW=ON`（默认 `OFF`；启用 `VEROSCRIPT_BUILD_WEBVIEW_BACKEND=ON` 或 `VEROSCRIPT_BUILD_GUI_WEBVIEW=ON` 时自动开启）启用。该原生 C++17 静态库不依赖 Core、GUI 或任何平台 WebView SDK，可独立使用。

- [WebView Backend](../../../../../Backend/VeroScriptWebViewBackend/Resources/Docs/User/zh-CN/index.md) · [GUI WebView](../../../../../VeroScriptGuiWebView/Resources/Docs/User/zh-CN/index.md)
- [CEF](../../../../../VeroScriptCEF/Resources/Docs/User/zh-CN/index.md) · [GUI](../../../../../VeroScriptGui/Resources/Docs/User/zh-CN/index.md)

## 平台支持与许可

作为纯契约与事件守卫库，支持 Windows、macOS 与 Linux 等桌面 C++17 平台。实际原生浏览器嵌入需配合已注册的提供方（如 `VeroScriptWebViewBackend`）。本模块采用 MIT 许可（`LICENSE`）；平台 WebView 运行时条款由所用后端决定。

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/zh-CN/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](index.md) · [zh-TW](../zh-TW/index.md)
