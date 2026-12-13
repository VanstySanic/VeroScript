# GUI WebView

## 使用服務

`VeroScript::Gui::WebViewExt` 提供 `FWebViewWidget`（`WebView`），在 GUI 版面區域內託管原生 `VeroScript::WebView` 子檢視，並同步軸對齊邊界與檢視埠 DPI 縮放。

透過 `FWebViewWidget::Create(Host, Options, Error)` 建立執行個體，呼叫 `SyncBoundsFromLayout` 或 `ApplyBounds` 同步幾何位置，支援 `Navigate`、`Reload`、`Stop`、`GoBack`、`GoForward`、`PostMessageToPage`、`ExecuteScript`、`SetVisible` 與 `Focus`。當後端不支援安全疊加合成且存在強制回應遮擋時，`SetModalOccluded(true)` 會自動隱藏原生子檢視直至遮擋解除；`ReturnFocusToBaseGui` 與 `FocusFallbackTarget` 確保 Tab 焦點平穩交還至基礎 GUI。在腳本（`VeroScriptGuiWebView.vs`）中可使用 `VS::Gui::WebView::WebView`。

## SDK 與整合

```cmake
find_package(VeroScriptGuiWebView 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::GuiWebView)
```

套件名稱：`vs-gui-webview`。透過 `-DVEROSCRIPT_BUILD_GUI=ON -DVEROSCRIPT_BUILD_GUI_WEBVIEW=ON`（預設 `OFF`，自動啟用 `VeroScriptWebView`）啟用。僅相依於 `VeroScript::Gui` 與 `VeroScript::WebView`，在連結期與 WebView2、WKWebView、WebKitGTK 完全解耦。同時建置動態 GUI 擴充 `VeroScriptGuiWebViewModule`（`VeroScript::GuiWebViewModule`），匯出 `veroscript_gui_extension_query` 供 `FGuiExtensionRegistry` 載入。

- [WebView](../../../../../VeroScriptWebView/Resources/Docs/User/zh-TW/index.md) · [WebView Backend](../../../../../Backend/VeroScriptWebViewBackend/Resources/Docs/User/zh-TW/index.md)
- [GUI CEF](../../../../../VeroScriptGuiCEF/Resources/Docs/User/zh-TW/index.md) · [GUI](../../../../../VeroScriptGui/Resources/Docs/User/zh-TW/index.md)

## 平台支援與授權

支援啟用 `VeroScriptGui` 與 `VeroScriptWebView` 的桌面端 Windows、macOS 與 Linux。實際原生算繪相依於已註冊的 `WebView::IService` 提供者（如 `VeroScriptWebViewBackend`）及有效的 `FNativeParentHost`。VeroScript 程式碼採用 MIT 授權（`LICENSE`）；平台 WebView 聲明義務沿用 `VeroScriptWebViewBackend`。

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/zh-TW/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](index.md)
