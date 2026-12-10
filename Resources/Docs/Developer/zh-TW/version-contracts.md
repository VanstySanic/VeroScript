# 版本與契約規範

本頁集中登記 VeroScript 維護的六層版本與相容性契約、目前 0.5.1 生效值、唯一權威定義位置與升級觸發條件。自動化一致性校驗位於 `Resources/Tools/Packaging/tests/test_veroscript_version_contracts.py`。

## 六層契約總表

| 層級 | 契約識別 | 目前 0.5.1 生效值 | 定義位置 | 升級觸發條件 |
| --- | --- | --- | --- | --- |
| 1. 產品版本 | `VEROSCRIPT_VERSION`、`nativeVersion`、40 項已登記業務及模組/GUI/SDK/編輯器清單 | `0.5.1`（`{0, 5, 1}`，含 `Java` 共 40 項業務） | `VeroScript/Public/VeroScriptVersion.h`、`Resources/Tools/Packaging/ReleaseVersions.json`、`Modules/Multimedia/VeroScriptGui/Public/VeroScriptGuiVersion.h` | 任何面向使用者的主/次/修訂版本發布。產品版本號本身不得單獨替代二進位格式或 ABI 校驗。 |
| 2. 位元組碼魔數與獨立版本 | `VEROSCRIPT_BC_MAGIC`、`VEROSCRIPT_BC_VERSION`、`VEROSCRIPT_BYTECODE_LAYOUT` | 魔數：永久固定 `"VSBC"`（`0x43425356`）；版本：`0.5.1`（`{0, 5, 1}`）；佈局：`0xD5F91E6A8B704C32ull` | `VeroScript/Public/VeroScriptBytecode.h`、`VeroScript/Public/VeroScriptVersion.h`、`VeroScript/Public/VeroScriptBytecodeIO.h` | `VEROSCRIPT_BC_MAGIC` 永久固定為 `"VSBC"`，禁止更改魔數。僅在指令集、序列化結構或已編譯語意不變量變更時遞增 `VEROSCRIPT_BC_VERSION`；二進位佈局變更時更新 `VEROSCRIPT_BYTECODE_LAYOUT`。舊 `.vsbc` 快取自動失效並重建。 |
| 3. 二進位套件格式版本 | `VEROSCRIPT_PACKAGE_MAGIC`、`VEROSCRIPT_PACKAGE_FORMAT_MAJOR`、`VEROSCRIPT_PACKAGE_FORMAT_MINOR` | 魔數：永久固定 `"VSPK"`（`0x4B505356`）；格式：`1.1` | `VeroScript/Public/VeroScriptPackage.h` | `VSPK` 魔數永久固定。`.vslib` 或 `.vsapp` 容器框架、內嵌中繼資料或語意邊界變更時遞增次/主版本（0.5.1 由 `1.0` 升至 `1.1`，涵蓋泛型別名開放記錄、雙層 `const` 介面與形參中繼資料）。不相容套件在載入前直接拒絕。 |
| 4. C Interop ABI | `VS_INTEROP_ABI_VERSION` | `0x00000102`（ABI `0.1.2`） | `VeroScriptInterop/Public/VeroScriptInterop.h`（與 `VeroScriptInterop/Private/VeroScriptInterop.def` 及 `VeroScriptInterop/Private/Tests/VeroScriptInteropCHeaderTest.c` 維持三向一致） | 僅在匯出 C ABI 符號、呼叫慣例、結構欄位佈局或列舉語意變更時遞增。0.5.1 維持 `0x00000102` 不變；各語言分發包另透過 `verify_bound_interop` 核對同批 Core/Interop 綁定。 |
| 5. Core 自動雜湊契約 | `VEROSCRIPT_JIT_PUBLIC_ABI`、`VEROSCRIPT_CORE_IMPLEMENTATION_ID`、`VEROSCRIPT_NATIVE_EXTENSION_CONTRACT` | 建置期自動產生的 SHA-256 雜湊 | `VeroScript/CMakeLists.txt` -> `Generated/VeroScriptJitBuild.h` | 全自動計算，嚴禁手動編輯。當參與雜湊的 `VeroScript/Public/*.h`、`VeroScript/Private/*` 或 `Shared/Private/*` 變更時自動更新，確保 Core、VM、AsmJit 與原生擴充同構匹配。 |
| 6. 應用、Runtime、建置與套件鎖清單 | `veroscript-app.json`、`veroscript-app.files.json`、`veroscript-runtime.json`、`veroscript-build.json`、`veroscript-lock.json`、`PackageManagerCapabilityVersion`、`.vsbc.proof` | App/AppFiles/Runtime/Build：`formatVersion = "0.1.1"`；Package/Lock/InstallState/Deployment：`"0.2.1"`；Project/Component/Registry：`"0.1.1"`；能力版本：`"0.5.1"`；快取證明：`"vs-env-proof-v1"` | `VeroScriptApplication/Resources/Schemas/*.schema.json`、`VeroScriptBuild/Resources/Schemas/veroscript-build.schema.json`、`VeroScriptPackageManager/Public/VeroScriptPackageContracts.h`、`VeroScriptPackageManager/Resources/Schemas/*.schema.json`、`Extensions/Language/Cpp/VeroScriptCpp/Private/VeroScriptEngineInternal.cpp` | 當 Schema、鎖檔或安裝/快取證明發生不相容變更時遞增對應 `formatVersion` 或證明識別；向後相容的可選增量欄位（如 `environment.provision = "locked"` 與 `extensions.lockedProvisioning`）保持現行格式版本並明確宣告能力。 |

## 校驗規則

1. `VEROSCRIPT_BC_MAGIC` 永久固定為 `"VSBC"`（`0x43425356`），禁止引入替代魔數。
2. 凡涉及位元組碼或套件格式的不相容語意邊界，必須通過新舊讀端雙向拒載實測，以及舊 `.vsbc` 啟動快取自動失效重建回歸。
3. 修改上述任一契約檔案後，須執行 `python -m unittest discover -s Resources/Tools/Packaging/tests -p "test_veroscript_version_contracts.py"` 核驗一致性。

<!-- docs-navigation -->

---

[開發文件](index.md)

語言: [en-US](../en-US/version-contracts.md) · [fr-FR](../fr-FR/version-contracts.md) · [ja-JP](../ja-JP/version-contracts.md) · [ko-KR](../ko-KR/version-contracts.md) · [zh-CN](../zh-CN/version-contracts.md) · [zh-TW](version-contracts.md)
