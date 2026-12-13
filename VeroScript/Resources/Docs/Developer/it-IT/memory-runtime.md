# Contratto implementativo della memoria gestita

Il Core possiede i servizi di memoria in `Public/VeroScriptMemory.h` e `Private/Memory/`. Il lowering del compilatore è in `Private/Compiler/VeroScriptCompilerMemory.cpp`, il dispatch di esecuzione in `Private/ExecutionSupport/VeroScriptVmMemory.cpp`. `stdlib/memory.vs` è un punto di ingresso del modulo, non una seconda implementazione. Gli adattatori devono condividere questi servizi e non devono creare registri di identità indipendenti né indebolire i controlli di ownership.

## Invarianti e verifica

Valida la provenienza degli handle fidati prima di accedere a un payload. L'identità degli oggetti utilizza informazioni di ownership debole e non deve né prolungare il ciclo di vita né confondere un indirizzo riutilizzato con il vecchio oggetto. Le regioni mantengono un proprietario condiviso; i descrittori di vista includono offset, lunghezza, generazione e tipo di sola lettura. `FMemoryContext` possiede un dominio di accesso; i contesti worker condividono la contabilizzazione delle quote e hanno thread proprietari distinti. Un chiamabile trattenuto consentito su un altro thread non può comunque trasferire quel dominio.

Ogni operazione, incluso un intervallo di lunghezza zero, valida dominio, generazione, limiti e permesso di scrittura. La crescita di memoria di proprietà contabilizza entrambe le allocazioni prima del commit. Le operazioni bulk verificano la governance ogni 64 KiB e addebitano `ceil(bytes/64)`; le scritture scalari verificano prima di toccare i byte. I lease impediscono modifiche strutturali e accessi ai byte in conflitto. I callback di rilascio vengono eseguiti fuori dai lock del core, una sola volta, e non devono sollevare eccezioni.

## Integrazione host e limiti

Usa `VeroScriptMemory.h` con un `FMemoryContext` persistente, oppure `GetMemoryContext()` di una Sessione C++. L'ABI C usa `vs_interop_memory_*` con esattamente una Sessione o un contesto di chiamata attivo. Il `vs_interop_buffer` esistente rimane un buffer separato per i risultati di serializzazione.

La registrazione esterna trasferisce la responsabilità del rilascio solo in caso di successo. Ogni alias condivide l'invalidazione. I lease di lettura/scrittura escludono accessi in conflitto e modifiche strutturali con `Busy`. Rilascia il token opaco esattamente una volta al termine del lavoro nativo; il rilascio funziona su qualsiasi thread e anche dopo la distruzione della Sessione. Il callback esterno finale viene eseguito fuori dai lock del core e non deve sollevare eccezioni. Un puntatore ottenuto senza un lease è solo un'osservazione immediata.

`MaxBufferBytes` limita ciascuna capacità/lunghezza esterna; `MaxRetainedBytes` conteggia tutta la capacità di proprietà più i byte presi in prestito, incluse sia la vecchia sia la nuova allocazione durante la crescita. Zero significa illimitato. `OwnedBytes`, `BorrowedBytes` e `PeakOwnedBytes` escludono i metadati di VM/oggetti. `Run`, `Clear` e reload non azzerano la contabilizzazione trattenuta. I contesti worker condividono il budget ma hanno domini di accesso separati. Le regioni non possono passare attraverso catture di task, argomenti, valori di ritorno o canali.

C#: `session.Memory`, `SetMemoryLimits`, `using var lease = memory.AcquireLease(bytes, true)`. Python: `session.memory`, `set_memory_limits`, `with memory.acquire_lease(bytes, write=True) as lease`; rilascia i `memoryview` esportati prima di chiudere il lease. Entrambi i binding bloccano (pin) i buffer esterni fino al rilascio finale della regione/lease. I callback nativi interrogano le destinazioni originali `ref`/`const-ref` tramite `vs_interop_memory_call_argument_address`, C# `context.GetArgumentAddress` o Python `current_memory().argument_address`. Le copie marshaled per valore restituiscono `Unsupported`.

## Backend e debug

VM e Mixed sono supportati. AsmJit rifiuta prima dell'ingresso le funzioni sensibili agli indirizzi o i membri di memoria core e utilizza il fallback VM esistente; i builtin di memoria effettivi usano i servizi del core. La governance dell'esecuzione mantiene la policy VM esistente. L'AOT standalone C++/C#/Python rifiuta l'uso effettivo della memoria; un import inutilizzato di `memory`/`core` è consentito. Bytecode e pacchetti memorizzano operazioni, mai puntatori nativi, token di lease o registri di identità. Gli snapshot di oggetti predefiniti rifiutano handle di regione annidati; persisti snapshot di byte espliciti o usa un serializzatore esplicito.

Il debug in pausa visualizza i metadati della memoria core. `variablesReference` di DAP rimane un identificatore di protocollo; `readMemory`/`writeMemory` arbitrari non sono abilitati. I runner Android JNI e iOS riutilizzano il Core e disabilitano gli indirizzi nativi per impostazione predefinita. Le Sessioni C#/Python dirette richiedono una configurazione esplicita di quote e capacità dell'host. Wasm utilizza ID/lunghezze/limiti `bigint` e regioni di proprietà dell'istanza; i callback di lease ricostruiscono le viste della memoria lineare dopo la crescita dell'heap. Le quote delle regioni host Wasm sono distinte dalle quote della Sessione script (16 MiB per regione / 32 MiB trattenuti per impostazione predefinita).

Mantieni `memory.json` nelle directory delle locale del Core, con ID stabili e insiemi di chiavi identici. Testa storage di proprietà/esterno, identità, scadenza delle viste, limiti, lease occupati, ownership dei callback, rilascio cross-thread, teardown della Sessione, reload, snapshot, restrizioni dei worker e rifiuto dei backend. Esegui i test di memoria Core/Cpp/Interop, i contratti di memoria dei binding, i test di distribuzione delle locale e i controlli della documentazione. I test Web devono coprire la crescita dell'heap e l'esclusione dell'input interattivo; l'accettazione su dispositivo mobile rimane separata.


<!-- docs-navigation -->

---

[VeroScript](index.md) · [en-US](../en-US/memory-runtime.md) · [de-DE](../de-DE/memory-runtime.md) · [es-ES](../es-ES/memory-runtime.md) · [fr-FR](../fr-FR/memory-runtime.md) · [it-IT](memory-runtime.md) · [ja-JP](../ja-JP/memory-runtime.md) · [ko-KR](../ko-KR/memory-runtime.md) · [pt-BR](../pt-BR/memory-runtime.md) · [ru-RU](../ru-RU/memory-runtime.md) · [zh-CN](../zh-CN/memory-runtime.md) · [zh-TW](../zh-TW/memory-runtime.md)
