# Debug di una Session esistente

Questo bridge non seleziona alcun backend VM. Prima di eseguire, configurare esplicitamente un backend con `VmDebugCapability` come descritto in [Integrazione host](embedding.md); il collegamento di un debugger non fornisce un interprete.

Installare `ISessionDebugBridge` da `VeroScriptSessionDebug.h` tramite `SetDebugBridge` prima dell'esecuzione. `BeginExecution` può restituire un debugger condiviso per la chiamata corrente; ciò seleziona il debug VM senza ripetere una chiamata JIT già in esecuzione. Sono coperti `Run`, costruzione di oggetti, chiamate a metodi/funzioni, callable trattenuti e valori predefiniti delle classi. `EndExecution` viene eseguito una volta per ogni callback di inizio, inclusi i casi di errore e di srotolamento delle eccezioni. I worker non rappresentano contesti aggiuntivi di questo bridge.

Tutti i callback del bridge e le operazioni di ispezione, valutazione, mutazione e ripresa della VM in pausa appartengono al thread di controllo della Session. Un callback di arresto deve elaborare lì le richieste mentre l'esecuzione è in pausa. Solo `RequestPause()` e l'annullamento sono controlli cross-thread: usare lo stesso `FExecutionControl::RequestCancel()` condiviso oppure `Session::RequestCancel()` con ciclo di vita garantito della Session. Le viste prese in prestito su programma, binding, overlay sorgente e nome dell'entry point scadono al ritorno dal callback. Copiare i metadati necessari; gli overlay sorgente riflettono la configurazione corrente, non uno snapshot congelato del sorgente. Pubblicare separatamente le revisioni di sorgenti e binding.

<a id="debug-disconnect-lifetime"></a>

La disconnessione rilascia la connessione in pausa secondo la politica dell'host; di per sé non annulla l'esecuzione né distrugge la Session. `Detached` viene eseguito alla rimozione/sostituzione e prima della distruzione della Session. Svuotare i callback senza attendere lavoro accodato sullo stesso thread di controllo. Prima del teardown, rilasciare l'esecuzione in pausa, richiedere l'annullamento se previsto, attendere il completamento dell'esecuzione e l'arresto del trasporto, quindi distruggere la Session. Reimpostare un token di annullamento scattato prima di riutilizzarlo. I callback nativi bloccanti richiedono la propria cooperazione.

[DAP](../../../../../../../VeroScriptTooling/Resources/Docs/User/it-IT/debugging.md)

<!-- docs-navigation -->

---

[Documentazione utente](../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../en-US/session-debugging.md) · [de-DE](../de-DE/session-debugging.md) · [es-ES](../es-ES/session-debugging.md) · [fr-FR](../fr-FR/session-debugging.md) · [it-IT](session-debugging.md) · [ja-JP](../ja-JP/session-debugging.md) · [ko-KR](../ko-KR/session-debugging.md) · [pt-BR](../pt-BR/session-debugging.md) · [ru-RU](../ru-RU/session-debugging.md) · [zh-CN](../zh-CN/session-debugging.md) · [zh-TW](../zh-TW/session-debugging.md)
