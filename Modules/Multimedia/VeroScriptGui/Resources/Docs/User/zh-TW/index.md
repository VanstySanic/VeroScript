# GUI

Gui 負責控制項樹、建構器、屬性、事件與 ML/CSS；RmlUi 是獨立選擇的配置與繪製實作。

- [框架與 RmlUi 整合](Reference/Framework.md)
- [標記與樣式](Reference/Markup.md)

`vs-gui` / `vs-rmlui`. CMake: `VeroScriptGui` / `VeroScriptRmlUi`; VS: `VS::Gui`.

[VS Code](../../../../../../../Extensions/Editor/VSCode/VeroScriptGuiVSCode/Resources/Docs/User/zh-TW/index.md) · [JetBrains GUI](../../../../../../../Extensions/Editor/JetBrains/VeroScriptGuiJetBrains/Resources/Docs/User/zh-TW/index.md)

`gui-compile` 需要 Application 支援，產生標準 ZIP `.vsapp` 應用程式容器，包含啟動描述、GUI 編譯映像、資源中繼資料及明確嵌入的資源。GUI 檢查／預覽與通用 CLI 檢查／執行／inspect 讀取相同容器。若要使用獨立 Runtime 執行 GUI `.vsapp`，請在專案環境中安裝並啟用 `vs-gui` 與所需的相容後端套件。先前的原始 GUI `.vsapp` 檔案需要重新編譯。後端遵循已安裝環境的服務選擇規則，主程式、專案設定和命令選項可以覆寫預設值；編輯器不會寫死 RmlUi。 [套件管理員](../../../../../../../VeroScriptPackageManager/Resources/Docs/User/zh-TW/index.md)

[教學: 集合、導覽與對話方塊](../../../../../../../Resources/Docs/Tutorials/zh-TW/toolchain/24-gui-collections.md)

自動、明確選擇及停用的統一規則請參閱 [服務後端選擇](../../../../../../../VeroScript/Resources/Docs/User/zh-TW/introduction.md#backend-selection).

## 桌面互動、控制項體系、多視窗與擴充能力（0.6.1）

- **桌面檔案拖放、非同步檔案對話方塊與平台服務**：Platform / SDL3 / GUI 支援多檔案 `DropFiles`（含可選邏輯座標、視窗層級回退、模態範圍控制與獨立文字拖放）、具提供者代次/視窗/類型/`requestId` 路由的非同步開啟/儲存/目錄原生對話方塊（`Context::ShowFileDialog`、`FileDialogOptions`、`FileDialogResult`），以及 `Context` 桌面平台服務接線（型別化剪貼簿、視窗狀態、顯示縮放、系統主題、減少動態效果/高對比、開啟/定位/列印本機檔案、系統匣、原生選單列、桌面通知與檔案拖出）。
- **命令、焦點、控制項與已驗證多選**：視窗內命令與快速鍵（尊重按鍵消費、IME、過期弱作用域與模態作用域）、右鍵與鍵盤右鍵選單、`label-for`、局部 `tab-index`、模態 `initial-focus`/`default-action`/`cancel-action`、`ListView`/`TableView`/`TreeView` 已驗證虛擬化多選（`SelectionMode`、`SelectedKeys`、`SelectedKeysChanged`，相容單選 `SelectedKey`）、動畫 `OnComplete`（`Completed`/`Cancelled`/`Replaced`）、三態 `CheckBox`、不確定態 `ProgressBar`、可搜尋 `ComboBox`、`FormField`、鍵盤焦點 `ToolTip`（`OpenOnFocus`）與 `ResolveDescription`。
- **表格、虛擬化、響應式網格、手勢與工作台控制項**：`TableView` 欄寬調整/重排/儲存格行內編輯/型別化排序篩選分組及固定欄；不定高虛擬列、`TreeView` 虛擬化（`SetVirtualTree`）與宣告式 ML `bind:items`/`item-template`/`row-height`/`overscan`；響應式表單 `Grid`（`FGridTrack`、`FGridBreakpoint`、`ColumnSpan`/`RowSpan`）；2D `Transform` 動畫與逆變換命中測試、`ImagePreview` 觸控捏合/雙指旋轉（`PinchGesture`）及宣告式 VSWCSS `transition`；`DatePicker`、`TimePicker`、`ColorPicker`、`RichText`、`ToolBar`、`StatusBar`、`DockPanel` 與 `DockWorkspace`（`SerializeLayout`/`RestoreLayout`）。
- **多視窗、拖放、無障礙、工具鏈、外置 CSS 與擴充**：多視窗 `Gui::FApplication`、視窗內指標/鍵盤拖放（`FInWindowDragDropSession`）與跨視窗面板遷移（`FCrossWindowPanelMigrator`）、無障礙語意快照（`CaptureAccessibilitySnapshot`）與 Win64 UIA 橋接（`FWin32UiaBridge`）、`gui-preview --inspect` 與 JetBrains GUI 同步、確定性回歸錄製/重播（`FGuiRecorder`/`FGuiReplayer`）、零腳本重編的外置 `.vswcss` 熱重載與多 Context 原子切換（`SwitchResourceSnapshot` / `SwitchResourceSnapshotAtomic`）、動態 `vs-gui-*` 擴充橋接（`VeroScriptGuiExtensionBridge.h`）、共享外部紋理繪製（`FExternalTextureSurface`、`FPaintContext::DrawTexture`）與 `FContext::SetWakeupCallback`，以及 Unicode 17.0.0 UAX #29 O(1) 字素簇編輯。

- **可選 GUI 獨立擴充模組（`vs-gui-media`、`vs-gui-cef`、`vs-gui-webview`）**：建構於動態 `vs-gui-*` 擴充橋之上並獨立安裝（CMake 預設 `OFF`，不影響基礎 GUI 建置）：`vs-gui-media`（`VeroScriptGuiMedia`，依託 `VeroScriptMedia` + `VeroScriptMediaGStreamer`）提供媒體播放控制項；`vs-gui-cef`（`VeroScriptGuiCEF`，依託 `VeroScriptCEF`）提供離屏 Chromium 共享外部紋理繪製與 JS 橋接；`vs-gui-webview`（`VeroScriptGuiWebView`，依託 `VeroScriptWebView` + `VeroScriptWebViewBackend`）提供系統原生網頁檢視（Windows WebView2、macOS WKWebView、Linux WebKitGTK）。

<!-- docs-navigation -->

---

[使用者文件](../../../../../../../Resources/Docs/User/zh-TW/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](index.md)
