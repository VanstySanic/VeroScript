# Embedding e sessione C++

## Engine stateless

`VeroScriptEngine` espone `CheckSource`, `CheckFile`, `RunSource` e `RunFile` per i chiamanti che non necessitano di stato persistente. Le operazioni su file possono utilizzare la directory della cache bytecode. Etichette sorgente, flussi di input, flussi di output, flussi di errore, politica sugli import circolari e politica di accesso a livello di progetto sono parametri espliciti. Il risultato contiene informazioni di successo/fallimento e diagnostiche strutturate; una riga di errore scritta su un flusso non sostituisce l'oggetto risultato.

## Sessione stateful

`VeroScriptSession` gestisce il modulo caricato, le registrazioni host, i bridge di input/output, la configurazione runtime e lo stato opzionale di hot reload. Il flusso normale è:

1. Costruire una sessione con un `IEngineHost`.
2. Applicare la configurazione e registrare funzioni native o tipi host.
3. Caricare sorgente, un file o un pacchetto validato, oppure compilare ed eseguire il commit di un modulo.
4. Eseguire, chiamare una funzione/un metodo, ispezionare valori o enumerare metadati.
5. Eseguire clear o reload solo quando le precondizioni di stato dell'operazione lo consentono.

Configurazione, caricamento, compilazione, commit, ricaricamento, pulizia e mutazioni dei binding vengono rifiutati mentre è in corso un'esecuzione. `LoadFile` registra il percorso di ricaricamento basato su file. `LoadSource` non ne crea alcuno. Le operazioni di ricaricamento validano la sostituzione e il tipo di pacchetto prima del commit.

## Valutazione e valori

`Run(ERunMode::Eval)` esegue l'inizializzazione del modulo senza chiamare `main`. Le variabili globali tra chiamate persistono solo con `SetHotReloadEnabled(true)`. Le chiamate a funzioni e metodi possono restituire `FValue`, costruire oggetti, accedere a campi/globali e trattenere callable. Un callable trattenuto viene rilasciato esplicitamente e può essere configurato per l'invocazione solo sul thread proprietario. I serializzatori esterni operano sul tipo runtime registrato e sulla versione codificata; serializzazione, deserializzazione ed enumerazione dei riferimenti sono operazioni distinte.

## Binding host e metadati

La registrazione copre funzioni native, tipi host, template di tipi host generici, membri, operatori, callback di clonazione, tipi ereditabili, enum con ambito (scoped) e factory di sottoclassi. Gli errori di registrazione sono segnalati tramite ID diagnostici stabili. La reflection enumera tipi caricati, campi, metodi, funzioni, globali, enum e interfacce ed è un accesso ai metadati di sola lettura.

## JIT e pulizia

<a id="session-jit-cache"></a>

Il riutilizzo richiede una factory selezionata, una policy effettiva non-VM e `FJitPolicy::bReuseSessionCode`. Le invocazioni idonee di `Run`, `CallFunction`, `CallMethod` e callable trattenuti condividono una cache di generazione e una quota di compilazione. Un valore zero per `MaxCompileAttempts` o `MaxCachedEntries` significa illimitato, non disabilitato. Le sessioni persistenti e i callback stabili possono riutilizzare il codice; i cataloghi nativi devono pubblicare una revisione runtime tramite `IHostBindingCatalog::GetRevision()`. L'esecuzione nativa governata può riutilizzare il codice quando il backend fornisce tutte le capacità di governance richieste; la Session preserva quel contesto di capacità tra le VM. Modifiche a configurazione, policy, backend, modulo o binding invalidano il codice trattenuto; un ricaricamento fallito preserva il programma precedente. I valori predefiniti sono 8 MiB eseguibili e 32 MiB di payload trattenuto. `GetJitCacheStats` riporta la contabilizzazione consolidata della generazione; `GetLastJitStats` descrive l'invocazione più recente, non la memoria dell'intero processo.

## Governance dell'esecuzione

`SetExecutionLimits` accetta limiti di istruzioni e di tempo reale (wall-clock); zero significa illimitato per il campo corrispondente. `SetExecutionControl` installa un oggetto di annullamento condiviso thread-safe e `RequestCancel` può essere chiamato mentre `Run` è attivo. L'annullamento è cooperativo e non termina mai forzatamente un callback nativo né rende sicuro uno stato host non sincronizzato.

`SetCapabilities` controlla gli effetti collaterali della libreria standard quali operazioni su file, ambiente, console e task. Il Core applica questi permessi sui percorsi interpretati e nativi supportati. Impostare `bAllowProcessDirectoryChange` su `false` per negare `chdir` anche quando sono consentite le scritture sull'ambiente; `chdir` richiede entrambi i permessi. `SetExecutionBackend` seleziona `Vm`, `Mixed` o `Jit`. La modalità `Mixed` governata usa la VM per default; `SetJitPolicy` con `FJitPolicy::bEnableControlledMixed=true` abilita l'esecuzione nativa dinamica. La modalità `Jit` esplicita e il Core AOT statico selezionato in `Mixed` sono indipendenti da tale interruttore. Capacità di governance mancanti selezionano la VM prima dell'ingresso; debug, intervalli di inizializzazione trattenuti e pulizia delimitata utilizzano la VM.

## Chiamate, intercettazione e persistenza

La superficie pubblica di chiamata include `HasFreeFunction`, `HasInstanceMethod`, `CallFunction`, `CallMethod`, `CallMethodBypassingInterceptor`, `ConstructObject`, `RetainCallable`, `InvokeCallable`, accesso a campi/globali, `ApplyClassDefaults` ed enumerazione reflection. Il metodo di bypass salta solo l'intercettore dell'ingresso selezionato. Il corpo di un metodo può comunque effettuare chiamate annidate che vengono intercettate normalmente. Proprietà del callable trattenuto, modalità solo thread proprietario, cattura debole di `this` e invalidazione per generazione di modulo rimangono regole esplicite di ciclo di vita.

`RegisterExternalSerializer`, `SerializeObject`, `DeserializeObject` ed `EnumerateObjectReferences` utilizzano i contratti Interop di serializzazione e di riferimenti presi in prestito. `Reload`, `ReloadCompiledModule` e `ReloadPackage` preparano e validano le sostituzioni in modo transazionale; un'inizializzazione fallita mantiene l'ultimo modulo funzionante e segnala una diagnostica strutturata.

## Quote di byte trattenuti

Un valore zero in `MaxNativeBytes` o `MaxRetainedPayloadBytes` non consente alcun byte trattenuto in quella categoria; questi limiti in byte differiscono dai budget di policy in cui zero indica illimitato.

## Annullamento e consegna all'host

<a id="session-control-and-streams"></a>

`RequestCancel()` acquisisce atomicamente uno snapshot del controllo configurato, anche mentre il proprietario lo sostituisce in un punto di inattività. Un valore null è un no-op; l'annullamento non viene trasferito a un controllo diverso. `GetExecutionControl()` è un riferimento preso in prestito sul thread proprietario. Attendere il completamento delle chiamate di annullamento e dell'esecuzione prima della distruzione della Session. Le viste di riga dell'host sono prese in prestito solo durante il callback. Un sink che lancia eccezioni imposta lo stato di errore del flusso senza ripetere l'evento tentato al riutilizzo o alla distruzione. `ResetForReuse` ripristina lo stato del flusso; la distruzione sopprime le eccezioni dei callback.

Le sessioni che condividono lo stesso token `FExecutionControl` condividono il suo stato di annullamento. Attendere il completamento dei chiamanti di annullamento precedenti prima di `Reset()` e del riutilizzo, in modo che una vecchia richiesta non possa annullare l'esecuzione successiva che riutilizza il token.

## Proprietà dell'implementazione

<a id="session-debug-implementation"></a>

`VeroScriptSessionDebug.h` definisce il bridge di debug della Session e le viste prese in prestito; la loro implementazione risiede attualmente in `VeroScriptSession.cpp`. `VeroScriptLiveDebugDomain.h` definisce il contratto del dominio live di proprietà dell'host, consumato da `VeroScriptDapAdapter.cpp`. I file di ingresso `.cpp` corrispondenti contengono attualmente solo inclusioni di header. Non dedurre la proprietà dell'implementazione dai loro nomi. Preservare i contratti sopra descritti relativi al thread di controllo e al ciclo di vita.

## Diagnostica JIT opzionale

`FJitPolicy::Diagnostics.MaxFunctions` è impostato per default a zero, disabilitando la raccolta per funzione. Per abilitarla, aggiornare una copia della policy esistente con i limiti di record/profondità e l'opzione `bMeasureTime`, quindi chiamare `SetJitPolicy`.

`GetLastJitDiagnostics()` restituisce uno snapshot proprietario dell'ultima esecuzione, mantenuto anche dopo la distruzione della VM temporanea. Copiarlo per conservarlo tra chiamate successive. `Run`, esecuzione in debug, chiamate a funzioni/metodi, costruzione e invocazione di callable trattenuti catturano lo stesso snapshot. L'esecuzione successiva con raccolta disabilitata, oppure `Clear()`, lo cancella. Ispezionare `DroppedRecords` quando viene raggiunto il limite. I campi temporali rimangono zero quando il timing è disabilitato.

`GetLastJitStats()` riporta gli ingressi eseguibili effettivi tramite `NativeLeafExecutions`, `NativeCfgExecutions`, `BridgeExecutions`, `LinearExecutions` e `VmTrampolineExecutions`. I conteggi di compilazione non sono conteggi di esecuzione. I conteggi di chiamate scalari/dirette e cicli tipizzati possono essere eventi annidati all'interno di una singola invocazione di funzione; non sommarli ai conteggi di ingresso delle funzioni. Nemmeno i tempi diagnostici inclusivi devono essere sommati tra funzioni diverse.

## Proprietà del ricaricamento preparato

<a id="prepared-reload-ownership"></a>

`PrepareReloadApplication` mantiene sospese le radici della generazione precedente mentre inizializza il candidato. `FPreparedReloadView` fornisce al validatore sul thread proprietario accesso al modulo candidato e alle variabili globali. I prototipi temporanei valutano i valori predefiniti ereditati attraverso la transazione del candidato, con i callback del debugger soppressi e la ritenzione di radici native disabilitata. Rilasciare i valori temporanei rispetto alle radici vive prima di concludere il ricaricamento. Il rollback riprende le vecchie radici sopravvissute. Il commit invalida le radici della vecchia generazione e consolida le radici migrabili. Mantenere attiva la guardia di rientranza per tutta la durata del validatore e dei suoi visitor.

Validare la selezione di ritiro prima di drenare le vecchie radici nel safe point di sostituzione. Mantenere bloccati gli handle selezionati fino al completamento ed escluderli come radici di migrazione preservando al contempo i valori raggiungibili tramite proprietari sopravvissuti. Al commit, i valori ritirati entrano nel journal di pulizia della vecchia generazione. Il test `RetireMigratableRoots` copre il rifiuto anticipato, il ripristino dopo un'inizializzazione fallita, l'invalidazione confermata e un alias trattenuto indipendentemente.

`VeroScriptPreparedInspectionTests` nella suite Application esercita validazione, valori presi in prestito, letture annidate, rollback e commit nella VM. La variante `.Jit` copre anche Mixed e JIT quando è presente il target del backend AsmJit.

<!-- docs-navigation -->

---

[Documentazione per sviluppatori](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/it-IT/index.md)

Lingua: [en-US](../en-US/session.md) · [de-DE](../de-DE/session.md) · [es-ES](../es-ES/session.md) · [fr-FR](../fr-FR/session.md) · [it-IT](session.md) · [ja-JP](../ja-JP/session.md) · [ko-KR](../ko-KR/session.md) · [pt-BR](../pt-BR/session.md) · [ru-RU](../ru-RU/session.md) · [zh-CN](../zh-CN/session.md) · [zh-TW](../zh-TW/session.md)
