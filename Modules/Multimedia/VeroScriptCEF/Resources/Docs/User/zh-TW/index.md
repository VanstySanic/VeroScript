# CEF

## 使用服務

`VeroScript::Cef` 提供無需原生子視窗的離屏 Chromium Embedded Framework（CEF）瀏覽器服務（`cef` / `veroscript.cef` / `0.1.0`）。

先透過 `FBrowserService::ProbeRuntime(Config)` 校驗輔助行程執行檔與 CEF 資源完整性，再呼叫 `Initialize(Config, Error)`、驅動 `DoMessageLoopWork()`（搭配 `OnScheduleMessagePumpWork` 處理閒置排程），並透過 `CreateSession(Options, Error)` 建立 `IBrowserSession`。工作階段交付含 `DirtyRects` 與 `DeviceScaleFactor` 的自持有 BGRA8 `FPaintFrame`，支援 `Navigate`、`Reload`、`StopLoad`、`GoBack`、`GoForward`、`Resize`、`SetHidden`、`SetFocus`、`PostMessageToPage`、`ExecuteJavaScript` 以及滑鼠、滾輪與鍵盤輸入轉發。

## SDK 與整合

```cmake
find_package(VeroScriptCEF 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::CEF)
```

套件名稱：`vs-cef`。透過 `-DVEROSCRIPT_BUILD_CEF=ON`（預設 `OFF`；啟用 `VEROSCRIPT_BUILD_GUI_CEF=ON` 時自動開啟）並指定 `-DVEROSCRIPT_CEF_ROOT=<path>` 連結隔離的 CEF 二進位發行版。建置產物包含 `VeroScript::CEF` 與子行程執行檔 `VeroScriptCefHelper`（建置後會自動將 CEF 執行期與 `Resources/` 複製至輔助行程旁）。未提供 `VEROSCRIPT_CEF_ROOT` 時會建置為診斷回退模式（`VEROSCRIPT_CEF_HAS_SDK=0`）。

- [GUI CEF](../../../../../VeroScriptGuiCEF/Resources/Docs/User/zh-TW/index.md) · [WebView](../../../../../VeroScriptWebView/Resources/Docs/User/zh-TW/index.md)
- [GUI](../../../../../VeroScriptGui/Resources/Docs/User/zh-TW/index.md)

## 平台支援與授權

支援桌面端 Windows（`Release/libcef.lib`）、macOS（`Release/Chromium Embedded Framework.framework`）與 Linux（`Release/libcef.so`）。VeroScript 封裝程式碼採用 MIT 授權（`LICENSE`）。CEF 採用 BSD 3-Clause 授權並包含 Chromium 及第三方元件；隨應用程式分發 CEF 執行期二進位檔時必須附帶所選 CEF 發行版的 `LICENSE.txt` 與 Chromium 致謝/聲明（詳見 [`NOTICE.txt`](../../../../Resources/Licenses/NOTICE.txt)）。

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/zh-TW/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](index.md)
