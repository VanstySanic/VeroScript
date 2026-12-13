# Installer 生命週期與安全性

## component 與 staging

`Core/` 負責 manifest validation、bundle archive、package metadata、path safety、platform information、retry 與 install engine。 `App/` 負責 graphical host 與 localized progress；`Tool/` 負責 bundle/build entry point。Core 可脫離 graphical app 使用。

installation 對 selected component 進行 stage、verify copied file、寫 installation record，並 commit transition。record 跟蹤 product identity、component root、owned file、manifest fingerprint、runtime PATH mutation。

變更 PATH 或 live component directory 前，engine 在每個 affected component root 旁寫 atomic transaction journal，並持有 exclusive per-parent-directory transaction lock。

`LoadRecordAsync`僅讀取安裝記錄與交易狀態。先在精靈選擇「復原安裝」，或用 Tool 的 `recover --record <path>` 命令明確復原後再重試。

Windows PATH 變更共用每位使用者的鎖。復原在持鎖時再次核對所選日誌。回復只刪除帶有本次交易歸屬標記的作用中目錄。Windows PATH 只有在有寫入記錄，且原始值及登錄類型仍與寫入結果一致時才復原。已提交的交易只進行清理，最後刪除權威標記。

installation 會在 old record load 前檢查 selected destination root，及提供時包含 `ExistingInstallRecordPath` 的 root。這支援以 different new destination retry interrupted relocation。state 為 `prepared`、`committed`、`rolledback`；terminal journal 是 cleanup marker，不得 replay PATH change。

## 安全邊界

destination root 不得與 protected payload 或彼此 overlap。managed destination/ancestor 檢查 link。relative path 在 intended root 下 resolve；traversal、absolute escape、foreign entry、ambiguous ownership 均 fail closed。retried filesystem operation 不能讓 partial operation 成為 successful。

## repair、relocation 與 uninstall

舊目錄移入備份後，安裝程式會核對非託管檔案，寫入持久提交前再核對一次。發現差異時停止作業，復原會保留最新原始檔案。提交後的清理只移除舊安裝記錄涵蓋的檔案。外部程式仍可能透過已開啟的控制代碼寫入，安裝程式會在同層備份中保留非託管原始檔案並顯示路徑。舊的「已安裝的應用程式」登錄項目在提交前保留歸屬標記，復原可還原受管理的欄位。

repair 要求 record 的 product version/platform/architecture/manifest fingerprint。relocation 在 move 前 validate existing/sibling record、ownership、destination safety、staged path。uninstall 先 stage all unowned file，再 remove owned PATH entry，並將所有 component 作為 one recoverable transaction commit。它只 remove recorded file/owned PATH entry，preserve unowned file。durable commit 前 failure 會 rollback；failed rollback 留下 journal/backup 供 next recovery。durable commit 後的 cleanup failure 不會將 success report 為 failure。

operation active 或等待 recovery 時，不要手動 delete transaction journal、stage directory、backup。應以 original record/root reopen 同一 product operation。recovery 再次 failure 時保留檔案，inspect reported filesystem/PATH error 後再 retry。

## Unix Shell 設定檔安全契約（`INSTALL-01`）

在 Linux 與 macOS 上，Shell 設定檔的 `PATH` 更新嚴格執行以下交易契約：

- **真實路徑正規化鎖定**：在取得鎖與寫入前先對符號連結做真實路徑正規化（例如 macOS 的 `/var` -> `/private/var`），防止鎖分裂或符號連結越界。
- **日誌持久化**：設定檔修改與復原診斷統一落盤至持久化安裝日誌，而不僅停留於暫時終端輸出。
- **合併外部編輯**：寫入前重讀並保留安裝程式託管區塊以外的使用者外部修改，不覆蓋使用者自訂設定。
- **跨 `$SHELL` 變更的解除安裝還原**：解除安裝時依據安裝紀錄中保存的實際設定檔路徑還原，並僅移除安裝程式託管的 `PATH` 區塊，即使 `$SHELL` 已切換亦能準確清理。

## 迴歸測試涵蓋範圍

test suite 覆蓋 install、update、relocation、optional-component removal、repair、uninstall、user-file preservation、PATH ownership。recovery case 包括 multi-parent journal reconciliation、stale terminal journal、GUI startup 前 record loading、透過 old record root retry relocation。依[發行驗收流程](release-validation.md)驗證候選產物並記錄結果，區分引擎測試與人工 GUI 測試。

<!-- docs-navigation -->

---

[開發文件](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/zh-TW/index.md)

語言: [en-US](../en-US/lifecycle-and-safety.md) · [de-DE](../de-DE/lifecycle-and-safety.md) · [es-ES](../es-ES/lifecycle-and-safety.md) · [fr-FR](../fr-FR/lifecycle-and-safety.md) · [it-IT](../it-IT/lifecycle-and-safety.md) · [ja-JP](../ja-JP/lifecycle-and-safety.md) · [ko-KR](../ko-KR/lifecycle-and-safety.md) · [pt-BR](../pt-BR/lifecycle-and-safety.md) · [ru-RU](../ru-RU/lifecycle-and-safety.md) · [zh-CN](../zh-CN/lifecycle-and-safety.md) · [zh-TW](lifecycle-and-safety.md)
