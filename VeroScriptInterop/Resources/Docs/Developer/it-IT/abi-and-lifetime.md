# ABI Interop e ciclo di vita

`VeroScriptInterop` è un'ABI di processo compatibile con C11. L'header pubblico definisce handle opachi per sessioni, valori, chiamabili, pacchetti, buffer, contesti di chiamata, intercettazione, tipi host generici e serializzazione esterna.

## Selezione del backend VM

`VS_INTEROP_CAP_VM_BACKEND_SELECTION` rileva `vs_interop_session_set_vm_backend` e `vs_interop_session_get_vm_backend_info`. Il prodotto Interop standard assembla esplicitamente la VM bytecode statica; le build personalizzate possono usare `VEROSCRIPT_INTEROP_DEFAULT_VM=OFF` e selezionare una VM esterna corrispondente. Questa selezione è indipendente dalla policy VM/Mixed/JIT. Impostarla sul thread creatore inattivo prima dell'esecuzione; un percorso vuoto la cancella. Una modifica non riuscita preserva la selezione precedente. Core congela la selezione quando l'esecuzione viene impegnata, inclusa l'esecuzione JIT; `vs_interop_session_clear` non la scongela.

Inizializzare il campo `struct_size` di output. Le query di metadati non riuscite preservano l'output. `VS_INTEROP_VM_SELECTED` e `VS_INTEROP_VM_FROZEN` descrivono il dominio; `VS_INTEROP_VM_CAP_*` descrive le funzionalità del backend. Le viste di testo durano fino alla sostituzione o alla distruzione della sessione; una selezione statica ha `library_path` vuoto. ApplyConfig preserva la selezione e le estensioni di compilazione degli script ereditano la VM della sessione.

## Versione e stato

La versione ABI, la versione semantica del runtime, i bit di funzionalità, il backend di esecuzione, la modalità di esecuzione, il tipo di pacchetto, il tipo di valore e i codici di stato sono campi distinti. Le funzioni di query dell'ABI li riportano separatamente. Un binding non deve visualizzare né confrontare un valore ABI come se fosse la versione del prodotto.

La versione attuale di `VS_INTEROP_ABI_VERSION` è `0x00000102` (0.1.2), codificata come `(major << 16) | (minor << 8) | patch`: 16 bit per major e 8 bit ciascuno per minor e patch. Gli adattatori C# e CPython richiedono uguaglianza esatta; i bit di funzionalità e i campi append-only governati da `struct_size` non dispensano da tale controllo di versione. Esaminare le modifiche ABI indipendentemente dalla versione del pacchetto di ciascun modulo.

Ogni operazione restituisce uno stato ABI ove applicabile. Il buffer dell'ultimo errore è destinato agli errori a livello di operazione; la diagnostica strutturata viene letta tramite le API di diagnostica della sessione e formattata solo al confine di presentazione.


### Completamento dei callback nativi annidati

Usare la stessa release di header C e libreria. I binding dinamici chiamano prima `vs_interop_get_abi_version` e richiedono esattamente `0x00000102`.
L'header C mappa i nomi sorgente interessati agli export fisici `_abi102`.
Le importazioni dinamiche usano i nomi esportati nel [manifest](../../../../Private/VeroScriptInterop.def).
Inizializzare ciascun argomento dimensionato con la dimensione corrente della struttura.

Sia `vs_interop_call_context_invoke_function` sia `vs_interop_call_context_invoke_callable` richiedono un parametro obbligatorio `vs_interop_nested_result*` dopo lo slot di ritorno opzionale. Il chiamante è proprietario di questo risultato di 16 byte. Inizializzare il relativo `struct_size` a `sizeof(vs_interop_nested_result)`.

- `OK + RETURNED` pubblica il valore di ritorno e le sostituzioni dei riferimenti mutabili.
- `OK + EXITED` trasporta il codice di uscita esatto dello script, incluso lo zero. Gli slot di ritorno e di riferimento mantengono i propri valori. Una chiamata annidata successiva riporta la stessa uscita pendente senza avviare un altro frame di script. Il callback nativo può completarsi senza impostare un proprio valore di ritorno.
- Una chiamata fallita riporta `FAILED` una volta superata la validazione in ingresso e preserva gli slot di ritorno e di riferimento. Anche argomenti di ingresso non validi preservano il risultato.

I binding con un'API di convenienza basata solo sul valore propagano l'uscita tramite il meccanismo di controllo del flusso del linguaggio host. Il risultato della sessione esterna riporta l'uscita dello script. Il suo stato di successo è indipendente dal codice di uscita.

## Proprietà

Gli handle opachi sono proprietari espliciti o riferimenti presi in prestito a seconda della funzione. Le viste di stringhe e byte non sono proprietarie. I buffer restituiti dall'ABI devono essere distrutti dalla funzione buffer corrispondente o copiati prima che il loro proprietario venga rilasciato. I contesti di callback e i valori di enumerazione presi in prestito sono validi solo per la chiamata documentata.

L'header C viene compilato e collegato sia da C sia da C++; convenzione di chiamata, layout delle struct, valori degli enum, nullabilità e nomi dei simboli fanno quindi parte dell'ABI. Anche le funzioni additive richiedono aggiornamenti sincronizzati di header, implementazione, test e adattatori.

## Proprietà del protocollo host

I valori host conservano i metadati nativi di bridge per clonazione/uguaglianza/hash dopo la chiusura della sessione di origine. Il ciclo di vita del `user_data` esterno rimane responsabilità dell'host. Dopo la registrazione del protocollo, `vs_interop_session_retain_callback_user_data` può trasferire quel ciclo di vita ai bridge del protocollo corrispondenti. La proprietà viene trasferita solo in caso di `OK`; dati non corrispondenti, trasferimenti duplicati, funzioni di rilascio nulle e chiamate rifiutate non invocano la funzione di rilascio. La funzione di rilascio viene eseguita esattamente una volta dopo che la sessione e l'ultimo valore host correlato hanno rilasciato i propri bridge, potenzialmente su un altro thread. Questo export additivo preserva i layout esistenti delle strutture C e la versione ABI 0.1.2.

## Estensione della cache JIT di sessione

Fornire la struttura completa corrente `vs_interop_jit_policy`. Impostare `reuse_session_code` a 1 per abilitare il riutilizzo o a 0 per disabilitarlo.

Il riutilizzo conserva il codice compilato per le esecuzioni idonee, incluse le sessioni persistenti. Richiede un backend compatibile e una revisione stabile dei binding. Le modifiche agli intercettori o ai callback di mutazione invalidano il codice conservato. Il backend VM effettivo aggira questa cache.
L'esecuzione governata può conservare una cache compatibile del backend controllato, inclusa la sua identità di governance; le chiamate ripetute consumano un'unica quota cumulativa di compilazione. I budget di policy pari a zero per tentativi di compilazione o voci in cache sono illimitati per tali contatori; i limiti di codice nativo e payload conservato continuano a delimitare il contesto.
`vs_interop_session_set_jit_cache_limits` invalida il contesto corrente. I suoi valori predefiniti per codice nativo e payload completo sono 8 MiB e 32 MiB; zero non consente alcuna risorsa conservata di quel tipo.

La modalità Mixed governata usa la VM per impostazione predefinita. `enable_controlled_mixed` abilita l'opt-in dopo aver misurato il carico di lavoro di destinazione; la selezione esplicita di JIT è indipendente. Il backend selezionato pubblicizza `VS_INTEROP_JIT_CAP_CONTROLLED_EXECUTION`; l'ingresso nativo controllato effettivo è riportato da `controlled_native_executions`. Le voci non supportate o con preferenza VM mantengono i controlli cooperativi di Core sul percorso VM.

`vs_interop_session_get_jit_cache_stats` riporta i tentativi cumulativi di compilazione, i byte conservati stabilizzati e il latch di limite di risorse per il contesto corrente. È distinto dal delta dell'ultima esecuzione restituito da `vs_interop_session_get_last_jit_stats` e non è un limite di picco di memoria del processo. Le modifiche a policy, limiti, backend, modulo e osservabilità host pertinente possono invalidare il contesto e azzerarne le statistiche.

## Nuovi contratti di contesto e canale

Le operazioni sui canali utilizzano il contratto degli handle di valore e non trasformano un valore in un oggetto di callback preso in prestito. Le operazioni bloccanti, temporizzate e non bloccanti hanno simboli e semantica dei risultati distinti; `close` è il punto di sincronizzazione per i thread in attesa. Gli host non devono dedurre un timeout o una chiusura da un valore `VeroScriptStatus` non correlato.

I puntatori ai contesti di tipo host generico, chiamata, intercettazione e serializzazione esterna sono presi in prestito per la durata del rispettivo callback. I loro accessor, mutator, setter di errore e funzioni di continuazione/invocazione sono validi solo mentre quel callback è attivo. Nessun puntatore di contesto, vista di argomento, vista di campo o vista di byte può essere conservato dopo il ritorno. Un'eccezione del callback o un errore dell'host deve essere convertito nel canale di errore del contesto prima di ritornare.

Gli handle chiamabili dispongono di operazioni esplicite di retain, validità, invocazione e distruzione. L'invocazione limitata al thread proprietario e la cattura debole di `this` sono opzioni indipendenti; non rendono una sessione generalmente thread-safe. I byte del serializzatore esterno e i valori del visitatore di riferimenti devono essere copiati quando l'host ne ha bisogno dopo il callback. Queste regole si applicano allo stesso modo agli adattatori C, C++ e gestiti.


<a id="localization-abi"></a>

## ABI di localizzazione

`vs_interop_locale_translate` alloca un buffer di proprietà del modulo usando la normale inizializzazione della locale e la selezione della lingua del processo. I byte sconosciuti, incluso NUL, vengono preservati; un input non valido azzera l'output. Distruggere il buffer su ogni percorso. Mantenere allineati l'header C e gli export `.def` e verificare la validazione nativa e la sostituzione localizzata. Un errore di allocazione di memoria può mantenere un fallback di errore in inglese.

## Controlli di pubblicazione

Il packaging Interop standalone e a release completa compila ed esegue il test dell'header C11 rispetto all'SDK in staging, collegando ogni funzione pubblica. Un export o una voce della libreria di importazione mancante rifiuta il pacchetto. L'esempio esterno accetta `VEROSCRIPT_SDK_ABI_TEST_SOURCE` per abilitare questo controllo. I test della libreria condivisa su Linux iniettano inoltre un errore di allocazione nel percorso di errore di reflection su modulo non caricato e richiedono `OUT_OF_MEMORY` senza che un'eccezione sfugga dall'ABI C; il caso ordinario di modulo non caricato restituisce `ENGINE_ERROR`.

I test di confine coprono anche l'errore di allocazione nella query di versione a freddo (vista vuota, nuovo tentativo riuscito), l'errore di sostituzione del serializzatore (byte precedenti preservati), i conteggi multiset senza allocazioni e lo stato di errore originale del memory guard. Un errore di allocazione della vista UTF-16 restituisce `OUT_OF_MEMORY` senza modificare i parametri di output; un nuovo tentativo preserva tutte le unità di codice e le letture successive riutilizzano la vista in cache.

Passare la struttura completa corrente `vs_interop_session_options` quando vengono fornite opzioni. I callback di query e controllo descrivono le operazioni del terminale. Il callback di scrittura opzionale riceve esattamente i byte UTF-8. Si applicano le regole sul ciclo di vita dei callback e sui thread worker.
I test estesi eseguono callback nativi, di intercettazione e di mutazione dai distruttori degli script durante lo smantellamento finale della sessione. I dati dei callback dell'host devono rimanere vivi fino al termine della distruzione.

Le regressioni delle macro utilizzano l'ABI C pubblica per compilare, analizzare, importare ed eseguire una libreria con macro object/function/variadic riesportate, sia con sia senza rimozione delle informazioni di debug. Verificano gli export condizionali al momento della build, l'espansione nel chiamante, l'isolamento delle macro private, le posizioni fisiche degli errori di importazione e il rifiuto dei payload `VRS\0` / `VRS\1` / `VRS\2` / `VRS\3` / `VRS\4` da parte del lettore `VSBC` corrente.

Il test dell'SDK nativo per le annotazioni installato verifica la validazione del registro congelato, il retain/release indipendente del servizio, la preservazione tramite ApplyConfig, i controlli del thread creatore e il rientro di configurazione dai processori e dai callback di rilascio. Genera/invoca un metodo, verifica tutte e quattro le severità diagnostiche e la selezione dell'errore primario, e conferma che la rimozione del servizio disabilita la generazione. Il creatore nativo richiede l'SDK C++ Core corrispondente; i cinque export C aggiunti preservano l'ABI 0.1.2 e i layout diagnostici esistenti.

Il test esercita anche la copia e la distruzione del funtore di servizio durante ApplyConfig: il rientro di configurazione viene rifiutato, un errore di allocazione restituisce `OUT_OF_MEMORY` senza perdere il servizio installato e un nuovo tentativo riuscito elimina gli errori obsoleti.

I controlli di regressione rifiutano inoltre le normali chiamate di funzione, l'esecuzione e la sostituzione del sorgente da quei callback di copia/distruzione, preservando il programma caricato. I descrittori di configurazione non validi vengono validati prima che i funtori di servizio vengano copiati, in modo che i callback del ciclo di vita non possano sostituire l'errore di validazione originale. L'invocazione del contesto di callback nativo rimane disponibile per l'esecuzione annidata supportata degli script.

Ulteriori regressioni inizializzano il risultato con vecchi flag di successo/uscita prima di un rientro rifiutato e verificano un nuovo risultato di errore e la diagnostica di sessione, incluse le chiamate con output di risultato NULL. I chiamabili scaduti riportano un errore senza modificare il valore di ritorno. Durante la distruzione sincrona della sessione il wrapper opaco rimane allocato fino al completamento dei callback finali, con la sessione contrassegnata come chiusa; l'accesso alle API di sessione dai callback e la distruzione ripetuta vengono rifiutati in sicurezza. Dopo il ritorno di destroy l'handle non è più valido. Lo smantellamento differito da una chiamata attiva richiede che i dati dei callback rimangano vivi fino al ritorno di tale chiamata.

I dati del protocollo host possono essere trasferiti con `vs_interop_session_retain_callback_user_data`. Solo il successo trasferisce la proprietà; il callback di rilascio viene eseguito una volta dopo l'ultimo riferimento proprietario al registro/valore, eventualmente dopo lo smantellamento della sessione su un altro thread. I protocolli ordinari e generici successivi che condividono quei dati riutilizzano il loro proprietario. I test di regressione coprono i valori copiati in uscita, il rilascio finale su thread esterno e l'errore di allocazione seguito da un nuovo tentativo sicuro di registrazione del membro.

## Elaborazione della compilazione generale e degli script

`VS_INTEROP_COMPILE_CAP_GENERAL_PROCESSING` identifica il servizio nativo in `VeroScriptInteropCompileProcessing.h`. Crearlo con `CreateCompileProcessingService` e un `FCompileProcessorRegistry` congelato; retain/release creano handle opachi indipendenti. `vs_interop_session_set_compile_processing_service` collega la sua configurazione; NULL la cancella. ApplyConfig preserva il servizio. Usare SDK nativi Core/Interop corrispondenti e mantenere vivi il codice e i dati del processore fino al rilascio finale. L'impostazione richiede il thread creatore inattivo; il rientro da processore e copia/rilascio del servizio viene rifiutato.

`VS_INTEROP_COMPILE_CAP_SCRIPT_EXTENSIONS` identifica `vs_interop_session_set_script_compile_options`. Fornire il `struct_size` completo corrente. Le radici, le voci di registrazione opzionali, la configurazione e le directory consentite vengono copiate. I percorsi e i nomi delle voci rifiutano i byte NUL incorporati; chiavi di configurazione duplicate, coppie puntatore/conteggio non valide, byte riservati e booleani non validi vengono rifiutati senza sostituire le opzioni accettate. I limiti sono 64 radici e 4096 voci di configurazione/directory consentite. Voci di registrazione vuote selezionano `register_extension`.

NULL ripristina i valori predefiniti di Core: nessuna radice configurata, importazioni sorgente abilitate, 1.000.000 di istruzioni e 2.000 ms. Limiti di esecuzione espliciti pari a zero sono illimitati. La disabilitazione delle importazioni sorgente consente comunque le radici configurate. Si applicano i normali overlay e percorsi di import/stdlib; un'estensione che importa sorgenti stdlib necessita di una directory corrispondente contenente `compiler.vs`. Le estensioni di compilazione vengono eseguite su una VM isolata, ereditano la cancellazione della sessione e sono preservate da ApplyConfig. I binding applicativi non vengono esposti implicitamente. I pacchetti applicativi generati non eseguono le estensioni del produttore; il JIT di runtime esegue il codice applicativo generato.

Le regressioni C verificano stato tra fasi, input copiati, generazione/diagnostica, rollback di input rifiutati, errori di budget e cancellazione, ripristino, policy di importazione sorgente ed esecuzione dei pacchetti. I consumer nativi installati verificano il ciclo di vita del servizio, la preservazione della configurazione e il rientro da callback/copia/rilascio.

## Ambienti di moduli risolti

`VS_INTEROP_CAP_MODULE_ENVIRONMENT` identifica il bridge dell'ambiente. Con SDK nativi Core/Interop corrispondenti, creare un `FModuleEnvironment` immutabile e incapsularlo con `CreateModuleEnvironment` da `VeroScriptInteropModuleEnvironment.h`. Il C usa solo l'handle opaco: `vs_interop_module_environment_retain` crea un altro handle proprietario e ciascun handle viene rilasciato una sola volta. Una sessione configurata conserva indipendentemente lo snapshot, le sue risorse, i proprietari di codice nativo e i contratti di dipendenza.

`vs_interop_session_apply_config_with_environment(session, config, environment)` applica una configurazione completa e seleziona lo snapshot; NULL lo rimuove. L'ordinaria `vs_interop_session_apply_config` preserva la selezione corrente. Entrambe richiedono il thread creatore inattivo. Cancellare un programma caricato prima di cambiare snapshot. Un conflitto con binding locali esistenti restituisce `ENGINE_ERROR` prima delle modifiche di configurazione o cancellazione. Un catalogo di proprietà dell'ambiente rifiuta la mutazione di binding locali con `ENGINE_ERROR`; preparare un catalogo immutabile combinato in codice nativo. Un ambiente senza catalogo consente la normale registrazione C.

Le sorgenti mappate in memoria/file, le risorse di compilazione, i servizi di localizzazione e i controlli esatti delle dipendenze esterne seguono il contratto dell'ambiente Core per caricamento, esecuzione, pacchetti e JIT esterno. Questo bridge consuma un ambiente già risolto; non installa pacchetti né scopre estensioni native. Mantenere immutabili i callback pubblicati e usare binari dell'SDK nativo corrispondenti. I proprietari possono essere rilasciati durante la configurazione o la distruzione finale della sessione; i loro distruttori non devono lanciare eccezioni e il rientro di configurazione/esecuzione viene rifiutato. Un errore di allocazione/interno durante l'applicazione in Core richiede comunque di riprovare una configurazione completa prima di fare affidamento sulle sue impostazioni.

Un rifiuto di risoluzione del backend restituisce `ENGINE_ERROR` prima che lo stato di configurazione o cancellazione venga impegnato. Riprovare con un ambiente valido. Anche un'impostazione di hot-reload rifiutata restituisce `ENGINE_ERROR`. Se il rollback limitato rimane in stato `RESET_REQUIRED`, distruggere e ricreare la sessione prima di ulteriori esecuzioni.

<a id="interop-regression-targets"></a>

I gate CMake del modulo includono `VeroScriptInteropTests`, `VeroScriptInteropExtendedTests`, `VeroScriptInteropTypeTests`, `VeroScriptInteropMemoryTests` e il test C11 `VeroScriptInteropCHeaderTest`. I consumer nativi installati sono coperti da `VeroScriptInteropNativeSdkTests` quando abilitato. Mantenere allineati i simboli effettivamente esportati con il manifest ABI pubblico e validare l'esempio C11 ottenuto separatamente rispetto a un SDK estratto. Verificare ciclo di vita del servizio compilatore, rifiuto da thread errato, callback e valori conservati con Core/VM corrispondenti. Registrare i risultati effettivi e gli skip; la sola copertura del sorgente non costituisce accettazione di rilascio.

<!-- docs-navigation -->

---

[Documentazione per sviluppatori](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/it-IT/index.md)

Lingua: [en-US](../en-US/abi-and-lifetime.md) · [de-DE](../de-DE/abi-and-lifetime.md) · [es-ES](../es-ES/abi-and-lifetime.md) · [fr-FR](../fr-FR/abi-and-lifetime.md) · [it-IT](abi-and-lifetime.md) · [ja-JP](../ja-JP/abi-and-lifetime.md) · [ko-KR](../ko-KR/abi-and-lifetime.md) · [pt-BR](../pt-BR/abi-and-lifetime.md) · [ru-RU](../ru-RU/abi-and-lifetime.md) · [zh-CN](../zh-CN/abi-and-lifetime.md) · [zh-TW](../zh-TW/abi-and-lifetime.md)