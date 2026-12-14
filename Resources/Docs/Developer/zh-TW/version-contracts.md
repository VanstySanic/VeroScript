# 版本與契約規範

本頁集中登記 VeroScript 維護的六層版本與相容性契約、目前 0.8.1 生效值、唯一權威定義位置與升級觸發條件。自動化一致性校驗位於 `Resources/Tools/Packaging/tests/test_veroscript_version_contracts.py`。

## 六層契約總表

| 層級 | 契約識別 | 目前 0.8.1 生效值 | 定義位置 | 升級觸發條件 |
| --- | --- | --- | --- | --- |
| 1. 產品版本 | `VEROSCRIPT_VERSION`、`nativeVersion`、48 項已登記業務及模組/GUI/SDK/編輯器清單 | `0.8.1`（`{0, 8, 1}`，含 `Java`、`Media`、`CEF`、`WebView`、`GuiMedia`/`GuiCEF`/`GuiWebView` 共 48 項業務） | `VeroScript/Public/VeroScriptVersion.h`、`Resources/Tools/Packaging/ReleaseVersions.json`、`Modules/Multimedia/VeroScriptGui/Public/VeroScriptGuiVersion.h` | 任何面向使用者的主/次/修訂版本發布。產品版本號本身不得單獨替代二進位格式或 ABI 校驗。 |
| 2. 位元組碼魔數與獨立版本 | `VEROSCRIPT_BC_MAGIC`、`VEROSCRIPT_BC_VERSION`、`VEROSCRIPT_BYTECODE_LAYOUT` | 魔數：永久固定 `"VSBC"`（`0x43425356`）；版本：`0.7.1`（`{0, 7, 1}`）（0.8.1 沿用不變）；佈局：`0x71C4B8E29A530F61ull` | `VeroScript/Public/VeroScriptBytecode.h`、`VeroScript/Public/VeroScriptVersion.h`、`VeroScript/Public/VeroScriptBytecodeIO.h` | `VEROSCRIPT_BC_MAGIC` 永久固定為 `"VSBC"`，禁止更改魔數。僅在指令集、序列化結構或已編譯語意不變量變更時遞增 `VEROSCRIPT_BC_VERSION`；二進位佈局變更時更新 `VEROSCRIPT_BYTECODE_LAYOUT`。舊 `.vsbc` 快取自動失效並重建。 |
| 3. 二進位套件映像（`VSPK`） | `VEROSCRIPT_PACKAGE_MAGIC`、`VEROSCRIPT_PACKAGE_FORMAT_MAJOR`、`VEROSCRIPT_PACKAGE_FORMAT_MINOR` | 魔數：永久固定 `"VSPK"`（`0x4B505356`）；格式：`1.1` | `VeroScript/Public/VeroScriptPackage.h` | `VSPK` 魔數永久固定，僅約束 `.vslib` 與已編譯 `.vsapp` 內嵌 `program/entry.bin` 映像（區別於第 6 層外層 `.vsapp` ZIP 描述及第 2 層 `.vsbc` 啟動快取）。不相容映像在載入前直接拒絕，須自原始碼重建。 |
| 4. C Interop ABI | `VS_INTEROP_ABI_VERSION`、`veroscript/interop-identity.json`（`REL-05`） | `0x00000102`（ABI `0.1.2`）；Python wheel 身分檔 `veroscript/interop-identity.json` | `VeroScriptInterop/Public/VeroScriptInterop.h`（與 `VeroScriptInterop/Private/VeroScriptInterop.def` 及 `VeroScriptInterop/Private/Tests/VeroScriptInteropCHeaderTest.c` 維持三向一致） | 僅在匯出 C ABI 符號、呼叫慣例、結構欄位佈局或列舉語意變更時遞增。0.8.1 維持 `0x00000102` 不變；各語言分發包透過 `verify_bound_interop` 核對同批 Core/Interop 綁定，Python wheel 另隨包附帶 `veroscript/interop-identity.json`（`REL-05`）約束內嵌原生 Interop 身分。 |
| 5. Core 自動雜湊契約 | `VEROSCRIPT_JIT_PUBLIC_ABI`、`VEROSCRIPT_CORE_IMPLEMENTATION_ID`、`VEROSCRIPT_NATIVE_EXTENSION_CONTRACT` | 建置期自動產生的 SHA-256 雜湊 | `VeroScript/CMakeLists.txt` -> `Generated/VeroScriptJitBuild.h` | 全自動計算，嚴禁手動編輯。當參與雜湊的 `VeroScript/Public/*.h`、`VeroScript/Private/*` 或 `Shared/Private/*` 變更時自動更新，確保 Core、VM、AsmJit 與原生擴充同構匹配。 |
| 6. 外層 `.vsapp` ZIP 描述、Runtime、建置與套件鎖清單 | `veroscript-app.json`、`veroscript-app.files.json`、`veroscript-runtime.json`、`veroscript-build.json`、`veroscript-lock.json`、`PackageManagerCapabilityVersion`、`CompileInputProofVersion`、Build `cacheRevision`、記憶體重用鍵、C++ `.vsbc` 快取鍵與證明邊車 | App/AppFiles/Runtime/Build：`formatVersion = "0.1.1"`；Package/Lock/InstallState/Deployment：`"0.2.1"`；Project/Component/Registry：`"0.1.1"`；能力版本：`"0.8.1"`；`CompileInputProofVersion = 3`；Build `cacheRevision = 7`；記憶體鍵：`vs-prep-v2`、`vs-pqs-v3`、`proof:v3`；C++ 檔案快取鍵：`"vs-env-vsbc-v2"`，證明邊車：`"vs-env-proof-v1"`（`ver=3`） | `VeroScriptApplication/Resources/Schemas/*.schema.json`、`VeroScriptBuild/Resources/Schemas/veroscript-build.schema.json`、`VeroScriptPackageManager/Public/VeroScriptPackageContracts.h`、`VeroScriptPackageManager/Resources/Schemas/*.schema.json`、`VeroScript/Public/VeroScriptCompileInputs.h`、`VeroScriptBuild/Private/VeroScriptBuild.cpp`、`Extensions/Language/Cpp/VeroScriptCpp/Private/VeroScriptEngineInternal.cpp` | 外層 `.vsapp` ZIP 容器負責描述 Schema、`requirements.coreVersion` 目標 Core 精確校驗與外置鎖身分綁定（`source` 入口由目標 Core 編譯，`compiled-image` 入口同時校驗第 3 層 `VSPK`）。當 Schema、鎖檔或快取／證明規則發生不相容變更時遞增對應版本或識別（`vs-env-vsbc-v2`、`vs-env-proof-v1`、`CompileInputProofVersion`、`cacheRevision`）。 |

## 磁碟增量快取契約（`CORE-11`，`VSIC v3`）

`CORE-11` 與 `INC-01..06` 維護獨立於 `.vsbc` 啟動快取、`.vslib`/`.vsapp`（`VSPK`）映像與外層 `.vsapp` ZIP 容器的本機磁碟增量編譯快取：

- **分片命名與標頭契約**：依模組落盤為 `mod_<sha256_24>.vsic`，包含 `Magic = "VSIC"`、`FormatVersion = 3`、建置期 `VEROSCRIPT_CORE_IMPLEMENTATION_ID` 契約字串、SHA-256 載荷摘要與無裸指標的 `FRelocatableFunctionRecord`（攜帶 `ProofFormatVersion`、`ProgramSurfaceDigest`、`ParameterScopeDigest`、完整區域靜態常數中繼資料與傳遞編譯期相依性證明）。舊版 `VSIC v1` 與 `VSIC v2` 分片會自動失效並平滑升級。
- **落盤、淘汰與工作階段預算**：寫入採用暫存檔原子重新命名；目錄容量受 `FCompileOptions::IncrementalCacheMaxBytes`（預設 `64 MiB`）約束，依修改時間（mtime）有界淘汰；`FCompileReuseSession` 另支援透過 `FCompileReuseSessionOptions`（PIMPL 建構函式多載）設定記憶體重用預算。
- **靜默降級為記憶體編譯**：遇契約／版本不符、分片損毀、`Cacheable = false` 編譯處理器、編譯警告或目錄唯讀／不可寫時，自動失效或靜默降級為記憶體編譯，不影響正常建置結果。
- **與已凍結格式／ABI 之邊界**：`VSIC v3` 僅作用於本機編譯快取，**不改變**已凍結的 `VSBC` 位元組碼格式、`.vsapp`/`.vslib`（`VSPK`）套件結構或 C Interop ABI `0x102`。

## 動態 GUI 擴充橋接 ABI（`GUI-28`）

動態載入的 `vs-gui-*` 擴充套件（`VeroScriptGuiMedia`、`VeroScriptGuiCEF`、`VeroScriptGuiWebView`）透過 `Modules/Multimedia/VeroScriptGui/Public/VeroScriptGuiExtensionBridge.h` 定義的窄橋接與 `VeroScriptGui` 綁定：

- **查詢入口與版本**：擴充匯出 `veroscript_gui_extension_query`（`GuiExtensionQuerySymbol`），並在 `FGuiExtensionHostBridge` 與 `FGuiExtensionDescriptor` 兩側校驗 `GuiExtensionBridgeAbiVersion = 1`。
- **二進位相容指紋**：`FGuiExtensionDescriptor` 攜帶 `PointerSize`（`sizeof(void*)`）及由 `GetGuiExtensionAbiFingerprint()` 產生的 `BuildAbiFingerprint`（編譯器、CRT／標準函式庫與指標寬度），在初始化前即拒絕不相容的動態擴充二進位。

## 校驗規則

1. `VEROSCRIPT_BC_MAGIC` 永久固定為 `"VSBC"`（`0x43425356`），禁止引入替代魔數。
2. 凡涉及位元組碼或套件格式的不相容語意邊界，必須通過新舊讀端雙向拒載實測，以及舊 `.vsbc` 啟動快取自動失效重建回歸。
3. 修改上述任一契約檔案後，須執行 `python -m unittest discover -s Resources/Tools/Packaging/tests -p "test_veroscript_version_contracts.py"` 核驗一致性。

<!-- docs-navigation -->

---

[開發文件](index.md)

語言: [en-US](../en-US/version-contracts.md) · [de-DE](../de-DE/version-contracts.md) · [es-ES](../es-ES/version-contracts.md) · [fr-FR](../fr-FR/version-contracts.md) · [it-IT](../it-IT/version-contracts.md) · [ja-JP](../ja-JP/version-contracts.md) · [ko-KR](../ko-KR/version-contracts.md) · [pt-BR](../pt-BR/version-contracts.md) · [ru-RU](../ru-RU/version-contracts.md) · [zh-CN](../zh-CN/version-contracts.md) · [zh-TW](version-contracts.md)
