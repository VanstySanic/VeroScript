# 建置程式庫與應用

前提是匹配且含 Build/Application 服務的 CLI、可寫目錄與分發 hello 範例。僅使用腳本內容，不需原生提供者安裝或網路服務。

將 `/absolute/hello` 換成實際系統絕對路徑；Windows 例如 `C:/work/hello`。

1. 透過資訊清單連結找到 `hello` 範例，將整個範例目錄複製到選定的可寫入絕對路徑，保留 `src` 和 `package`。先檢查計畫，再使用 `release` 設定建置 `application` 目標。所需的程式庫會自動建置。

   [veroscript-build.json](../../../../../VeroScriptBuild/Resources/Examples/hello/veroscript-build.json)

```sh
veroscript build --path /absolute/hello --profile release --target application --plan --json
veroscript build --path /absolute/hello --profile release --target application
veroscript /absolute/hello/dist/release/portable/application/sample.vsapp
```

2. 計畫顯示相依圖但不執行自訂步驟。成功產生 dist/release/portable/application/sample.vsapp 與庫，執行印 result: 42、回傳0。先修復計畫/建置錯誤，不能以生成檔案代表執行成功。

3. 將庫回答改為43，重取計畫並建置，預期 result: 43。不要修改生成容器，以原始碼與設定為輸入。

[Build](../../../../../VeroScriptBuild/Resources/Docs/User/zh-TW/index.md) · [Application](../../../../../VeroScriptApplication/Resources/Docs/User/zh-TW/index.md)

## 原始碼輸入

- [veroscript-build.json](../../../../../VeroScriptBuild/Resources/Examples/hello/veroscript-build.json)
- [src/main.vs](../../../../../VeroScriptBuild/Resources/Examples/hello/src/main.vs)
- [src/library.vs](../../../../../VeroScriptBuild/Resources/Examples/hello/src/library.vs)
- [package/veroscript-package.json](../../../../../VeroScriptBuild/Resources/Examples/hello/package/veroscript-package.json)
- [package/scripts/library.vs](../../../../../VeroScriptBuild/Resources/Examples/hello/package/scripts/library.vs)

## 外置鎖定相依桌面端實作

將相依改為首次執行時依鎖檔安裝的步驟如下：

1. 在 `veroscript-build.json` 中使用非 `portable` 的具體桌面目標（`"platform": "host"`），專案根目錄保留 `veroscript-project.json` 與 `veroscript.lock`，並設定 `"environment": {"mode": "external", "provision": "locked"}` 的 `bundle` 目標。
2. 建置應用程式包（`veroscript build --path /absolute/project`）。
3. 依序驗證首次執行前的唯讀檢查（`--check` 與 `--no-install` 不建立 `--application-data-root` 並回傳非 0）、首次冷啟動、暖啟動，以及純消費 Runtime 手動匯出安裝：

```sh
veroscript-runtime --check --offline --application-data-root /absolute/data-root /absolute/ext-locked.vsapp
veroscript-runtime --offline --application-data-root /absolute/data-root /absolute/ext-locked.vsapp -- arg1
veroscript-runtime --offline --no-install --application-data-root /absolute/data-root /absolute/ext-locked.vsapp -- arg1
veroscript-runtime --check --offline --application-data-root /absolute/data-root /absolute/ext-locked.vsapp

# 純消費 Runtime 手動匯出與離線鎖定安裝：
veroscript-runtime --export-dependencies /absolute/export-dir /absolute/ext-locked.vsapp
veroscript install --path /absolute/export-dir --locked --offline
veroscript-runtime --path /absolute/export-dir /absolute/ext-locked.vsapp -- arg1
```

預期結果：首次 `--check` 退出非 0 且不寫入 `/absolute/data-root`；冷啟動完成鎖定環境安裝並正常輸出；暖啟動與第二次 `--check` 重用既有環境直接回傳成功；`--export-dependencies` 匯出 `veroscript-project.json` 與 `veroscript.lock` 供離線安裝。

<!-- docs-navigation -->

---

[教學](../index.md)

語言: [en-US](../../en-US/toolchain/23-application-build.md) · [de-DE](../../de-DE/toolchain/23-application-build.md) · [es-ES](../../es-ES/toolchain/23-application-build.md) · [fr-FR](../../fr-FR/toolchain/23-application-build.md) · [it-IT](../../it-IT/toolchain/23-application-build.md) · [ja-JP](../../ja-JP/toolchain/23-application-build.md) · [ko-KR](../../ko-KR/toolchain/23-application-build.md) · [pt-BR](../../pt-BR/toolchain/23-application-build.md) · [ru-RU](../../ru-RU/toolchain/23-application-build.md) · [zh-CN](../../zh-CN/toolchain/23-application-build.md) · [zh-TW](23-application-build.md)
