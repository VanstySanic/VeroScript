# Runtime 0.2.1

- Windows CLI 能辨識 UTF-8 路徑中支援的副檔名，即使檔名包含系統字碼頁以外的字元。
- 主機宣告對應能力時，偵錯配接器支援預備啟動和附加至預備程式。相容主機可回報協程狀態變更，並在協程暫停期間維持偵錯連線。請參閱[預備主機偵錯](../../../../VeroScriptTooling/Resources/Docs/User/zh-TW/debugging.md#prepared-host-debugging)。
- 語言伺服器會在適用的語法位置辨識協程。若 LSP 重新命名回報單獨的 CR，請將涉及的文件轉換為 LF 或 CRLF 再試一次。請參閱[重新命名與換行字元](../../../../VeroScriptTooling/Resources/Docs/User/zh-TW/lsp.md#rename-line-endings)。

升級時，請完整安裝或解壓縮[配套 Runtime](../../../../VeroScriptInstaller/Resources/Docs/User/zh-TW/index.md)，包含標準程式庫與 `Vm/` 目錄，並以 `veroscript --version` 確認實際使用的執行檔。請在部署前重建舊位元組碼和應用程式。即使 `.vsapp` 內含原始碼，其資訊清單也要求精確符合 Core 版本。請參閱[應用程式容器](../../../../VeroScriptApplication/Resources/Docs/User/zh-TW/index.md)及 [CLI 參考](../../../../VeroScriptCli/Resources/Docs/User/zh-TW/index.md)。

---

[發行說明](index.md) · [Core 0.2.1 發行導覽](core-0.2.1.md)

<!-- locale-navigation -->

[English](../en-US/runtime-0.2.1.md) · [Deutsch](../de-DE/runtime-0.2.1.md) · [Español](../es-ES/runtime-0.2.1.md) · [Français](../fr-FR/runtime-0.2.1.md) · [Italiano](../it-IT/runtime-0.2.1.md) · [日本語](../ja-JP/runtime-0.2.1.md) · [한국어](../ko-KR/runtime-0.2.1.md) · [Português](../pt-BR/runtime-0.2.1.md) · [Русский](../ru-RU/runtime-0.2.1.md) · [简体中文](../zh-CN/runtime-0.2.1.md) · **繁體中文**
