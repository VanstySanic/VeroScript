# 版本與相容性


版本資訊同時影響原始碼、位元組碼快取、應用程式套件、函式庫套件和宿主綁定。部署時應讓這些元件使用相互相容的語言和執行時期版本。

可以使用以下命令查看實際安裝版本：

```powershell
veroscript --version
```

## 檔案格式相容性

Core 位元組碼格式有獨立版本，`veroscript --version` 會同時顯示原生版本和位元組碼版本。Interop C ABI 為 `0.1.2`（`0x102`）。WebAssembly 使用獨立的 ABI `0.1.1`。位元組碼載入器要求格式版本與魔數完全匹配。請從原始碼重建舊開發版本產生的 `.vsbc`、`.vsapp` 與 `.vslib`；不提供這些舊二進位檔案的相容性。

- `.vs` 是原始檔案，通常需要由對應版本的編譯器重新檢查；
- `.vsbc` 是位元組碼快取，不應作為跨版本發佈格式；
- `.vsapp` 是可執行應用程式套件，執行階段和套件版本必須匹配；
- `.vslib` 是函式庫套件，公開宣告、套件版本和執行階段必須保持相容。

版本升級後，應重新執行 `--check`，重新建置套件，並在使用 AOT 或宿主綁定時重新產生或驗證本機產物。

目前長度及線性索引 API 使用 `int64`。即使 `--version` 顯示相同產品版本，也須從原始碼重建此次變更之前產生的二進位套件及位元組碼快取。升級時使用相符的標準庫，並重新產生 AOT 成品。

## 語言能力邊界

目前實作不提供腳本指標語意；尾置 `requires (...)` 子句、`concept` 宣告、`template<Concept T>` 簡寫（在文件規定的 v1 範圍內）、可變參數巨集的 `__VA_OPT__`、Lambda 引用擷取、引用回傳和執行階段反射已經屬於公開能力。圖形介面也不屬於核心執行階段。檔案中的能力清單以目前實作和版本說明為準，不應把 C++ 中存在的語法自動推斷為 VeroScript 能力。

## 宿主綁定相容性

`find_package(VeroScript ...)` 使用已安裝 SDK 的套件版本。預建置的繫結可能要求與建置時使用的 SDK 版本及建置完全相同。可安裝原生套件的 `requires.core` 會核對 Runtime 的原生版本。重用時也須符合封存檔記錄的 ABI、目標與相依性需求。 [原生套件目標需求](../../../../../../VeroScriptPackageManager/Resources/Docs/User/zh-TW/authoring.md#native-package-targets)

宿主綁定不僅依賴函式名稱，還依賴參數類型、傳回類型、容器元素類型、鍵值類型和宿主物件生命週期。修改這些邊界時，應同時更新綁定目錄、宿主程式碼和腳本呼叫方，並進行完整的檢查和執行驗證。

## 製品、映像與快取格式邊界

升級與部署時需區分四個獨立層次：

- **外層 `.vsapp` ZIP 容器**：由 `veroscript-app.json` 與 `veroscript-app.files.json` 描述並校驗 `requirements.coreVersion` 目標 Core 精確匹配與外置鎖身分。`source` 入口依目標 Core 編譯，`compiled-image` 入口（`program/entry.bin`）亦會校驗內嵌 `VSPK` 映像。
- **內嵌 `VSPK` 二進位套件映像**：永久固定魔數 `VSPK`（`1.1`），用於 `.vslib` 函式庫與已編譯 `.vsapp` 入口映像。舊版不相容 `.vslib` 與已編譯 `.vsapp` 在載入前即被拒絕，必須自原始碼重建。
- **受管 `.vsbc` 啟動快取**：永久固定魔數 `VSBC` 及獨立位元組碼版本（`0.7.1`）。過期 `.vsbc` 啟動快取會自動失效並依新版本重建。
- **本機 `VSIC v3` 磁碟增量快取**：可選的依模組編譯快取（`mod_<sha256_24>.vsic`，`FormatVersion = 3`，校驗 `VEROSCRIPT_CORE_IMPLEMENTATION_ID` 與 SHA-256 載荷摘要；與編譯輸入證明版本 `CompileInputProofVersion = 3` 分別獨立管理）。舊版 `VSIC v1`/`v2` 分片以及任何不符、損毀、警告或不可寫目錄均靜默降級為記憶體編譯，不影響 `VSBC`、`VSPK` 或 C Interop ABI `0x102`。

<!-- docs-navigation -->

---

[使用者文件](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/zh-TW/index.md)

語言: [en-US](../../en-US/language-reference/versioning.md) · [de-DE](../../de-DE/language-reference/versioning.md) · [es-ES](../../es-ES/language-reference/versioning.md) · [fr-FR](../../fr-FR/language-reference/versioning.md) · [it-IT](../../it-IT/language-reference/versioning.md) · [ja-JP](../../ja-JP/language-reference/versioning.md) · [ko-KR](../../ko-KR/language-reference/versioning.md) · [pt-BR](../../pt-BR/language-reference/versioning.md) · [ru-RU](../../ru-RU/language-reference/versioning.md) · [zh-CN](../../zh-CN/language-reference/versioning.md) · [zh-TW](versioning.md)
