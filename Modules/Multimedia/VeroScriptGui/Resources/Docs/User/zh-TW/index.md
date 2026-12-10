# GUI

Gui 負責控制項樹、建構器、屬性、事件與 ML/CSS；RmlUi 是獨立選擇的配置與繪製實作。

- [框架與 RmlUi 整合](Reference/Framework.md)
- [標記與樣式](Reference/Markup.md)

`vs-gui` / `vs-rmlui`. CMake: `VeroScriptGui` / `VeroScriptRmlUi`; VS: `VS::Gui`.

[VS Code](../../../../../../../Extensions/Editor/VSCode/VeroScriptGuiVSCode/Resources/Docs/User/zh-TW/index.md) · [JetBrains GUI](../../../../../../../Extensions/Editor/JetBrains/VeroScriptGuiJetBrains/Resources/Docs/User/zh-TW/index.md)

`gui-compile` 需要 Application 支援，產生標準 ZIP `.vsapp` 應用程式容器，包含啟動描述、GUI 編譯映像、資源中繼資料及明確嵌入的資源。GUI 檢查／預覽與通用 CLI 檢查／執行／inspect 讀取相同容器。若要使用獨立 Runtime 執行 GUI `.vsapp`，請在專案環境中安裝並啟用 `vs-gui` 與所需的相容後端套件。先前的原始 GUI `.vsapp` 檔案需要重新編譯。後端遵循已安裝環境的服務選擇規則，主程式、專案設定和命令選項可以覆寫預設值；編輯器不會寫死 RmlUi。 [套件管理員](../../../../../../../VeroScriptPackageManager/Resources/Docs/User/zh-TW/index.md)

[教學: 集合、導覽與對話方塊](../../../../../../../Resources/Docs/Tutorials/zh-TW/toolchain/24-gui-collections.md)

自動、明確選擇及停用的統一規則請參閱 [服務後端選擇](../../../../../../../VeroScript/Resources/Docs/User/zh-TW/introduction.md#backend-selection).

## 桌面互動、基礎控制項與 Unicode 17.0.0 字素簇編輯（0.5.1）

- **桌面檔案拖放與非同步原生檔案對話方塊**：Platform / SDL3 / GUI 支援視窗層級多檔案拖放（含可選邏輯座標、無座標回退與模態範圍控制）以及帶父視窗的非同步開啟、儲存與目錄選擇原生對話方塊。
- **基礎鍵盤、焦點與虛擬化多選**：新增視窗內命令與快速鍵（區分實際按鍵消費、IME 與模態作用域）、右鍵與鍵盤右鍵選單、表單標籤關聯與局部 `TabIndex` 順序、模態 `Dialog` 初始焦點及預設／取消動作，以及 `ListView`/`TableView`/`TreeView` 共用的虛擬化多選模型。
- **Unicode 17.0.0 UAX #29 擴充字素簇編輯**：`TextBox` 與 `TextArea` 的刪除與游標導覽對齊 SheenBidi 3.0.0 所用的 Unicode 17.0.0 擴充字素簇邊界，同時保留 `Select(start, end)` 的邏輯碼點半開區間契約。
- **GUI 資源快照原子切換**：`FContext::SwitchResourceSnapshot` 提供三階段預驗證與失敗自動回復。

<!-- docs-navigation -->

---

[使用者文件](../../../../../../../Resources/Docs/User/zh-TW/index.md)

[en-US](../en-US/index.md) · [fr-FR](../fr-FR/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](index.md)
