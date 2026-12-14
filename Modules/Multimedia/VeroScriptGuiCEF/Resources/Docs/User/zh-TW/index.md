# GUI CEF

## 使用服務

`VeroScript::Gui::CefExt` 提供 `FCefViewWidget`（`CefView`），將離屏 `VeroScript::Cef` 瀏覽器嵌入 GUI 控制項樹，透過 `FExternalTextureSurface` 與帶裁剪的 `FPaintContext::DrawTexture` 上傳並繪製 BGRA8 影格，同時搭配 `RequestFrame()` 喚醒宿主。

透過 `FCefViewWidget::Create(Host, Service, Options, Error)` 建立執行個體，使用 `BindGraphicsDevice` 繫結圖形裝置並於所屬執行緒呼叫 `SyncLayoutToSession` 與 `Synchronize`，支援 `Navigate`、`Reload`、`StopLoad`、`GoBack`、`GoForward`、`Resize`、`SetHidden`、`SetFocus`、`PostMessageToPage` 與 `ExecuteJavaScript`。關閉單一 `FCefViewWidget` 會安全丟棄遲到重繪與回呼，不影響同行程內的其他 CEF 檢視。在腳本（`VeroScriptGuiCEF.vs`）中可使用 `VS::Gui::Cef::CefView`。

## SDK 與整合

```cmake
find_package(VeroScriptGuiCEF 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::GuiCEF)
```

套件名稱：`vs-gui-cef`。透過 `-DVEROSCRIPT_BUILD_GUI=ON -DVEROSCRIPT_BUILD_GUI_CEF=ON`（預設 `OFF`，自動啟用 `VeroScriptCEF`）啟用。相依於 `VeroScript::Gui`、`VeroScript::CEF` 與 `VeroScript::Graphics`，並建置動態 GUI 擴充 `VeroScriptGuiCEFModule`（`VeroScript::GuiCEFModule`）供 `FGuiExtensionRegistry` 載入。

- [CEF](../../../../../VeroScriptCEF/Resources/Docs/User/zh-TW/index.md) · [GUI WebView](../../../../../VeroScriptGuiWebView/Resources/Docs/User/zh-TW/index.md)
- [GUI](../../../../../VeroScriptGui/Resources/Docs/User/zh-TW/index.md)

## 平台支援與授權

支援建置 `VeroScriptGui` 與 `VeroScriptCEF` 的桌面端 Windows、macOS 與 Linux。提供 `-DVEROSCRIPT_CEF_ROOT=<path>` 可啟用完整 Chromium 離屏算繪；未提供時底層 `VeroScriptCEF` 執行於診斷回退模式。VeroScript 程式碼採用 MIT 授權（`LICENSE`）；CEF/Chromium 再分發聲明義務沿用 `VeroScriptCEF`。

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/zh-TW/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](index.md)
