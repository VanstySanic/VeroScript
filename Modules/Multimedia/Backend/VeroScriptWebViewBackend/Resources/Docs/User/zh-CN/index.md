# WebView Backend

## 使用服务

`VeroScript::WebView::Backend` 为 `VeroScript::WebView` 提供原生平台 WebView 提供方：Windows 上为 `webview2`（Edge WebView2），macOS 上为 `wkwebview`（`WKWebView`），Linux 上为 `webkitgtk`（`WebKitGTK`）。

可调用 `ProbeNativeRuntime(BrowserExecutableFolder)` 获取 `FNativeRuntimeInfo`（平台支持状态、运行时可用性、提供方 ID、所需父句柄类型、运行时版本与诊断信息），通过 `CreateNativeService(Error, BrowserExecutableFolder)` 直接创建服务，或调用 `RegisterNativeProvider()` 注册至 `WebView::GetGlobalProviderRegistry()`。

## SDK 与集成

```cmake
find_package(VeroScriptWebViewBackend 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::WebViewBackend)
```

包名：`vs-webview-backend`。通过 `-DVEROSCRIPT_BUILD_WEBVIEW_BACKEND=ON`（默认 `OFF`）启用。Windows 需通过 `-DVEROSCRIPT_WEBVIEW2_ROOT=<path>` 指定解压后的 `Microsoft.Web.WebView2` NuGet 目录（含 `WebView2.h` 与 `WebView2LoaderStatic.lib`）；macOS 自动链接系统 `Cocoa` 与 `WebKit` 框架；Linux 通过 `pkg-config` 探测 `webkit2gtk-4.1` 与 `gtk+-3.0`。Windows 或 Linux 缺少平台 SDK 时会构建为诊断回退模式（`VEROSCRIPT_WEBVIEW2_HAS_SDK=0` / `VEROSCRIPT_WEBKITGTK_HAS_SDK=0`）。

- [WebView](../../../../../../VeroScriptWebView/Resources/Docs/User/zh-CN/index.md) · [GUI WebView](../../../../../../VeroScriptGuiWebView/Resources/Docs/User/zh-CN/index.md)
- [CEF](../../../../../../VeroScriptCEF/Resources/Docs/User/zh-CN/index.md) · [GUI](../../../../../../VeroScriptGui/Resources/Docs/User/zh-CN/index.md)

## 平台支持与许可

Windows 需要 Win32 STA `HWND` 父宿主与 Edge WebView2 运行时；macOS 需要 Cocoa 主线程 `NSView`；Linux 需要支持 `webkit2gtk-4.1` 的 GTK3 `GtkWidget` 容器。VeroScript 封装代码采用 MIT 许可（`LICENSE`）。Microsoft Edge WebView2 SDK 适用 Microsoft WebView2 SDK 许可条款（[`NOTICE.WebView2.txt`](../../../../Resources/Licenses/NOTICE.WebView2.txt)），WebKitGTK / GTK+ 3 采用 LGPL-2.1-or-later 与 BSD 类许可（[`NOTICE.WebKitGTK.txt`](../../../../Resources/Licenses/NOTICE.WebKitGTK.txt)）。

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/zh-CN/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](index.md) · [zh-TW](../zh-TW/index.md)
