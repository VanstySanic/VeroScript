# Modulo Tooling

`VeroScriptTooling` è il livello pubblico di analisi attorno al core del linguaggio
VeroScript. È utile per integrazioni con editor, language server, controllo statico e
debugger. Non sostituisce l'API di embedding del runtime.

## Superficie di query

La superficie pubblica C++ è organizzata attorno a queste operazioni:

| Superficie | Scopo |
| --- | --- |
| Analyzer | Esegue il parsing e l'analisi di sorgenti o file e restituisce diagnostici strutturati. |
| Formatter | Produce una sostituzione completa del sorgente formattato. La formattazione è lessicale e non espande le macro. |
| Completion e call help | Completamento contestuale, candidati di overload raggruppati, signature help, implementazioni generate di metodi ereditati/di interfaccia, metadati host, soft builtin e voci del preprocessore. |
| Hover e navigazione | Dichiarazioni risolte, commenti di documentazione, definizioni e intervalli consapevoli dei namespace. |
| Outline e token semantici | Simboli di documento ed evidenziazione basata sulle dichiarazioni, inclusi simboli di namespace, macro, annotazioni e host. |
| Riferimenti ed evidenziazioni | Riferimenti cross-file, informazioni di lettura/scrittura ed evidenziazioni nel documento. I rami inattivi del preprocessore sono esclusi. |
| Rinomina | Validazione, intervallo esatto di preparazione e modifiche testuali sul workspace. I namespace utente sono supportati; i namespace della libreria standard sono di sola lettura. |
| Workspace | Overlay dei buffer aperti, analisi multi-documento, risoluzione delle importazioni e ricerca dei simboli del workspace. |
| Trasporto LSP | `VeroScriptLspStdio::Run` fornisce JSON-RPC su stdio, inclusi risoluzione del completamento, navigazione dei tipi, intervalli di selezione, collegamenti di documento, delta dei token semantici, formattazione di intervallo, code action di formattazione, cancellazione e invalidazione del workspace. |
| Trasporto DAP | Le superfici di debug session e adapter forniscono il debug nell'editor tramite DAP. |

Le voci di completamento per metodi generati impostano `FCompletionItem::bOverrideMember`;
`bImplementsInterfaceMember` è true quando un metodo generato soddisfa un requisito puro
di interfaccia; gli override per metodi virtuali predefiniti sono classificati come
override ereditati. `Documentation` usa la lingua attiva del tooling. `InsertText`
contiene lo scheletro del metodo generato e `bInsertTextSnippet` indica i suoi
segnaposto snippet. I candidati di overload che condividono un nome compaiono come un'unica voce con
ciascuna firma su una riga di dettaglio separata. L'LSP invia i candidati generati come
modifiche testuali esplicite e usa testo di metodo semplice quando il client non supporta
gli snippet.

Tutte le posizioni nel sorgente restituite dall'API di query C++ sono in base uno. Gli overlay
dei documenti aperti hanno priorità sui file su disco, così una query del workspace vede le
importazioni non salvate. `FWorkspaceOptions` trasporta percorsi di importazione, radici di ricerca della libreria standard,
definizioni, macro predefinite, importazioni implicite, accesso a livello di progetto e metadati opzionali
di binding host. Sia `FAnalyzeOptions` sia `FWorkspaceOptions` espongono inoltre
`IncrementalCacheDirectory` (per abilitare la cache incrementale locale su disco `VSIC v3`)
e `MaxParallelCompileThreads` (`0` usa la policy core limitata predefinita, `1`
forza la compilazione single-thread).

`FWorkspaceSymbolsOptions.WorkspaceRoots` fornisce le radici per l'indicizzazione dei simboli
dei file chiusi ed è deliberatamente separato da `ImportPaths`: indicizzare un progetto
non trasforma ogni directory indicizzata in un percorso di importazione implicito. I limiti
`MaxWorkspaceFiles` e `MaxWorkspaceFileBytes` proteggono le scansioni di workspace grandi
o non attendibili. `ShouldCancel` viene controllato in modo cooperativo durante una
scansione lunga; un risultato cancellato imposta `FWorkspaceSymbolsResult::bCancelled` e
non deve essere pubblicato né messo in cache come indice aggiornato.
La raccolta dei simboli del workspace rimuove le identità di dichiarazione duplicate, così la
stessa dichiarazione osservata tramite più importazioni viene restituita una sola volta.

`VeroScriptWorkspace::ImplementationDocument` trova tipi derivati, override corrispondenti
di interfacce o membri virtuali e corpi di funzioni/metodi definiti separatamente o generati da
annotazioni. La navigazione della dichiarazione continua a puntare alla dichiarazione.
`SourceImplementation` possiede il nome file del corpo e ne memorizza la posizione fisica;
un nome file vuoto indica che non è stato associato alcun corpo separato. La ricerca diretta dell'implementazione
per funzioni libere e metodi non virtuali non scansiona il workspace.

Gli host di embedding nativi possono fornire `AnnotationProcessing` nelle opzioni di workspace/query,
`FLspStdioRunOptions` e `FDapStdioRunOptions`/`FDapLaunchArgs`. Usare lo
stesso registro di processori congelato della compilazione. Le factory LSP e i lettori di dipendenze
devono essere sicuri per worker concorrenti di protocollo/analisi. Il contenuto e l'esistenza delle dipendenze
registrate vengono verificati prima del riutilizzo della cache semantica; i risultati di
processori con `Cacheable=false` vengono restituiti normalmente ma non vengono messi in cache.

Le dichiarazioni generate conservano la loro identità virtuale per le query e la rinomina viene
rifiutata. `GeneratedOrigin` identifica l'annotazione fisica generatrice;
le posizioni LSP standard di definition/implementation e workspace-symbol usano tale
origine. I membri generati rimangono disponibili per completamento e signature help, ma
sono omessi dall'outline di un documento fisico. La navigazione non riesegue un
processore per ottenere l'origine.

Il debug di programma cattura il codice generato durante il caricamento. I sorgenti di stack generati
portano un `sourceReference`; DAP `source` restituisce il testo immutabile catturato.
`TryGetGeneratedSource` fornisce lo stesso testo di sola lettura agli host di debug nativi.
Un host con dominio online può implementare il metodo opzionale di dominio usando i documenti generati
del proprio programma preparato, seguendo le regole di threading delle query in pausa del dominio.

`FormatRangeDocument` formatta una
selezione su righe fisiche complete e restituisce l'intervallo di sostituzione;
non riscrive solo un token parziale o un frammento di riga.
L'overload che accetta `FWorkspaceSymbolsOptions` applica gli stessi limiti del workspace
e il probe di cancellazione alla ricerca di implementazione; quando viene cancellata,
viene impostato `FNavigationResult::bCancelled` e non devono essere pubblicate definizioni parziali.
`FormatDocument` e `FormatRangeDocument` hanno overload che accettano una
larghezza di rientro e una preferenza tra spazi o tabulazioni. Una larghezza pari a zero mantiene il
valore predefinito del workspace di quattro spazi; `bInsertSpaces=false` emette una tabulazione per livello.
Il formattatore stateless accetta la stessa opzione di stile.
Il punto di ingresso stateless `VeroScriptFormat::FormatRangeSource` fornisce lo stesso
contratto di intervallo su righe fisiche intere senza un workspace aperto.

Il formattatore usa parentesi graffe in stile Allman per i corpi dei blocchi. `else`, `else if`, `catch`, `finally`
e il `while` finale di `do…while` iniziano su nuove righe allineate con la parentesi graffa chiusa precedente.
Gli inizializzatori di espressione mantengono la propria sintassi; il contenuto dei letterali e le direttive del preprocessore sono preservati senza espansione.

La formattazione di intervallo non restituisce modifiche quando un confine cade all'interno di un commento a blocco, una stringa raw o una
direttiva multiriga del preprocessore. Selezionare la direttiva completa o il codice ordinario successivo per continuare la formattazione;
il testo delle macro e le continuazioni di riga rimangono invariati.

Il tooling risolve gli identificatori dal programma parsato e dal catalogo host; non
deduce i tipi semantici dalle maiuscole/minuscole. L'albero riservato `std` e i namespace
utente sono simboli di namespace di prima classe. Ciò mantiene coerenti completamento, hover,
navigazione, riferimenti, rinomina, outline e token semantici mentre un'espressione
qualificata viene modificata.

Le voci di completamento possono usare la grammatica snippet LSP. Le voci chiamabili possono inserire
segnaposto di parametro e le voci di tipo generico possono inserire segnaposto di argomento di tipo.
L'adapter LSP invia testo di inserimento in formato snippet solo quando
il client annuncia `textDocument.completion.completionItem.snippetSupport`;
altrimenti invia testo normale. Il risultato trasporta anche priorità di ordinamento stabili
e un intervallo di sostituzione così un editor può applicare la voce senza duplicare
separatori di ambito o generici già digitati.

Le voci di segmento di namespace differiscono dalle voci di membro: nei siti di espressione/istruzione,
aggiungono `::` a `InsertText` quando nessun separatore segue l'intervallo di
sostituzione. Se `::` segue già, o se il completamento riguarda `using namespace`,
viene inserita solo la foglia.

Per un membro di un namespace qualificato, `FCompletionItem::Label` e
`InsertText` mantengono il nome foglia e qualsiasi snippet esistente, mentre
`LabelDescription` trasporta separatamente il namespace qualificato. In LSP questo corrisponde al campo
standard `labelDetails.description`; il testo snippet viene inviato solo ai client che
annunciano `textDocument.completion.completionItem.snippetSupport`, usando altrimenti testo
normale. Il server può inoltre inviare
`$valencePresentation` per l'etichetta/dichiarazione renderizzata di Valence e gli intervalli semantici
UTF-16; altri client LSP possono ignorare tale estensione. Questi campi di presentazione
non modificano mai filtro, ordinamento o testo inserito.

Il completamento classifica la qualità della corrispondenza testuale prima della priorità contestuale: esatta,
esatta senza distinzione tra maiuscole e minuscole, prefisso, confine di parola o camel-case, contenuta, poi
corrispondenze di sottosequenza. `FCompletionItem::MatchQuality` è la chiave primaria e
`SortPriority` risolve le parità, quindi le integrazioni devono preservare l'ordine dei risultati;
`sortText` di LSP trasporta lo stesso ordinamento completo. L'LSP contrassegna la prima
voce con `preselect` solo quando il suo livello esatto/esatto case-insensitive/prefisso è
strettamente migliore di ogni altra voce restituita. Le parole di tipo primitivo e contenitore
sono tipi built-in: le grafie primitive rimangono voci `keyword` in
completamento, hover e token semantici, mentre le grafie contenitore sono voci
`type`/alias di tipo. Entrambe non hanno definizione nel sorgente e la rinomina è rifiutata.
Il loro testo descrittivo di hover segue la lingua attiva del tooling; identificatori di tipo
e campi di protocollo rimangono invariati.

L'adapter LSP espone inoltre risoluzione delle voci di completamento, navigazione di type-definition e
implementation, intervalli di selezione token/riga/documento, collegamenti di documento di importazione e
inclusione, token semantici completi e delta minimi, formattazione dell'intero documento,
di intervallo espanso a righe e alla digitazione, oltre alle code action `source.formatDocument`, rimozione sicura
di importazioni duplicate `source.organizeImports` e generazione di metodi
`refactor.rewrite`. Accetta
cancellazione e notifiche di invalidazione di cartelle del workspace o file monitorati;
l'indicizzazione dei simboli del workspace per file chiusi viene messa in cache tra tali modifiche.
`VeroScriptLspStdio::Run` accetta `FLspStdioRunOptions`, incluso
`DefaultWorkspaceRoots` per l'indicizzazione dei file chiusi quando il client non fornisce
`workspaceFolders` o `rootUri`; le radici fornite dal client sostituiscono tale valore predefinito.

L'analizzatore e tutte le query accettano definizioni del preprocessore e overlay
sorgente. I cataloghi di binding aggiungono funzioni host, tipi, membri, annotazioni,
template generici e documentazione allo stesso modello di query. Un catalogo contiene
solo metadati; l'host deve comunque registrare il comportamento di runtime corrispondente.

Per il ciclo di vita a livello di rete, capacità, impostazioni, cancellazione e metodi
LSP esatti, vedere [Language Server Protocol](lsp.md). Per il trasporto separato del debugger,
vedere [Debug](debugging.md).

## Debug Adapter Protocol

Il processo `veroscript-dap` supporta DAP su standard input/output o TCP.
La forma CLI è:

```powershell
veroscript --debug hello.vs
veroscript --debug --dap-port=4711 hello.vs
```

`--dap-port` richiede `--debug` e una porta da 1 a 65535. TCP si associa a `127.0.0.1` per impostazione predefinita; `--dap-bind=<address>` cambia l'indirizzo di binding e richiede la modalità TCP. `launch` o `attach` DAP fornisce il programma e gli argomenti. Il debug usa la VM, quindi le sue prestazioni non rappresentano l'esecuzione mista o JIT.

L'adapter implementa i breakpoint di riga sorgente tramite `setBreakpoints`.
I breakpoint di eccezione e di funzione non sono implementati. Una richiesta
`setExceptionBreakpoints` vuota riesce solo come operazione di pulizia per
l'handshake standard di lancio del client; filtri di eccezione non vuoti e tutte le richieste
`setFunctionBreakpoints` restituiscono una risposta DAP fallita. Un client non deve
mostrare tali classi di breakpoint come abilitate.

Un breakpoint sorgente impostato prima di `launch` o `attach` è in sospeso e non verificato.
Dopo il caricamento del codice, l'adapter invia l'evento standard `breakpoint` con
`reason: "changed"` e lo stesso ID DAP. Verifica solo una riga che appartiene
esattamente a un sorgente compilato, rimane attiva dopo la preelaborazione e dispone di una
posizione eseguibile; non esegue mai fallback su un nome base corrispondente. I client devono
usare la riga fisica restituita, che può spostarsi in avanti all'interno di una funzione alla
riga eseguibile successiva. Vedere [Debug](debugging.md) per le regole complete di associazione.

Per le integrazioni in-process, `VeroScriptDapAdapter` segue il ciclo di vita
`Initialize` → `Launch` o `Attach` → `SetBreakpoints` → `ConfigurationDone`.
La chiamata in-process `ConfigurationDone` viene eseguita in modo sincrono; gli host di rete devono chiamarla
su un worker di esecuzione affinché il thread di protocollo possa continuare a elaborare
`pause`, `terminate` e richieste di stato in pausa. `Attach` carica un programma con
lo stesso loader di `Launch`; non si collega a una VM già in esecuzione.
`Pause` e `Terminate` sono controlli cooperativi thread-safe e
`IsStopped()`/`IsRunning()` espongono lo stato corrente di esecuzione.

`VeroScriptDapStdio::Run` accetta `FDapStdioRunOptions` per valori predefiniti come
`DefaultProgram`, `DefaultScriptArgs`, `DefaultStdlibSearchPaths`,
`DefaultEnvironment`, `DefaultWorkingDirectory` e `DefaultInput`. Un host di embedding
può impostare `LiveBindings` per usare le proprie funzioni host registrate; il catalogo
non di proprietà deve rimanere valido per l'intera esecuzione DAP. Senza binding live,
`bindingCatalogPaths` fornisce metadati/stub di binding per analisi e lancio.

`VeroScriptDapTcp::Run` accetta `FDapTcpRunOptions`. `MaxSessions=0` continua ad
accettare client fino all'arresto dell'host, `Port=0` seleziona una porta effimera e la
segnala tramite `OnListening`, e `BindAddress` dovrebbe normalmente essere
`127.0.0.1`. `bAnnounceListen=false` disabilita il messaggio predefinito di disponibilità sullo
stream di errore. L'host stdio restituisce `0` per una sessione pulita, `1` per un
errore di protocollo o I/O e `2` quando il client richiede la terminazione dell'host.

### Sessioni di debug indipendenti dal protocollo

`VeroScriptDebugSession` è il livello C++ riutilizzabile sottostante l'adapter DAP. Usarlo
quando un host o un adapter personalizzato richiede caricamento, breakpoint, callback di arresto
sincroni, ispezione e risultati di esecuzione senza implementare il protocollo DAP su
rete. `LoadSource` e `LoadFile` accettano gli stessi percorsi di importazione, definizioni,
macro predefinite, overlay sorgente, catalogo di binding opzionale, percorsi di importazione
implicita, policy di importazione e radici della libreria standard usati dal livello
workspace.

`BindBreakpoint` è il percorso rigoroso per i breakpoint sorgente di un adapter. Risolve
una riga fisica in base uno rispetto esattamente a un sorgente compilato e
restituisce `FBreakpointBinding`: un `Id` diverso da zero e la `Line` fisica effettiva
quando associato, oppure un `Message` localizzato quando non è associabile. Una riga all'interno di una
funzione può spostarsi in avanti alla riga eseguibile successiva; i chiamanti devono usare la
riga restituita invece di presupporre quella richiesta.

Configurare argomenti per singola esecuzione, ambiente, directory di lavoro, input, profondità massima
di chiamata, backend richiesto o policy JIT prima di `Run`. Il valore restituito
`FDebugRunResult` contiene `bSuccess`, `Diagnostics` strutturati, `Output` ed `ErrorOutput`
separati ed `ExitCode`. Il debugger forza comunque il
backend effettivo su `Vm`; il backend richiesto e la policy JIT sono conservati
come configurazione e le statistiche JIT registrano principalmente la conseguente invalidazione.

`SetStopHandler` viene eseguito in modo sincrono mentre l'esecuzione è in pausa. Il gestore può
usare `GetStackTrace`, `GetLocals`, `GetChildren`, `Evaluate`, `SetLocal` e
`SetChild`, poi selezionare `Continue`, `StepIn`, `StepOver` o `StepOut` con
`SetRunMode`. `RequestPause()` e `RequestCancel()` sono controlli cooperativi
thread-safe per un host asincrono. La configurazione ordinaria della sessione
e le chiamate a `Run` devono restare sul thread di controllo; mantenere viva la sessione
fino al ritorno di un'operazione richiesta.

## Confine pubblico della libreria e localizzazione

Usare gli header pubblici del tooling distribuiti con l'SDK. I file solo di implementazione
non fanno parte della superficie di integrazione supportata. Il modulo tooling
usa gli stessi cataloghi di localizzazione della CLI e del runtime. I codici diagnostici
e gli argomenti dei messaggi rimangono stabili tra le lingue di visualizzazione; selezionare una
lingua cambia la presentazione, non la semantica dello script. Vedere [Localizzazione dei diagnostici](../../../../../VeroScript/Resources/Docs/User/it-IT/localization.md).

## Copertura attuale dell'editor consapevole della sintassi

Completamento, outline, hover, signature help e token semantici riconoscono gruppi di dichiarazioni
dello stesso tipo, `do`/`while`, clausole `for` classiche con liste di espressioni e letterali `char` con segno a 8 bit.
Un inizializzatore si risolve prima che venga introdotta la propria dichiarazione; un nome in shadowing o una variabile locale di lambda
annidata non trapela in un inizializzatore di dichiarazione successivo o in un'espressione di passo `for`. Una stringa raw
multiriga riceve un token semantico stringa per riga fisica e il testo che assomiglia a un marcatore di commento
all'interno di quel letterale non viene mai classificato come commento.

## Osservatori di analisi del workspace

VeroScriptWorkspace::AnalyzeAll(OnDocument) chiama il proprio osservatore in modo sincrono una volta per documento con un percorso preso in prestito e un risultato di analisi. Copiare i dati che devono sopravvivere al callback. L'osservatore non deve aprire, chiudere né mutare altrimenti i documenti in quel workspace mentre l'analisi è in iterazione.

## Selezione della VM per analisi e debug embedded

Gli host Tooling diretti selezionano esplicitamente un interprete. Usare `VeroScriptDebugSession::SetVmBackendFactory`/`SetVmBackendPath` prima dell'esecuzione, oppure fornire `VmBackendFactory`/`VmBackendPath` in `FDebugLoadOptions` o `FDapStdioRunOptions`. Una factory e un percorso sono esclusivi. La selezione si blocca quando l'esecuzione viene avviata; clear/reload mantiene il dominio e non consente la sostituzione. Una selezione fallita preserva il backend precedente. Un launcher Runtime corrispondente fornisce il proprio backend di prodotto; il solo collegamento a Tooling non lo fa.

Le query che eseguono estensioni di compilazione tramite script usano le opzioni `ScriptCompileExtensions`, incluse `VmBackendFactory` o `VmBackendPath`, sulle opzioni di analisi/workspace. I caricamenti di debug ereditano il proprio interprete selezionato salvo che sia stato fornito un backend esplicito per le estensioni di compilazione. Il parsing e l'analisi ordinaria senza esecuzione di tali estensioni non richiedono alcuna VM. Mantenere vivi il backend selezionato e le sue risorse proprietarie per tutta la durata dell'operazione host.

<!-- docs-navigation -->

---

[Documentazione utente](index.md) · [VeroScript](../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
