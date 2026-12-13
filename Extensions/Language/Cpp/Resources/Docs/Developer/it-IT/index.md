# Documentazione tecnica VeroScript C++

Questa directory documenta i moduli C++ come materiale per sviluppatori vincolato al codice sorgente. Descrive i contratti implementati dagli header pubblici, dai target CMake, dai test e dagli artefatti generati. Non è una guida utente e non deve riformulare in forma tradotta nomi di API, opzioni della riga di comando, chiavi JSON, diagnostiche o esempi di codice.

## Proprietà dei moduli

Il gruppo C++ comprende cinque moduli:

- `VeroScriptCpp` è la superficie C++ di alto livello per embedding e sessioni sopra il core del linguaggio.
- `VeroScriptCppAot` emette un programma VeroScript verificato in compilazione sotto forma di bundle sorgente C++. Il bundle mantiene un'unica unità di traduzione affinché l'istanziazione dei template, il linkage interno e l'ordine di inizializzazione restino espliciti.
- `VeroScriptCppFrontend` analizza il sottoinsieme C++17 supportato nell'AST stabile consumato dagli strumenti sorgente.
- `VeroScriptCppBindGen` converte le dichiarazioni C++ rappresentabili in un Binding Catalog. Il catalogo contiene metadati; non è un thunk di invocazione nativo.
- `VeroScriptCppTranspiler` abbassa il sottoinsieme C++17 supportato che preserva la semantica in sorgente VeroScript e valida l'output generato con il compilatore reale.

Il core indipendente dal linguaggio è `VeroScript/`. I moduli C++ possono dipendere dal core, ma il core non deve dipendere dagli strumenti C++. Il frontend è condiviso da BindGen e Transpiler; questi consumer applicano politiche semantiche diverse dopo il parsing.

## Confine semantico

Gli strumenti C++ accettano intenzionalmente un sottoinsieme delimitato anziché fingere di essere un compilatore C++ generico. I costrutti non supportati relativi a proprietà, linkage, puntatori, template, preprocessore e flusso di controllo devono produrre diagnostiche. Una modifica che approssima silenziosamente uno di questi costrutti rappresenta una regressione di ABI o di correttezza del sorgente.

Il frontend preserva nomi qualificati, alias, attributi, intervalli di dichiarazione, costruttori, distruttori, dichiarazioni `friend`, template con parametri di tipo e definizioni fuori classe nello stesso file quando l'AST è in grado di rappresentarli. BindGen può conservare metadati strutturati che Transpiler deve rifiutare quando VeroScript non dispone di un costrutto sorgente equivalente. Si tratta di politiche distinte che non devono essere fuse per convenienza.

## Regole di output e transazioni

Gli strumenti multi-input analizzano e fondono l'intero insieme di input prima di sostituire qualsiasi output. Cataloghi, riferimenti API, source map e manifest devono essere sostituiti atomicamente come un unico risultato logico. I nomi base duplicati ricevono una disambiguazione deterministica derivata dal percorso. Un errore di parsing, fusione, validazione o compilazione VeroScript finale non deve lasciare un albero di output parziale.

I riferimenti API generati sono artefatti di documentazione. Non devono mai essere compilati come sorgenti di implementazione e il Binding Catalog JSON rimane l'input leggibile da macchina per il compilatore e gli strumenti IDE.

## Concorrenza e contratti dell'host

Gli host di embedding e AOT devono mantenere vivo lo stato dei callback per l'intera durata dell'esecuzione e devono sincronizzare lo stato raggiungibile dai thread worker. Le variabili globali degli script e i campi statici delle classi sono isolati per ogni worker nativo; `channel<T>` è la capacità esplicita di condivisione sincronizzata tra worker. I callback nativi, gli intercettori, gli osservatori di mutazione e i simboli host AOT raggiungibili possono essere eseguiti in modo concorrente.

## Contratto di engine e sessione

`VeroScriptEngine` fornisce gli entry point stateless `CheckSource`, `CheckFile`, `RunSource` e `RunFile`. I controlli e le esecuzioni da file possono usare una cache di bytecode; etichette dei sorgenti, flussi di input/output/errore, politica sugli import circolari e politica di accesso a livello di progetto sono input espliciti.

`VeroScriptSession` è la superficie stateful. Configurazione, flussi di input, registrazione nativa/host, caricamento, compilazione, commit, ricaricamento, pulizia e operazioni che modificano l'esecuzione vengono rifiutati mentre è in corso un'esecuzione. `LoadFile` stabilisce il percorso di ricaricamento basato su file; i moduli solo da sorgente non possono essere ricaricati per percorso. `Reload`, `ReloadCompiledModule` e `ReloadPackage` preparano e validano una sostituzione prima di eseguirne il commit. Il tipo di pacchetto e la forma dell'entry point devono corrispondere, e un pacchetto di ricaricamento deve inoltre corrispondere al tipo di modulo caricato.

`Run(ERunMode::Eval)` esegue l'inizializzazione del modulo senza chiamare `main`. Le variabili globali tra chiamate persistono solo con `SetHotReloadEnabled(true)`; `Clear()` rimuove lo stato caricato, le statistiche JIT dell'ultima invocazione e il codice JIT riutilizzabile della sessione. `SetJitPolicy` si applica alle esecuzioni successive. Le invocazioni idonee della sessione possono riutilizzare il codice compilato attraverso VM nuove, mentre `SetJitCacheLimits` e `GetJitCacheStats` espongono le risorse trattenute con limiti e la compilazione cumulativa per la generazione/configurazione corrente. Chiamate host, intercettori di istanza, callback di mutazione, accesso a campi/globali, costruzione di oggetti, mantenimento/invocazione di callable, serializzazione esterna e reflection sono operazioni di sessione separate e devono rispettare le regole documentate di inattività e ciclo di vita.

## Output pubblici C++ AOT e degli strumenti

L'API AOT restituisce una singola stringa `.cpp` generata oppure un `FCppAotSourceBundle` contenente file sorgente relativi e un manifest. BindGen restituisce un catalogo unificato, riferimenti API opzionali e manifest di progetto. Transpiler restituisce il sorgente generato e le source map, mentre la modalità progetto restituisce inoltre un record file per input e un manifest. Il writer di output condiviso è atomico; i file di output non vengono sostituiti dopo un errore di parsing, fusione, lowering, validazione o collisione di percorsi.

L'AST del frontend registra intervalli di sorgente, attributi di dichiarazione, alias, template, linkage C, qualificatori di storage/semantici, corpi e definizioni fuori classe. `FTypeMapOptions` controlla esplicitamente i puntatori host grezzi, i riferimenti rvalue, i tipi host noti, i tipi enum noti, i parametri di tipo noti e gli alias noti.

## Pagine di dettaglio

- [Architettura del gruppo C++](architecture.md)
- [Embedding e sessione C++](session.md)
- [Frontend C++, BindGen e Transpiler](frontend-and-tools.md)
- [Generatore AOT C++](aot.md)
- [Contratto di build e test C++](build-and-tests.md)

## Governance dell'esecuzione e osservabilità della sessione

`VeroScriptSession` espone `SetExecutionLimits`, `SetExecutionControl`, `RequestCancel` e `SetCapabilities` oltre al backend `EExecutionBackend` richiesto. I limiti usano zero per i campi illimitati, l'annullamento è cooperativo e le restrizioni sulle capacità sono applicate dal percorso VM affinché il codice JIT non possa aggirarle. `SetJitPolicy` e `GetLastJitStats` espongono il contratto di compilazione adattiva senza trasformare le statistiche in un valore di versione. Il riutilizzo delle invocazioni idonee segue la generazione e la configurazione di esecuzione correnti.

La superficie di chiamata della sessione include chiamate a funzioni libere e metodi d'istanza, invocazione di costruttori, accesso a campi/globali, mantenimento/invocazione di callable, enumerazione reflection, serializzazione esterna e `CallMethodBypassingInterceptor`. Tale bypass influisce solo sull'ingresso selezionato; le chiamate annidate effettuate dal corpo continuano a seguire il dispatch degli intercettori. `RequestCancel` può essere invocato mentre un'esecuzione è attiva, ma la sincronizzazione dello stato dei callback host rimane responsabilità dell'host.

## Fonte di verità

Gli header pubblici in `Public/`, l'implementazione nell'albero `Private*` di ciascun modulo, il file CMake del modulo e i test mirati costituiscono la fonte di verità. Questo documento deve essere aggiornato nella stessa modifica di qualsiasi contratto pubblico, formato di output, regola del sottoinsieme supportato, regola di proprietà o garanzia di concorrenza. Identificatori, percorsi, nomi di target, diagnostiche e valori di versione sono copiati esattamente dal sorgente e non vengono mai localizzati.

## Riutilizzo JIT della sessione

L'idoneità al riutilizzo del codice della sessione, l'esecuzione governata, i limiti di ritenzione e la contabilizzazione sono mantenuti in [Sessione C++](session.md#session-jit-cache).

## Quote di byte trattenuti

Un valore zero in `MaxNativeBytes` o `MaxRetainedPayloadBytes` non consente alcun byte trattenuto in quella categoria; questi limiti in byte differiscono dai budget di policy in cui zero indica illimitato.

## Annullamento e consegna all'host

Vedere [Embedding e sessione C++ — Annullamento e consegna all'host](session.md#session-control-and-streams).

Le sessioni che condividono lo stesso token `FExecutionControl` condividono il suo stato di annullamento. Attendere il completamento dei chiamanti di annullamento precedenti prima di chiamare `Reset()` e riutilizzare il token, in modo che una vecchia richiesta non possa annullare l'esecuzione successiva che riutilizza il token.

<!-- docs-navigation -->

---

[Documentazione per sviluppatori](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/it-IT/index.md)

Lingua: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
