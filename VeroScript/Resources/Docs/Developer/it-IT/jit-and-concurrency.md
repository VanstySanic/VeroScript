# Servizi JIT e concorrenza del core

[Backend VM sostituibili](vm-backends.md)

<a id="native-abi-version"></a>

`VEROSCRIPT_VERSION_CODE` codifica la versione del prodotto (`VEROSCRIPT_VERSION`) come bit major:8/minor:8/patch:16. L'handshake del modulo JIT e i campi `CoreVersion` di JIT/AOT utilizzano questo stesso valore; il descrittore AOT C lo chiama `core_version`. Non esiste un contatore separato per contratto JIT o versione API. La compatibilità binaria richiede comunque fingerprint degli header pubblici, layout dei descrittori e verifiche di toolchain e piattaforma; AOT verifica anche l'identità di implementazione del Core. Ricompila consumer C++ statici e binari backend con header e librerie corrispondenti. Le versioni di rilascio dei pacchetti rimangono metadati indipendenti.

## Proprietà e selezione

Vedi [Backend VM sostituibili](vm-backends.md#vm-provider-assembly).

[Il modulo opzionale AsmJit](../../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/Developer/it-IT/index.md) possiede IR, lowering, emissione nativa, esecuzione Linear portabile, adattatori ABI, target diretti e scratch di esecuzione. I suoi header privati e le macro di architettura non fanno parte del Core SDK. Il Core riporta `backend-services`; interroga la descrizione della factory selezionata per le capacità target e native effettive.

## Compilazione e invocazione

`EJitCompilationResult` distingue `Ready`, `Unsupported`, `Deferred` e `Failed`. Il codice non supportato e i rinvii per risorse invariate possono usare la VM; un errore di compilazione è un errore. La pubblicazione segue la validazione di ownership, servizi e risorse. L'identità del programma include le generazioni del modulo e dei binding nativi.

`EJitInvocationResult` distingue `NotEntered`, `Returned`, `ControlTransfer` e `Failed`. Solo `NotEntered` consente la riesecuzione nell'interprete. Una volta entrati, errori, `throw`, uscita e cancellazione si propagano senza ripetere effetti collaterali. I valori restituiti vengono verificati dal Core. Gli eseguibili mantengono il proprio codice e il proprietario del modulo; contesti di invocazione, token di frame e viste dati sono in prestito. Dopo una chiamata annidata o una rientranza dell'host, riacquisisci lo storage in prestito di oggetti/contenitori.

Gli header di servizio pubblici sono `VeroScriptJitRuntimeServices.h`, `VeroScriptJitFrameServices.h`, `VeroScriptJitValueServices.h`, `VeroScriptJitCallServices.h` e `VeroScriptJitScalarServices.h`. Preservano la semantica dell'interprete per copia, riferimenti, campi `const`, dispatch dei metodi, notifiche di mutazione, errori e profondità logica di chiamata.

Un proprietario fornito tramite `SetJitProgramOwner` mantiene in vita una generazione di modulo immutabile: non modificarne il contenuto tramite un altro alias mutabile. Sostituisci i moduli a un confine inattivo. L'esecuzione diretta su `VeroScriptVm` non avanza automaticamente la generazione del programma o il proprietario configurati. Se dei valori sopravvivono a un cambio di programma, l'host deve aggiornare tale identità e mantenere in vita il modulo definente per la pulizia o la migrazione supportata. La sostituzione e il ricaricamento della Sessione gestiscono questa identità.

## Policy, statistiche e riutilizzo della Sessione

`FJitPolicy` controlla hotness, tentativi di compilazione, decisioni in cache e compilazione eager. I budget di policy pari a zero significano capacità illimitata. `Vm` aggira il backend; `Mixed` attende l'hotness; `Jit` preferisce la compilazione soggetta alla policy. La governance dell'esecuzione e le capacità del backend selezionano un percorso JIT controllato validato oppure la VM. Debug e percorsi non supportati mantengono la VM.

`bReuseSessionCode` è `true` per impostazione predefinita. Le invocazioni idonee di `Run`, `CallFunction`, `CallMethod` e chiamabili trattenuti prendono in prestito la stessa cache di generazione e la quota cumulativa di compilazione, inclusi i budget di policy illimitati. Il riutilizzo richiede una factory iniettata e una modalità non-VM; esecuzione persistente e callback stabili possono riutilizzare il codice. I cataloghi nativi pubblicano le revisioni a runtime tramite `IHostBindingCatalog::GetRevision()`. Modifiche a policy/configurazione, `Reload` e `Clear` invalidano lo stato trattenuto. Un ricaricamento fallito preserva il programma precedente.

`FSessionJitCacheLimits` ha come valori predefiniti 8 MiB di codice eseguibile e 32 MiB di payload trattenuto; zero non consente alcuna ritenzione per quella categoria. Lo scratch è incluso nel payload trattenuto. Il rifiuto per risorse esegue il fallback senza ripagare la quota di compilazione consumata. `FSessionJitCacheStats` riporta la contabilizzazione consolidata della generazione. `FJitStats` è lo snapshot dell'ultima esecuzione; i contatori di percorso specifici del backend descrivono l'esecuzione effettiva. `NativeTypedLoopExecutions`, `DirectNativeCalls` e `CostModelVmFallbacks` rimangono distinti. Un fallback del modello di costo non è un errore di esecuzione.

## Concorrenza

Il Core possiede creazione di task, join, timeout, cancellazione cooperativa, canali, mutex, semafori e valori sincronizzati. I canali bloccati osservano la chiusura. I worker condividono factory immutabili e il programma di proprietà, mentre istanze, statistiche, scratch ed errori rimangono locali. Il completamento del task rilascia le radici del linguaggio.

## Validazione

Le modifiche richiedono regressioni di contratto, differenziali tra backend, ciclo di vita, debug e concorrenza. Compila il modulo abilitato, disabilitato e abilitato senza emissione nativa. Un albero sorgente separato senza il modulo deve compilare Core e consumer C++. Preserva i gate prestazionali esistenti e testa l'iniezione esplicita dell'SDK.

<a id="construction-dispatch"></a>

Durante la costruzione o la distruzione, i target virtuali devono essere risolti attraverso la fase corrente del ciclo di vita del Core. `bConstructionIncomplete` e `bDestroying` richiedono questo controllo; `GetTypeName` e `RuntimeTypeIndex` continuano a descrivere l'oggetto effettivo e il layout dei campi. Un'ottimizzazione deve declinare prima degli effetti collaterali quando non può preservare il dispatch di fase e non deve riutilizzare una normale cache virtuale del tipo effettivo. Le chiamate non virtuali esplicitamente associate e gli ingressi di costruttori nativi selezionati dal Core mantengono i propri percorsi esistenti.

## Diagnostiche di esecuzione

`PlanReason` / `PlannedKind` descrivono il piano corrente in cache al momento dell'interrogazione dello snapshot. `Fallbacks` conserva gli eventi storici di rifiuto di quell'esecuzione, incluse le decisioni di warm-up prima di una compilazione riuscita.

La raccolta dettagliata utilizza il dispatch strumentato della VM ufficiale, che può ridurre la fusione di istruzioni ed esporre confini di chiamata Core aggiuntivi. I suoi tempi e conteggi di confine non rappresentano una misura del percorso disabilitato. I contatori aggregati di ingresso effettivo rimangono disponibili senza raccolta dettagliata.

`NativeLeafEntries` / `NativeCfgEntries` contano gli artefatti compilati. `NativeLeafExecutions` / `NativeCfgExecutions` contano gli ingressi eseguibili effettivi, inclusi quelli terminati con errori. Ingressi controllati, cicli tipizzati e chiamate dirette annidate mantengono i propri contatori separati. `ScalarNativeFastPathCalls` conta solo il fast-path nativo scalare dell'host. Gli ingressi Linear, Bridge e trampoline VM hanno contatori separati. Questi eventi si sovrappongono e non devono essere sommati come chiamate script indipendenti.

Configura `FJitPolicy::Diagnostics` prima dell'esecuzione: imposta `MaxFunctions` (ad esempio 128), `MaxDepth` (256) e facoltativamente `bMeasureTime`. Dopo l'esecuzione, interroga `VeroScriptVm::GetJitDiagnostics()` o `VeroScriptSession::GetLastJitDiagnostics()`. I record contengono l'identità della funzione nell'ambito della generazione, modulo, tipi di ingresso effettivi, esiti, istogrammi di fallback e nanosecondi inclusivi/self opzionali. Vengono registrati solo i confini di chiamata Core; operazioni inlined e ricorsione nativa diretta senza ingresso Core non hanno record separati. I tempi inclusivi si sovrappongono; il tempo self sottrae solo i figli registrati. L'esecuzione più esterna azzera lo snapshot; rientranza e pulizia appartengono a quell'esecuzione. Anche `ResetJitStats()` lo azzera.

Imposta `MaxSites` insieme a `MaxFunctions` per raccogliere record limitati sui siti di ciclo e chiamata diretta. `BytecodeOffset` identifica una posizione nel piano JIT eseguito. L'inlining può spostare gli offset rispetto al bytecode originale della funzione. Usa le diagnostiche sorgente per le posizioni nel sorgente.

Il valore predefinito `MaxFunctions=0` non esegue allocazioni di record, letture dell'orologio né logging. La raccolta è limitata a 4096 funzioni, profondità 32768 e 4096 byte per nome/motivo. `DroppedRecords` indica una copertura parziale. Disabilita la misurazione dei tempi per una raccolta di soli conteggi. Esegui i benchmark con le diagnostiche disabilitate ed esegui un passaggio diagnostico separato.

`GetFunctionReason()` / `GetFunctionFallbackReason()` espongono le decisioni di compilazione e l'ultimo rifiuto a runtime, inclusi i piani VM riusciti. Le limitazioni obbligatorie su eccezioni, `ref` e ownership sono distinte dalla selezione del modello di costo; le restrizioni a runtime sconosciute usano `RuntimeGuard`. `CostModelVmFallbacks` esclude i fallback obbligatori di `finally`/`ref`. Un ragionevole fallback VM rimane parte della normale policy di esecuzione.

`finally` mantiene l'unwinding del Core e la pulizia limitata. Ordine/conteggio dei getter e stato esplicito di binding rimangono invariati. Un'espressione scalare limitata può aggiornare una singola cattura per riferimento semplice scrivibile senza callback o governance; catture multiple/con alias, wrapper di sola lettura, origini di mutazione e probe falliti mantengono l'esecuzione canonica. Le cache di lookup dei frame riutilizzate sono protette da funzione, modulo e generazione.

I contatori aggregati sono mappati tramite le API esistenti C Interop, C++, C# e Python. Gli snapshot dettagliati sono disponibili in Core/C++. Ricompila Core, VM, JIT, Interop e consumer nativi corrispondenti dopo queste modifiche a layout/servizi pubblici.

<!-- docs-navigation -->

---

[Documentazione sviluppatori](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/it-IT/index.md)

Lingua: [en-US](../en-US/jit-and-concurrency.md) · [de-DE](../de-DE/jit-and-concurrency.md) · [es-ES](../es-ES/jit-and-concurrency.md) · [fr-FR](../fr-FR/jit-and-concurrency.md) · [it-IT](jit-and-concurrency.md) · [ja-JP](../ja-JP/jit-and-concurrency.md) · [ko-KR](../ko-KR/jit-and-concurrency.md) · [pt-BR](../pt-BR/jit-and-concurrency.md) · [ru-RU](../ru-RU/jit-and-concurrency.md) · [zh-CN](../zh-CN/jit-and-concurrency.md) · [zh-TW](../zh-TW/jit-and-concurrency.md)
