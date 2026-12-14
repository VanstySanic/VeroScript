# WebView Backend

## 使用服務

`VeroScript::WebView::Backend` 為 `VeroScript::WebView` 提供原生平台 WebView 提供者：Windows 上為 `webview2`（Edge WebView2），macOS 上為 `wkwebview`（`WKWebView`），Linux 上為 `webkitgtk`（`WebKitGTK`）。

可呼叫 `ProbeNativeRuntime(BrowserExecutableFolder)` 取得 `FNativeRuntimeInfo`（平台支援狀態、執行期可用性、提供者 ID、所需父控制代碼類型、執行期版本與診斷資訊），透過 `CreateNativeService(Error, BrowserExecutableFolder)` 直接建立服務，或呼叫 `RegisterNativeProvider()` 註冊至 `WebView::GetGlobalProviderRegistry()`。

## SDK 與整合

```cmake
find_package(VeroScriptWebViewBackend 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::WebViewBackend)
```

套件名稱：`vs-webview-backend`。透過 `-DVEROSCRIPT_BUILD_WEBVIEW_BACKEND=ON`（預設 `OFF`）啟用。Windows 需透過 `-DVEROSCRIPT_WEBVIEW2_ROOT=<path>` 指定解壓後的 `Microsoft.Web.WebView2` NuGet 目錄（含 `WebView2.h` 與 `WebView2LoaderStatic.lib`）；macOS 自動連結系統 `Cocoa` 與 `WebKit` 框架；Linux 透過 `pkg-config` 探測 `webkit2gtk-4.1` 與 `gtk+-3.0`。Windows 或 Linux 缺少平台 SDK 時會建置為診斷回退模式（`VEROSCRIPT_WEBVIEW2_HAS_SDK=0` / `VEROSCRIPT_WEBKITGTK_HAS_SDK=0`）。

- [WebView](../../../../../../VeroScriptWebView/Resources/Docs/User/zh-TW/index.md) · [GUI WebView](../../../../../../VeroScriptGuiWebView/Resources/Docs/User/zh-TW/index.md)
- [CEF](../../../../../../VeroScriptCEF/Resources/Docs/User/zh-TW/index.md) · [GUI](../../../../../../VeroScriptGui/Resources/Docs/User/zh-TW/index.md)

## 平台支援與授權

Windows 需要 Win32 STA `HWND` 父宿主與 Edge WebView2 執行期；macOS 需要 Cocoa 主執行緒 `NSView`；Linux 需要支援 `webkit2gtk-4.1` 的 GTK3 `GtkWidget` 容器。VeroScript 封裝程式碼採用 MIT 授權（`LICENSE`）。Microsoft Edge WebView2 SDK 適用 Microsoft WebView2 SDK 授權條款（[`NOTICE.WebView2.txt`](../../../../Resources/Licenses/NOTICE.WebView2.txt)），WebKitGTK / GTK+ 3 採用 LGPL-2.1-or-later 與 BSD 類授權（[`NOTICE.WebKitGTK.txt`](../../../../Resources/Licenses/NOTICE.WebKitGTK.txt)）。

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/zh-TW/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](index.md)
