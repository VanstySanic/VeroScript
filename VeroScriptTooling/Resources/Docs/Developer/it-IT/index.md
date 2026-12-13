# Documentazione tecnica di VeroScript Tooling

`VeroScriptTooling` è il livello pubblico di analisi, servizi di linguaggio, workspace e
integrazione del debugger condiviso dagli host CLI, IDE, LSP e DAP. Queste
pagine descrivono i contratti per gli sviluppatori e i confini di implementazione. Non sono
istruzioni d'uso per editor o riga di comando.

## Punti di ingresso pubblici

I servizi di query C++ pubblici sono `VeroScriptAnalyzer`, `VeroScriptCallHelp`,
`VeroScriptComplete`, `VeroScriptHover`, `VeroScriptNavigation`,
`VeroScriptOutline`, `VeroScriptFindReferences`, `VeroScriptDocumentHighlight`,
`VeroScriptRename`, `VeroScriptFormat` e `VeroScriptWorkspaceSymbols`.

I punti di ingresso di stato e protocollo sono `VeroScriptWorkspace`,
`VeroScriptLspStdio` e `VeroScriptDebugger`. L'integrazione del debug è esposta da
`VeroScriptDebugSession`, `VeroScriptDapAdapter`, `VeroScriptDapStdio` e
`VeroScriptDapTcp`. `VeroScriptToolingTypes` e `VeroScriptDapTypes` definiscono le
strutture dati condivise per risultati, opzioni, protocollo e debugger.

Tra i principali tipi pubblici di risultato e opzione figurano `FTextPosition`, `FTextRange`,
`FDiagnostic`, `FTextEdit`, `FDocumentOverlay`, `FWorkspaceOptions`,
`FAnalyzeOptions`, `FCompletionResult`, `FHoverResult`, `FReferencesResult`,
`FRenameResult` e `FWorkspaceSymbolsResult`. I campi esatti e i valori
predefiniti sono definiti dagli header pubblici; questa documentazione illustra i
contratti trasversali tra i servizi che li regolano.

## Stratificazione

Il core del linguaggio possiede il parsing, l'analisi semantica, il caricamento dei moduli, i diagnostici,
i metadati di runtime e la semantica del debugger. `VeroScriptTooling` consuma tali
contratti pubblici e non deve ispezionare lo stato privato del compilatore o della VM attraverso il
livello di embedding C++.

`VeroScriptWorkspace` possiede gli overlay dei documenti, il contesto di progetto e modulo,
la risoluzione di sorgenti e importazioni, il contesto del preprocessore, i cataloghi di binding e lo
stato cross-file. I servizi di funzionalità interrogano uno stato esplicito di sorgente, file o workspace.
Non accedono allo stato globale dell'IDE e non scrivono file dell'utente.

Gli adapter LSP e DAP serializzano i risultati strutturati del tooling. Gestiscono framing,
correlazione delle richieste, annuncio delle capacità, cancellazione, errori di protocollo
e ordinamento degli eventi; non devono reimplementare parsing, risoluzione, formattazione,
valutazione del bytecode, semantica dei breakpoint o ciclo di vita degli oggetti del debugger.

## Coordinate del sorgente e modifiche

L'API di query C++ utilizza i tipi pubblici per posizione e intervallo del testo. Le posizioni di query
sono coordinate del sorgente in base uno. L'adapter LSP le converte da e verso le
posizioni UTF-16 in base zero del protocollo. Gli host non devono eseguire una seconda
conversione indipendente delle coordinate.

I risultati e le modifiche sono legati all'identità del documento e allo stato del sorgente usati per
produrli. Un host applica i valori `FTextEdit` solo dopo aver verificato che il
documento sia ancora alla stessa versione o overlay. Il livello di tooling non applica mai
le modifiche direttamente.

## Localizzazione e diagnostici

I diagnostici sono record strutturati con identificatori stabili, posizioni nel sorgente,
gravità e argomenti di sostituzione. Il sistema di cataloghi condiviso localizza il
messaggio visualizzato ed esegue il fallback all'inglese quando una lingua o un messaggio non sono
disponibili. Gli identificatori diagnostici, gli argomenti, i metodi di protocollo, i campi JSON,
i tag di lingua, i percorsi, i valori URI, i nomi di simboli e i frammenti di sorgente/codice sono
dati tecnici e non devono essere tradotti.

Il valore LSP `initialize.locale` è una preferenza BCP 47. Il processo mantiene
il catalogo selezionato dall'ambiente quando tale preferenza non è supportata. Le descrizioni
degli spazi dei nomi standard sensibili alla lingua seguono la stessa regola di fallback. Identificatori,
tipi, membri, firme e chiavi di documentazione dei cataloghi di binding rimangono
identificatori esatti; i cataloghi di binding non sono risorse tradotte.

## Pagine di dettaglio

- [Architettura e protocolli del tooling](architecture-and-protocols.md)
- [Workspace, LSP e DAP](workspace-and-debug.md)
- [Regole di test ed estensione del tooling](testing-and-extension.md)

## Sessione di debug e superficie DAP

`VeroScriptDebugSession` è la superficie di debugger sincrona e indipendente dal protocollo.
`LoadSource` e `LoadFile` accettano `FDebugLoadOptions`, inclusi percorsi di importazione,
definizioni, overlay di sorgente, un `IHostBindingCatalog` opzionale, importazioni implicite
e le policy per importazioni circolari e accesso a livello di progetto. I breakpoint sono
identificati da etichetta del file e riga in base uno, con una condizione opzionale.

La sessione espone modalità di esecuzione, backend di esecuzione richiesto, profondità massima di chiamata,
policy JIT e l'ultimo snapshot `FJitStats`. Durante una pausa, gli host possono ispezionare
i valori `FDebugStackFrame` e `FDebugVariable`, valutare espressioni e scrivere
variabili locali o figli. `FDebugRunResult` mantiene l'output simile a stdout e l'output di errore
separati dai diagnostici strutturati; esito positivo e codice di uscita dello script sono
indipendenti.

`VeroScriptDapAdapter` è un adapter in-process modellato su DAP. Non gestisce codifica JSON,
framing dei messaggi o trasporto. Il ciclo di vita è
`Initialize` -> `Launch` o `Attach` -> `SetBreakpoints` ->
`ConfigurationDone`. Quest'ultimo viene eseguito in modo sincrono ed emette la sequenza di eventi stopped,
output, exited e terminated tramite il gestore eventi.
Le chiamate continue, stepping, stack, scope, variable, evaluate e set-variable
sono valide da un callback dell'evento stopped. `Attach` usa la stessa semantica di caricamento
di `Launch`; non è un collegamento a una VM già in esecuzione e un debugger collegato forza il
backend effettivo su `Vm`.

I binding live in-process sono forniti tramite `FDapLaunchArgs::Bindings`. Un processo
esterno all'host usa dati di catalogo invece di prendere in prestito quel puntatore. Le capacità
DAP e i nomi degli eventi vengono copiati esattamente da `FDapCapabilities` e
`EDapEventKind`; non sono localizzati.

## Fonte di verità

Quando il comportamento cambia, aggiornare insieme il relativo header pubblico in `Public/`,
la corrispondente implementazione in `Private/`, i test mirati di funzionalità/LSP/DAP
e queste pagine tecniche. Riesaminare forme dei risultati, coordinate del sorgente,
versioni dei documenti, invalidazione del workspace, capacità del protocollo,
diagnostici, localizzazione, cancellazione e integrazione del debugger per ogni
modifica a un contratto pubblico.

<!-- docs-navigation -->

---

[Documentazione sviluppatore](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/it-IT/index.md)

Lingua: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
