# Architettura e protocolli del tooling

`VeroScriptTooling` è il livello di servizi di linguaggio condiviso dalla riga di comando,
da LSP, da DAP e da altri host. Consuma i contratti pubblici del core del linguaggio e
mantiene le query semantiche separate dal trasporto di protocollo.

LSP e DAP condividono il valore, il parser e il serializzatore JSON privati in `Private/Internal/VeroScriptToolingJson.h` e `.cpp`. L'escaping delle stringhe usa `Shared/Private/VeroScriptJsonString.h`. Framing, correlazione delle richieste, pianificazione, cancellazione e campi specifici di protocollo rimangono nei rispettivi adapter. Preservare l'ordinamento deterministico degli oggetti, la conversione numerica, il limite di profondità esistente e il testo degli errori quando si modifica l'implementazione condivisa.

## Flusso dati stratificato

La direzione di dipendenza prevista è:

1. Il core del linguaggio possiede il parsing, l'analisi semantica, il caricamento dei moduli, i
   metadati di runtime, i diagnostici e la semantica del debugger.
2. `VeroScriptWorkspace` fornisce il contesto di progetto, gli overlay dei documenti, la
   risoluzione di sorgenti e importazioni, il contesto del preprocessore, i cataloghi di binding e lo
   stato cross-file.
3. I servizi pubblici di funzionalità interrogano uno stato di sorgente o workspace e restituiscono
   tipi di risultato di tooling stabili.
4. Gli adapter LSP e DAP serializzano tali risultati e gestiscono gli aspetti di trasporto.

I servizi di funzionalità non leggono lo stato dell'editor né scrivono file sorgente. Gli adapter non
ricostruiscono risultati semantici dal testo di protocollo quando un servizio pubblico
fornisce già il risultato.

## Famiglie pubbliche di funzionalità

`VeroScriptAnalyzer` fornisce diagnostici consapevoli del workspace. I diagnostici mantengono
identificatori stabili, gravità, intervalli nel sorgente e argomenti di sostituzione. Un'analisi
può segnalare problemi nei file importati; l'adapter LSP li raggruppa per
etichetta di file e pubblica ciascun URI separatamente, inclusa una lista vuota quando i
diagnostici precedenti devono essere azzerati.

`VeroScriptOutline`, `VeroScriptNavigation`, `VeroScriptHover`,
`VeroScriptCallHelp`, `VeroScriptComplete`, `VeroScriptFindReferences`,
`VeroScriptDocumentHighlight`, `VeroScriptRename`, `VeroScriptFormat` e
`VeroScriptWorkspaceSymbols` espongono struttura tollerante al parsing, ricerca semantica,
completamento, chiamate, riferimenti, modifiche, formattazione e ricerche nel workspace.

Il livello delle funzionalità tratta i segmenti di namespace confermati come namespace, inclusi i
namespace utente annidati e l'albero standard `std::`. I cataloghi di binding host e i
soft builtin possono partecipare a ricerca, completamento, hover e simboli del
workspace. I simboli solo host usano la posizione virtuale designata per i binding host
quando un risultato di protocollo richiede un URI.

Il completamento raggruppa gli overload chiamabili con lo stesso nome visibile in un'unica voce
ed elenca ciascuna firma orientata al sorgente su una riga di dettaglio separata. In un contesto
di chiamata, la voce raggruppata usa uno stop di argomento vuoto invece di indovinare i
parametri da un singolo overload. Una voce chiamabile non in overload o generica può
includere testo di inserimento snippet quando il client annuncia
`textDocument.completion.completionItem.snippetSupport`; altrimenti l'adapter LSP
invia inserimenti in testo normale. In un contesto di chiamata, il completamento di un chiamabile
omette il proprio snippet quando una `(` di apertura segue già il target di completamento,
anche attraverso spazi bianchi o commenti, per evitare di duplicare la sintassi di chiamata.
La rinomina valida il target prima di produrre le modifiche e risolve nuovamente ciascun
riferimento prima di modificarlo. I namespace della libreria standard non sono rinominabili.
La raccolta dei riferimenti deduplica le posizioni dei token con un set locale alla richiesta e risolve ciascuna grafia di percorso esistente una volta per scansione.
I passaggi di riferimenti e rinomina usano `Internal/VeroScriptSourceQuerySession` per conservare
il programma esattamente parsato del file corrente per le proprie query puntuali. Questo stato è
locale alla richiesta, verifica le dipendenze su disco e non riutilizza programmi ripristinati o
guidati da processori.
Le variabili locali di blocco/chiamabile risolte le cui dichiarazioni appartengono al sorgente corrente
non richiedono la scansione di altri moduli aperti con la stessa grafia.
La formattazione restituisce modifiche testuali; il livello di tooling non le applica mai.

`FCompletionItem::MatchQuality` è la chiave primaria di ordinamento testuale;
`SortPriority` serve solo a spareggiare corrispondenze di pari qualità. Gli adapter di protocollo preservano
quest'ordine tramite `sortText` di LSP e impostano `preselect` solo per una corrispondenza
esatta, esatta senza distinzione tra maiuscole e minuscole o di prefisso inequivocabilmente migliore.
Le parole primitive sono voci built-in `Keyword`, mentre le parole contenitore sono voci `TypeAlias`/`type`.
Entrambe mostrano dettagli localizzati, mantengono identificatori di tipo stabili, non hanno
definizione nel sorgente e rifiutano la rinomina.

Il completamento qualificato di namespace mantiene la foglia nel campo standard LSP `label` e nel
testo di inserimento (`insertText` e, quando esiste un intervallo di sostituzione, `textEdit.newText`),
includendo uno snippet chiamabile o di tipo generico disponibile quando il client annuncia
`textDocument.completion.completionItem.snippetSupport`; altrimenti invia il
nome foglia in testo normale. Invia il contenitore in `labelDetails.description`. Per
Valence, il campo opzionale
`$valencePresentation` trasporta testo finale di etichetta/dichiarazione e intervalli semantici UTF-16;
gli altri client LSP possono ignorarlo. I metadati di presentazione non
alterano mai filtro, ordinamento o inserimento.

Il completamento dei segmenti di namespace è distinto dal completamento dei membri di namespace.
Nei siti di espressione o istruzione, una voce namespace mantiene la propria foglia in `label`
e `filterText` e aggiunge `::` all'inserimento solo quando nessun separatore segue già
l'intervallo di sostituzione. Un target `using namespace` inserisce solo la
foglia. Quando il client supporta gli snippet, le funzioni host variadiche di formattazione
come `print` usano uno stop di argomento vuoto (`print(${0})`) nei contesti di chiamata,
anziché segnaposto dedotti dal dettaglio combinato degli overload.

Per i token semantici, l'adapter LSP combina gli intervalli risolti con una baseline del lexer
per parole del linguaggio/di tipo, direttive, macro e letterali/commenti.
La baseline rimane disponibile per input incompleto e le sovrapposizioni vengono eliminate
prima della codifica del flusso LSP.

Le liste di inizializzatori dei costruttori partecipano al supporto di editing: il completamento propone
le basi dirette non usate e i campi diretti legalmente inizializzabili, mentre il signature
help risolve un campo target attraverso il suo tipo dichiarato e mostra gli overload del
costruttore di quel tipo. Le voci successive incomplete vengono ripristinate senza trattare
l'inizializzatore come un'istruzione ordinaria.

## Contratto di protocollo LSP

`VeroScriptLspStdio` gestisce il framing `Content-Length`, la correlazione JSON-RPC,
il dispatch delle richieste, la cancellazione, la pubblicazione dei diagnostici e lo stato del ciclo di vita.
Gli aggiornamenti di configurazione solo di protocollo (budget, tracciamento e limiti di risultato) conservano
gli snapshot semantici. Le impostazioni di analisi li invalidano; i limiti di rilevamento del workspace
invalidano l'indice dei simboli senza invalidare i programmi parsati.
Le richieste di funzionalità annunciate sono:

- `textDocument/completion`
- `completionItem/resolve`
- `textDocument/hover`
- `textDocument/definition`
- `textDocument/declaration` (la posizione della dichiarazione VeroScript)
- `textDocument/typeDefinition`
- `textDocument/implementation`
- `textDocument/prepareTypeHierarchy`, `typeHierarchy/supertypes` e
  `typeHierarchy/subtypes`
- `textDocument/documentSymbol`
- `textDocument/selectionRange`
- `textDocument/documentLink`
- `textDocument/foldingRange`
- `textDocument/semanticTokens/full`
- `textDocument/semanticTokens/full/delta`
- `textDocument/signatureHelp`
- `textDocument/references`
- `textDocument/documentHighlight`
- `textDocument/prepareRename`
- `textDocument/rename`
- `textDocument/formatting`
- `textDocument/rangeFormatting` (la selezione si espande a righe fisiche complete)
- `textDocument/onTypeFormatting`
- `textDocument/codeAction` (`source.formatDocument`, `source.organizeImports`
  e `refactor.rewrite`)
- `workspace/symbol` e `workspaceSymbol/resolve`

Le notifiche di ciclo di vita e sincronizzazione sono `initialize`,
`initialized`, `textDocument/didOpen`, `textDocument/didChange`,
`textDocument/didSave`, `textDocument/didClose`, `shutdown` e `exit`.
`workspace/didChangeConfiguration` aggiorna le impostazioni del workspace. Il server accetta anche
notifiche sulle cartelle del workspace e sui file monitorati, oltre a
`$/cancelRequest`, che restituisce `-32800` per una richiesta cancellata.

I trigger di completamento sono `.`, `:` e `@`; i trigger di signature-help sono `(` e
`,`; la preparazione della rinomina è annunciata. La risoluzione del completamento preserva la documentazione
fornita e promuove il dettaglio di una voce in Markdown solo quando non è presente
alcuna documentazione. Gli intervalli di selezione si annidano dal token alla riga al
documento, i collegamenti di documento risolvono importazioni e inclusioni tra virgolette e il delta dei token semantici
restituisce dati completi oppure una modifica di sostituzione in base al precedente
identificatore di risultato. `source.formatDocument` è l'azione di formattazione; il server
offre anche `source.organizeImports` quando può rimuovere in sicurezza importazioni
duplicate esatte. In una posizione vuota del cursore nel corpo di una classe o struct,
`refactor.rewrite` propone implementazioni generate per membri virtuali ereditati
accessibili e metodi di interfaccia idonei, inclusi requisiti puri
e valori predefiniti virtuali sovrascrivibili. La formattazione di intervallo
supporta selezioni parziali, le espande a righe fisiche complete
e restituisce l'intervallo di sostituzione effettivo.

Le posizioni LSP sono in base zero e usano offset di caratteri UTF-16. I tipi C++ del tooling
usano posizioni del sorgente in base uno e colonne in byte; l'adapter esegue l'unica
conversione tra questi contratti. Le modifiche incrementali sono accettate
e una versione del documento non più recente della versione tracciata viene ignorata.

## Configurazione e localizzazione

Il server legge le impostazioni `veroscript` da `initializationOptions` e da
`workspace/didChangeConfiguration.settings`. Le impostazioni includono percorsi di importazione e
importazione implicita, `stdlibPath`, definizioni, macro predefinite, policy di importazione circolare
e di accesso a livello di progetto e `bindingCatalogPaths` ordinati.

I cataloghi di binding vengono uniti in ordine; le definizioni duplicate vengono rifiutate. Un
catalogo modificato viene ricaricato alla successiva richiesta non di ciclo di vita e i documenti
aperti vengono rianalizzati. Un catalogo descrive simboli host e documentazione;
non registra callback di runtime.

`initialize.locale` è una preferenza BCP 47. Il processo mantiene il
catalogo selezionato dall'ambiente quando la preferenza non è supportata e i file o le chiavi
tradotti mancanti eseguono il fallback su `en-US`. Gli identificatori diagnostici, gli argomenti dei
messaggi, gli identificatori di binding, i nomi di tipi e membri, i campi di protocollo, gli URI,
i percorsi e il testo sorgente non sono tradotti.

## Invarianti

Le implementazioni devono preservare:

- il contratto pubblico di posizione e intervallo nel sorgente;
- l'identità del documento e la versione accettata allegata a un risultato;
- cancellazione, correlazione delle richieste e ordinamento sul canale;
- identificatori diagnostici stabili e argomenti di sostituzione;
- la distinzione tra un risultato di funzionalità vuoto e un errore di protocollo; e
- la regola secondo cui il tooling produce modifiche ma non le applica.

Per l'elenco dei metodi rivolto all'utente, gli esempi di configurazione e il comportamento dell'editor,
consultare il [Riferimento del VeroScript Language Server](../../User/it-IT/lsp.md).

## Confine di debug e DAP

Il livello di debug ha due contratti. `VeroScriptDebugSession` gestisce compilazione,
breakpoint, stepping, ispezione della VM, valutazione di espressioni, scritture su variabili,
cattura dell'output e selezione JIT/backend. `VeroScriptDapAdapter` si limita a mappare
tali operazioni su dati di richiesta ed evento in formato DAP. Non deve aggiungere JSON,
framing stdio, framing TCP o un secondo motore di breakpoint o valutazione.

`VeroScriptDebugSession::BindBreakpoint` gestisce la risoluzione tra riga fisica e mappa del
preprocessore e registra solo etichette di sorgente compilate esatte. Restituisce un
risultato non registrato con testo visualizzato localizzato per una richiesta non valida o una
richiesta non eseguibile senza alcuna posizione idonea. L'adapter preserva l'ID DAP esterno, segnala la riga
effettivamente associata e pubblica un evento `Breakpoint`/di rete `breakpoint` `changed` dopo che un
breakpoint pre-lancio viene riassociato.

`FDapLaunchArgs` trasporta sorgente o percorso, overlay per il debug multi-file,
informazioni di binding, policy di importazione, stop-on-entry, profondità di chiamata e
backend richiesto. Trasporta anche argomenti dello script, radici della libreria standard,
override di ambiente locali al lancio, directory di lavoro e stdin iniziale. L'adapter
risolve il backend effettivo prima del caricamento; il collegamento del debugger usa
`Vm` anche quando la richiesta ha selezionato `Mixed` o `Jit`. `Initialize` segnala la
stringa di versione del motore, la piattaforma host e la capacità JIT, ma questi valori sono
campi indipendenti e non vengono ricostruiti come versione di prodotto.

Il ciclo di vita dell'adapter è sincrono: `ConfigurationDone` controlla l'esecuzione fino al
suo ritorno e un evento stopped è l'unico punto valido per le operazioni continue, step,
stack, scope, variable ed evaluate. `Disconnect` riprende un'esecuzione attiva
e azzera la sessione dopo il ritorno dell'esecuzione. Un trasporto di rete deve
emettere `initialized` dopo la risposta initialize, non da
`VeroScriptDapAdapter::Initialize()` stesso.

### Contratto di trasporto DAP

Lo stato `bReadOnly` del debugger core passa attraverso `FDebugVariable` e
`FDapVariable` a `presentationHint.attributes = ["readOnly"]` sulle variabili DAP.
I payload variant immutabili annidati conservano tale stato, inclusi i risultati di watch.
Il debugger core rimane responsabile del rifiuto delle modifiche a valori immutabili.

`VeroScriptDapStdio::Run` legge e scrive JSON DAP standard con framing Content-Length
su flussi forniti dal chiamante. `FDapStdioRunOptions` fornisce valori predefiniti per
binding, percorsi di catalogo, argomenti dello script, percorsi della libreria standard, ambiente,
directory di lavoro e input iniziale. I binding live hanno precedenza sui
percorsi di catalogo; gli stub di catalogo sono sufficienti per compilazione e analisi, ma
le chiamate native richiedono un registro di binding live. I binding live sono presi in prestito e
devono sopravvivere a `Run`.

L'adapter stdio accetta `program` o `source` inline, un `fileLabel` opzionale,
`workspace`, `cwd` o `workingDirectory`, `stopOnEntry`, `args`, `input`,
`env` o `environment`, `stdlibSearchPaths` o `stdlibPath`, percorsi di importazione,
definizioni, percorsi di cataloghi di binding, policy di importazione circolare e accesso al progetto,
`backend` e `maxCallDepth`. Gli argomenti dello script vengono passati a `main(string[]
args)` senza aggiungere il percorso dello script. L'input del protocollo DAP non è esposto come
stdin dello script; `input` è il contenuto iniziale del flusso. Gli override di ambiente
sono applicati solo per l'esecuzione e vengono ripristinati successivamente. I valori della richiesta sono
risolti rispetto al workspace ove applicabile.

L'adapter valida l'input di protocollo e le raccolte limitate prima dell'esecuzione:
fino a 4096 argomenti di script, 2048 percorsi di importazione, importazione implicita o libreria standard
e 1024 voci di ambiente. JSON non valido, nomi di backend o valori di profondità di chiamata
diventano diagnostici di protocollo localizzati. `Initialize` restituisce il nome
dell'adapter, la versione simbolica, la piattaforma, la capacità JIT e i flag di capacità; questi
campi orientati alla macchina e i nomi dei metodi di protocollo non sono localizzati.

`VeroScriptDapTcp::Run` riutilizza lo stesso framing DAP su IPv4 e serve i client
in sequenza. `FDapTcpRunOptions::BindAddress` ha come valore predefinito `127.0.0.1`; un indirizzo
vuoto o `0.0.0.0` ascolta su tutte le interfacce, quindi loopback è il valore predefinito sicuro
raccomandato. `Port == 0` richiede una porta effimera, che viene segnalata tramite
`OnListening` quando il socket è pronto. `MaxSessions == 1` serve un client;
`0` indica sessioni illimitate e i valori negativi vengono normalizzati a uno. Una
disconnessione di attach non terminante chiude il client e consente la sessione
successiva. Una richiesta terminate arresta pulitamente il ciclo di ascolto; TCP mappa il risultato
di terminazione dell'host DAP su un ritorno riuscito del server, mentre altri errori di ascolto,
accettazione o sessione restano diversi da zero.

## Contratto di workspace e richieste LSP

VeroScriptLspStdio::Run è un server JSON-RPC con framing Content-Length. Il server attuale
mantiene l'analisi dei documenti su un worker in modo che i messaggi di cancellazione possano essere
osservati mentre una richiesta è in esecuzione. È un servizio LSP sopra il workspace
di Tooling, non un secondo compilatore o un modello sorgente separato.

### Inizializzazione e radici del workspace

Il client può selezionare un catalogo BCP 47 con initialize.locale. Un tag non supportato
lascia invariato il catalogo selezionato dal processo o dall'host. initializeOptions
può contenere un oggetto veroscript con le impostazioni elencate di seguito.

Il rilevamento del workspace segue un ordine di precedenza deliberato:

- workspaceFolders, quando presente come array, controlla le radici anche quando è vuoto;
  gli URI di cartella utilizzabili diventano le radici di indicizzazione dei file chiusi e un array vuoto
  significa nessuna radice.
- rootUri funge da fallback solo quando workspaceFolders non viene fornito come array.
- FLspStdioRunOptions::DefaultWorkspaceRoots viene usato solo quando l'inizializzazione
  non fornisce né workspaceFolders né rootUri.

Le radici del workspace sono radici di indicizzazione, non percorsi di importazione. Vengono scansionate ricorsivamente
solo per file .vs; le directory .git, .verocache, build, dist, Binaries e Intermediate
vengono saltate. I documenti aperti e gli overlay di sorgente espliciti hanno
precedenza su un file letto da una radice. workspace/didChangeWorkspaceFolders
aggiorna le radici e workspace/didChangeWatchedFiles invalida l'indice dei file chiusi
e rianalizza i documenti aperti.

Il server annuncia sincronizzazione open/close, modifiche incrementali del testo e
notifiche di salvataggio con testo del documento incluso. Durante la modifica conserva
l'ultimo snapshot strutturalmente utilizzabile per le query sui simboli dei documenti aperti, in modo che un
buffer temporaneamente incompleto non cancelli inutilmente tutti i dati di navigazione.
Il buffer live rimane autorevole per i diagnostici e le richieste che richiedono
il sorgente corrente.

### Superficie LSP annunciata

La risposta initialize annuncia la seguente superficie di protocollo stabile:

- Completamento e completionItem/resolve, con caratteri trigger ., : e @.
- Operazioni di hover, definition, declaration, type definition, implementation e
  preparazione/interrogazione della gerarchia dei tipi.
- documentSymbol, selectionRange, foldingRange, documentLink, token semantici
  completi e delta dei token semantici. I token semantici di intervallo non sono annunciati.
- Signature help, riferimenti, evidenziazioni del documento, prepareRename e rename.
- Formattazione dell'intero documento, formattazione di intervallo e formattazione alla digitazione. La formattazione
  alla digitazione viene attivata da ;, } o un carattere di nuova riga.
- workspace/symbol e workspaceSymbol/resolve.
- Azioni sul codice sorgente per source.formatDocument, source.organizeImports e
  refactor.rewrite, incluso codeAction/resolve.

La ricerca di implementazione è intenzionalmente diversa dalla navigazione ordinaria:
restituisce dichiarazioni derivate concrete o override e non associa una richiesta di
implementazione alla definizione originale. I risultati dei simboli del workspace
possono includere documenti aperti, file chiusi sotto le radici configurate e
simboli soft/host quando le relative opzioni di catalogo sono abilitate.

### Cancellazione delle richieste e misure di salvaguardia

Il server accetta $/cancelRequest mentre è in corso l'elaborazione di un'altra richiesta.
Anche la raccolta di simboli del workspace di lunga durata riceve un probe cooperativo di
cancellazione. Una richiesta cancellata o scaduta restituisce l'errore di cancellazione LSP e
non deve pubblicare né mettere in cache un indice parziale di simboli del workspace.

Le misure di salvaguardia predefinite del server sono:

- Scadenza di 2.000 ms per le richieste interattive; scadenza di 5.000 ms per l'analisi semantica.
- 512 voci di completamento per risposta.
- 2.000 simboli del workspace per risposta.
- 5.000 posizioni di riferimento per risposta.
- 10.000 file del workspace indicizzati.
- 2 MiB di dimensione massima del sorgente per singolo file del workspace indicizzato.

Le impostazioni veroscript corrispondenti sono lspRequestTimeoutMs, lspAnalysisTimeoutMs,
maxCompletionItems, maxWorkspaceSymbolResults, maxReferenceResults,
maxWorkspaceFiles e maxWorkspaceFileBytes. I valori vengono limitati a intervalli sicuri
definiti dal server. Le opzioni dei simboli del workspace possono abbassare i limiti di risorse
del workspace per una singola query C++, ma non possono aggirare i limiti configurati su
VeroScriptWorkspace.

### Formattazione e azioni sul codice sorgente

VeroScriptFormat è lessicale. `FFormatOptions` usa per impostazione predefinita quattro spazi per
livello di rientro; impostare `bInsertSpaces=false` per emettere una tabulazione per livello. La
formattazione LSP rispetta i campi `options.insertSpaces` e `options.tabSize` della richiesta:
`insertSpaces=false` emette una tabulazione per livello;
altrimenti `tabSize` imposta gli spazi per livello, con un massimo di 16 e valore predefinito
quattro se assente o non valido. Definizioni e macro predefinite sono accettate per i
chiamanti che formattano e poi rianalizzano, ma la formattazione stessa non espande
le macro.

La formattazione di intervallo espande una selezione a righe fisiche complete e restituisce
l'intervallo di sostituzione effettivo in FRangeFormatResult. Ciò impedisce che un frammento all'interno
di un token o di una riga produca una modifica parziale non valida. Una formattazione fallita restituisce
una modifica LSP vuota invece di sostituire il documento con un risultato non affidabile.

Le azioni sul codice sorgente annunciate sono deliberatamente conservative. Format document
restituisce una singola modifica per l'intero documento quando la formattazione riesce. Organize imports
rimuove solo le righe di importazione duplicate con lo stesso testo lessicale; quando sono presenti
delimitatori di commento a blocco, rinuncia alla modifica perché il confronto orientato alle righe
non può distinguere in sicurezza codice e testo commentato. codeAction/resolve
restituisce l'azione già materializzata senza modificarne il payload di modifica.

### Contratto del workspace C++

VeroScriptWorkspace::WorkspaceSymbols unisce buffer aperti, overlay espliciti
e file chiusi sotto WorkspaceRoots. MaxWorkspaceFiles e
MaxWorkspaceFileBytes si applicano al rilevamento dei file chiusi; non sono limiti di
risoluzione delle importazioni. FWorkspaceSymbolsOptions::ShouldCancel viene preso in prestito per una
singola invocazione di query e non viene mai trattenuto. Una query cancellata imposta bCancelled; la stessa regola si applica quando
ImplementationDocument delega a una query di simboli del workspace cancellata. I chiamanti
devono trattare i relativi simboli o implementazioni come incompleti e non devono metterli in cache né
pubblicarli.

La cache dei simboli del workspace viene usata solo per la query predefinita non personalizzata e
viene invalidata da modifiche a documenti o configurazione. Opzioni specifiche della query,
overlay espliciti, radici, limiti e probe di cancellazione non vengono inclusi in
tale risultato in cache.

## Commenti di documentazione nel sorgente

Le query di completamento allegano la documentazione proveniente da commenti contigui `//`/`///` o `/* ... */` immediatamente precedenti alle macro del preprocessore definite nel sorgente; la documentazione di completamento host proviene dai metadati di binding. `completionItem/resolve` preserva la documentazione fornita e usa `detail` come Markdown solo quando la documentazione è assente. Hover estrae i commenti contigui prima delle dichiarazioni nel sorgente e formatta i tag `@param name text`, `@return text` e `@returns text` con etichette del catalogo della lingua attiva; i tag sconosciuti rimangono nel corpo del commento. Questa è una convenzione di presentazione del Tooling e non modifica la gestione dei commenti da parte del compilatore.

## Pianificazione dei token semantici

I token semantici usano un worker di analisi separato. Il worker di protocollo ordinato possiede gli aggiornamenti dei documenti, lo stato delle richieste e l'output; i job di analisi possiedono copie di buffer/opzioni/binding e pubblicano snapshot immutabili di parsing/token solo dopo la validazione di versione e dipendenze. Le richieste full/delta sulla stessa versione riutilizzano flussi completi. Hover, definition e completion riutilizzano snapshot parsati validi; gli snapshot di colorazione ripristinati non vengono usati come AST originali per query puntuali. I probe di cancellazione/scadenza raggiungono lexing, preprocessing, parsing, importazioni, attraversamento dei simboli e codifica. La cancellazione in coda risveglia il worker di protocollo; i job scaduti escono dalla coda senza attendere l'analisi attiva. I valori predefiniti sono 2000 ms per le richieste interattive e 5000 ms per l'analisi semantica. `lspAnalysisTimeoutMs` separa il budget di analisi e `lspTraceAnalysis` abilita la profilazione. Vedere i [budget delle richieste](../../User/it-IT/lsp.md).

### Contratti di callback, cache e ciclo di vita

`FSemanticTokensOptions::ShouldCancel` e `RecordStage` sono presi in prestito solo per l'invocazione sincrona della query ed eseguiti sul relativo thread di analisi. Le catture devono rimanere valide fino al ritorno della chiamata. La cancellazione restituisce `bCancelled` senza token; i risultati incompleti non devono essere pubblicati né messi in cache. Le eccezioni dell'osservatore di profilazione vengono ignorate. `FSemanticTokensResult::Snapshot` possiede il programma e lo storage del sorgente, ma è uno stato interno opaco del tooling, non un'API esterna supportata di cache o riutilizzo.

Il riutilizzo richiede corrispondenza di contenuto/versione del documento, configurazione e dipendenze. I timestamp su disco vengono acquisiti prima di leggere sorgenti/pacchetti importati e ricontrollati prima della pubblicazione o del riutilizzo; stamp non validi impediscono il riutilizzo. Anche le modifiche agli overlay invalidano le importazioni interessate. Chiudere e riaprire un URI azzera lo stato di parsing/token e i vecchi ID risultato anche quando la nuova versione del documento riparte da un numero minore. Le modifiche alla configurazione di analisi invalidano i job in corso. Etichette di sorgente uguali evitano canonicalizzazioni ridondanti del filesystem; etichette diverse continuano a usare il confronto del percorso canonico.

`VeroScriptLspResponsivenessTest.py` esercita il processo stdio reale: riutilizzo full/delta, hover durante l'analisi, cancellazione, scadenze, modifiche alle dipendenze, cambiamenti di configurazione e chiusura/riapertura. I test di lexer e workspace coprono il nuovo tentativo dopo la cancellazione e le modifiche su disco tra caricamento e costruzione dello snapshot. Mantenere queste regressioni nei test di proprietà di Tooling/core.

Su Darwin, `Private/Internal/VeroScriptLspThread.h` crea i worker di protocollo e semantici con stack pthread da 8 MiB. Le altre piattaforme usano `std::thread`. Preservare il comportamento di join/proprietà; lo stack del worker più ampio non aumenta i limiti del parser o dell'analisi. L'output JSON in virgola mobile usa l'helper privato condiviso descritto in [Conversione decimale del core](../../../../../VeroScript/Resources/Docs/Developer/it-IT/architecture-and-pipeline.md#floating-formatting-support).

## Condivisione delle query preparate e riutilizzo incrementale

`FPreparedQuerySession` (indicizzata da `vs-pqs-v3`) coordina la condivisione delle preparazioni in corso e completate, il riutilizzo degli snapshot cross-file, la validazione preparata lock-free (`CORE-04`) e il parsing sicuro alla cancellazione delle dichiarazioni generate tra i worker LSP. Prima di riutilizzare qualsiasi programma o snapshot di token in cache, le dipendenze su disco vengono verificate sia tramite metadati sia tramite digest del contenuto, in modo che riscritture con stessa dimensione e stesso mtime invalidino i risultati dipendenti. Quando è configurata una directory di cache incrementale (`CORE-11`), `FCompileReuseSession` riutilizza le prove a livello di membro (`FSymbolProofIndex`, `CompileInputProofVersion = 3`) e gli shard di modulo `VSIC v3`, eseguendo silenziosamente il fallback alla compilazione in memoria in caso di mancata corrispondenza, corruzione, avvisi, processori con `Cacheable = false` o directory non scrivibili.

<!-- docs-navigation -->

---

[Documentazione sviluppatore](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/it-IT/index.md)

Lingua: [en-US](../en-US/architecture-and-protocols.md) · [de-DE](../de-DE/architecture-and-protocols.md) · [es-ES](../es-ES/architecture-and-protocols.md) · [fr-FR](../fr-FR/architecture-and-protocols.md) · [it-IT](architecture-and-protocols.md) · [ja-JP](../ja-JP/architecture-and-protocols.md) · [ko-KR](../ko-KR/architecture-and-protocols.md) · [pt-BR](../pt-BR/architecture-and-protocols.md) · [ru-RU](../ru-RU/architecture-and-protocols.md) · [zh-CN](../zh-CN/architecture-and-protocols.md) · [zh-TW](../zh-TW/architecture-and-protocols.md)
