# Runtime 0.2.1

- Su Windows, la CLI riconosce ora le estensioni file supportate su percorsi UTF-8 anche quando il nome file contiene caratteri esterni alla code page di sistema.
- L'adattatore di debug supporta avvio preparato e collegamento a programma preparato quando l'host dichiara la capacità corrispondente. Un host compatibile può segnalare l'attività delle coroutine mantenendo aperta la connessione di debug durante la sospensione. Vedere [debug di host preparati](../../../../VeroScriptTooling/Resources/Docs/User/it-IT/debugging.md#prepared-host-debugging).
- Il language server riconosce la sintassi delle coroutine nei contesti appropriati. Se una rinomina LSP segnala un ritorno a capo CR isolato, convertire i documenti interessati in LF o CRLF e riprovare. Vedere [fine riga nella rinomina](../../../../VeroScriptTooling/Resources/Docs/User/it-IT/lsp.md#rename-line-endings).

Per un aggiornamento, installare o estrarre il [Runtime corrispondente](../../../../VeroScriptInstaller/Resources/Docs/User/it-IT/index.md) comprensivo della sua libreria standard e della directory `Vm/`. Verificare l'eseguibile selezionato con `veroscript --version`. Ricompilare bytecode e applicazioni precedenti prima della distribuzione. Anche un `.vsapp` basato su sorgenti dichiara la versione Core esatta nel proprio manifest applicazione. Vedere [contenitori di applicazioni](../../../../VeroScriptApplication/Resources/Docs/User/it-IT/index.md) e il [riferimento CLI](../../../../VeroScriptCli/Resources/Docs/User/it-IT/index.md).

---

[Note di rilascio](index.md) · [Guida al rilascio Core 0.2.1](core-0.2.1.md)

<!-- locale-navigation -->

[English](../en-US/runtime-0.2.1.md) · [Deutsch](../de-DE/runtime-0.2.1.md) · [Español](../es-ES/runtime-0.2.1.md) · [Français](../fr-FR/runtime-0.2.1.md) · **Italiano** · [日本語](../ja-JP/runtime-0.2.1.md) · [한국어](../ko-KR/runtime-0.2.1.md) · [Português](../pt-BR/runtime-0.2.1.md) · [Русский](../ru-RU/runtime-0.2.1.md) · [简体中文](../zh-CN/runtime-0.2.1.md) · [繁體中文](../zh-TW/runtime-0.2.1.md)
