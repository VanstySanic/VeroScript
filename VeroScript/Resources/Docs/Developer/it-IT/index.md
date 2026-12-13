# Documentazione tecnica del core VeroScript

[Backend VM sostituibili](vm-backends.md)

Questa directory documenta il nucleo del linguaggio e la sua implementazione nativa. È destinata ai manutentori e agli autori di moduli. Non è un tutorial del linguaggio né un manuale utente del runtime. Gli header pubblici e i test definiscono il contratto supportato; questo documento registra l'architettura e le regole che devono rimanere visibili quando l'implementazione cambia.

## Pipeline

Il core possiede il frontend del linguaggio, l'AST, le diagnostiche, il caricatore di moduli, il preprocessore, il compilatore semantico, il bytecode, la VM, la generazione del codice, il JIT, i pacchetti, la reflection, i binding host, la serializzazione esterna, la concorrenza, il debug, l'hot reload e la selezione della locale. La pipeline normale è:

1. Risolvere file sorgente, overlay, importazioni e input dei pacchetti.
2. Tokenizzare e preprocessare preservando le posizioni nel sorgente.
3. Analizzare dichiarazioni, espressioni, istruzioni, tipi e metadati nel modello AST pubblico.
4. Eseguire l'analisi semantica, la risoluzione dei tipi, la gestione di overload e generici, i controlli di ownership/ciclo di vita e i controlli di visibilità dei moduli.
5. Emettere bytecode e metadati di debug, quindi collegare le informazioni di pacchetto/modulo.
6. Eseguire tramite la VM o un backend JIT selezionato tramite policy.

Un errore in qualsiasi fase deve preservare diagnostiche strutturate e posizioni sorgente; non deve mai produrre silenziosamente un programma diverso.

## Invarianti del runtime

`VeroScriptVm`, `FValue`, handle di oggetti/contenitori, valori funzione, valori host e riferimenti formano un unico modello di ownership. Distruzione, riferimenti, eventi di mutazione, serializzazione esterna e chiamabili trattenuti devono preservare identità e ciclo di vita degli oggetti. Un callback di mutazione di un contenitore osserva una mutazione completata; un'eccezione sollevata dal callback non annulla la mutazione.

Le variabili globali degli script e i campi statici delle classi sono isolati per singolo worker nativo. I canali costituiscono la capacità esplicita sincronizzata tra worker. I registri dei task e gli ID dei task sono locali al worker. Le restrizioni del thread creatore su sessioni e chiamabili trattenuti fanno parte del contratto di integrazione.

## Backend di esecuzione

Vedi [Architettura del core e pipeline di compilazione — Selezione del backend](architecture-and-pipeline.md#core-vm-ownership).

## Confini pubblici e privati

`Public/` è la superficie di inclusione nativa supportata. `Private/` contiene compilatore, parser, VM, JIT e dettagli implementativi. I consumer esterni e gli adattatori di linguaggio devono usare gli header pubblici. Un piccolo insieme di target di integrazione, tooling e implementazione AOT nell'albero sorgente riceve percorsi di inclusione privati esplicitamente da CMake; si tratta di dipendenze friend verificate, non di un'API installata o supportata, e la lista consentita non deve crescere casualmente.

L'SDK C++ nativo è un contratto a libreria statica abbinata alla build: i consumer ricompilano con gli stessi identici header, libreria, architettura, runtime e identità di build. Non è promessa alcuna compatibilità di layout binario C++ tra build diverse. L'ABI di processo stabile è la superficie C11 `VeroScriptInterop`. Le modifiche a layout C++ pubblici, valori enum, formati bytecode, record di binding host, identificatori diagnostici o metadati dei pacchetti richiedono comunque una revisione di compatibilità.

## Localizzazione e asset

Il core carica i cataloghi di runtime e tooling dalla radice condivisa degli asset di localizzazione e utilizza nomi di directory BCP 47 canonici. La scoperta delle locale è basata su directory e cataloghi; il numero di locale non è una costante a tempo di compilazione. Identificatori sorgente, ID delle diagnostiche, chiavi JSON, nomi API, percorsi, valori di versione ed esempi di codice sono token tecnici e non vengono localizzati.

## Sessione, pacchetti e binding host

La superficie pubblica della sessione separa caricamento di sorgenti/file/pacchetti, compilazione senza commit, commit di un modulo compilato, esecuzione, pulizia e ricaricamento. Il ricaricamento basato su file preserva il percorso sorgente di ricaricamento; gli overlay sorgente non creano un percorso di ricaricamento. Il caricamento dei pacchetti valida la forma applicazione/libreria prima che diventi il modulo caricato. L'hot reload è opt-in e preserva lo stato che l'implementazione marca esplicitamente come ricaricabile; un ricaricamento fallito ripristina lo stato di rollback in sospeso anziché sostituire il modulo funzionante con un risultato parziale.

La registrazione dei binding host avviene per fasi tramite il catalogo: funzioni native, tipi host, template e istanziazioni di tipi host generici, membri, operatori, callback di clonazione, tipi ereditabili, enum con scope e factory di sottoclassi vengono validati prima dell'uso. La reflection enumera tipi caricati, campi, metodi di istanza, funzioni libere, variabili globali, enum e interfacce senza esporre strutture private del compilatore.

Anche il caricatore di moduli è un confine di integrazione pubblico. Percorsi di importazione, importazioni implicite, radici di ricerca stdlib, overlay sorgente, definizioni `-D`, macro predefinite, nomi di tipi host, policy sulle importazioni circolari e policy di accesso a livello di progetto sono input espliciti. Le impostazioni normalizzate del preprocessore contribuiscono al fingerprint del sorgente. Aggiungere una radice stdlib può unire un albero `localization/` adiacente, così che una stdlib pacchettizzata e le sue diagnostiche rimangano un'unica unità di risorse anziché due percorsi scollegati.

I metadati bytecode sono più delle sole istruzioni eseguibili. Il formato del modulo conserva interfacce, enum con scope, metadati di dichiarazione, flag dei parametri per riferimento, schemi di cattura delle closure, regioni di eccezione, intervalli di inizializzazione globale, proprietà del pacchetto, dichiarazioni esportate e moduli template incorporati. Questi record supportano reflection, hot reload, caricamento di pacchetti privi di sorgente e tooling; un'ottimizzazione del generatore di codice non deve scartarli quando il comportamento corrispondente è osservabile.

## Pagine dettagliate

- [Architettura del core e pipeline di compilazione](architecture-and-pipeline.md)
- [Esecuzione, stato e pacchetti del core](execution-and-state.md)
- [JIT e concorrenza del core](jit-and-concurrency.md)
- [Build e asset di runtime del core](build-and-assets.md)

## Governance dell'esecuzione e osservabilità JIT

La VM espone la governance cooperativa dell'esecuzione tramite `FExecutionLimits`, `FExecutionControl` e `FScriptCapabilities`. I limiti di istruzioni e tempo di orologio usano zero per indicare esecuzione illimitata. La cancellazione è cooperativa: `RequestCancel` marca l'oggetto di controllo condiviso, ma non può terminare forzatamente un callback nativo o gestito già in esecuzione sul thread host.

La policy delle capacità controlla gli effetti collaterali della libreria standard come operazioni su file, ambiente, console e task. Una restrizione attiva deve essere applicata dalla VM anziché aggirata dal codice JIT. Il backend richiesto è `Vm`, `Mixed` o `Jit`; il collegamento del debugger, gli intervalli di inizializzazione trattenuti, la pulizia limitata e la governance dell'esecuzione che richiede l'applicazione dell'interprete selezionano il percorso VM effettivo.

La policy JIT e `FJitStats` sono contratti pubblici di osservabilità. Le statistiche distinguono compilazione, cache, dispatch, fallback/errore, budget, tipo di ingresso e attività fast-path. Una compilazione non supportata è una normale decisione di fallback, non una diagnostica del linguaggio a meno che non fallisca l'esecuzione stessa.

## Aggiornamenti del modello del compilatore

Il modello di parser/compilatore ora preserva i modificatori di tipo statici e i membri dati statici come variabili globali di supporto di proprietà del modulo. L'accesso statico si risolve attraverso la gerarchia dei tipi dichiaranti e le interfacce, mentre le istanziazioni generiche ricevono la propria memoria statica sostituita. Le restrizioni sui tipi statici sono regole semantiche applicate dal compilatore, non una convenzione dell'emettitore.

L'AST conserva inoltre i metadati di cattura delle lambda, i parametri e i vincoli dei tipi generici, gli alias, le annotazioni di dichiarazione e gli intervalli sorgente necessari a diagnostiche e tooling. Qualsiasi percorso di lowering che consuma l'AST deve preservare queste identità e posizioni sorgente; forme di cattura o generici non supportate devono fallire esplicitamente anziché essere approssimate.

## Fonte di verità

Usa `Public/`, il corrispondente albero di responsabilità `Private/`, il target CMake del core, i test mirati di runtime/compilatore/VM/JIT e gli asset distribuiti della libreria standard e della localizzazione. Aggiorna questo documento a ogni modifica di comportamento semantico, policy di esecuzione, ownership, ABI pubblica, formato bytecode/pacchetto, diagnostiche o caricamento degli asset di runtime.

- [Risorse di localizzazione e distribuzione](localization-and-resources.md)

- [Contratto implementativo della memoria gestita](memory-runtime.md)

- [Elaborazione della compilazione e metadati sorgente](compile-processing.md)
- [Estensioni di compilazione degli script](script-compile-extensions.md)

- [Contratto di runtime i18n applicativo](i18n-runtime.md)

- [Ambienti di moduli ed estensioni native](module-environments.md)

<!-- docs-navigation -->

---

[Documentazione sviluppatori](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/it-IT/index.md)

Lingua: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
