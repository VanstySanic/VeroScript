# WebView

## 使用服務

`VeroScript::WebView` 定義了與後端無關的原生 WebView 服務契約（`webview` / `veroscript.webview` / `0.1.0`）。宿主透過 `WebView::GetGlobalProviderRegistry()` 選擇提供者，並將原生父控制代碼（含 `EHostHandleKind::Win32Hwnd`、`CocoaNSView` 或 `GtkWidget` 的 `FNativeParentHost`）傳入工作階段。

`ISession` 提供 `Navigate`、`Reload`、`Stop`、`GoBack`、`GoForward`、`PostMessageToPage`、`ExecuteScript`、`SetBounds`（含 `FBounds::DisplayScale`）、`SetVisible`、`Focus`、`NotifyParentClosing` 與 `Close`。`FCapabilities` 揭露平台能力限制（如 `bRequiresMainUiThread` 與 `bSupportsOverlayComposition`），`FSessionEventGuard` 負責過濾過期導覽結果並抑制關閉後的回呼。

## SDK 與整合

```cmake
find_package(VeroScriptWebView 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::WebView)
```

套件名稱：`vs-webview`。透過 `-DVEROSCRIPT_BUILD_WEBVIEW=ON`（預設 `OFF`；啟用 `VEROSCRIPT_BUILD_WEBVIEW_BACKEND=ON` 或 `VEROSCRIPT_BUILD_GUI_WEBVIEW=ON` 時自動開啟）啟用。此原生 C++17 靜態函式庫不相依於 Core、GUI 或任何平台 WebView SDK，可獨立使用。

- [WebView Backend](../../../../../Backend/VeroScriptWebViewBackend/Resources/Docs/User/zh-TW/index.md) · [GUI WebView](../../../../../VeroScriptGuiWebView/Resources/Docs/User/zh-TW/index.md)
- [CEF](../../../../../VeroScriptCEF/Resources/Docs/User/zh-TW/index.md) · [GUI](../../../../../VeroScriptGui/Resources/Docs/User/zh-TW/index.md)

## 平台支援與授權

作為純契約與事件守衛函式庫，支援 Windows、macOS 與 Linux 等桌面 C++17 平台。實際原生瀏覽器嵌入需搭配已註冊的提供者（如 `VeroScriptWebViewBackend`）。本模組採用 MIT 授權（`LICENSE`）；平台 WebView 執行期條款由所用後端決定。

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/zh-TW/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](index.md)
