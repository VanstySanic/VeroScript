# Workspace, LSP e DAP

## Stato del workspace

`VeroScriptWorkspace` è il confine stateful per il contesto di progetto e modulo.
Possiede gli overlay dei documenti aperti, la risoluzione di sorgenti e importazioni, l'analisi
cross-file, i simboli del workspace, il contesto del preprocessore e gli input dei cataloghi di binding.
Un overlay aperto ha precedenza sul file corrispondente su disco. Chiudere
il documento termina il ciclo di vita di quell'overlay.

`TryGetDocument` restituisce una copia di proprietà di un buffer aperto. Un percorso mancante restituisce
`false` e lascia invariato l'output. Usare `SnapshotDocuments` per le query
che richiedono tutti i buffer; le letture LSP su singolo documento non copiano sorgenti non correlati.

Le opzioni del workspace includono percorsi di importazione, percorso della libreria standard, importazioni
implicite, definizioni, macro predefinite, policy sulle importazioni circolari, accesso a livello di
progetto e percorsi ordinati dei cataloghi di binding. I cataloghi vengono uniti in ordine;
le definizioni duplicate vengono rifiutate. Un catalogo descrive funzioni host, tipi,
membri, annotazioni, template e documentazione. Non registra
comportamenti di runtime.

L'LSP ricarica i cataloghi di binding quando cambiano timestamp o dimensioni dei file oppure quando un watcher di catalogo segnala una modifica. Carica
la sostituzione completa prima di inserirla nel workspace; un catalogo non disponibile
o incompleto mantiene gli ultimi binding validi e segnala uno stato offline
tramite `window/logMessage`. Uno snapshot valido successivo aggiorna l'analisi.

## Ciclo di vita dei documenti e invalidazione

L'host LSP crea un overlay su `textDocument/didOpen`, applica modifiche incrementali
su `textDocument/didChange`, lo aggiorna dal campo opzionale `text`
su `textDocument/didSave` e lo rimuove su `textDocument/didClose`.
I diagnostici vengono pubblicati dopo l'apertura, una modifica accettata, il salvataggio e una modifica
alla configurazione del workspace.

Le versioni dei documenti sono tracciate per URI. Una modifica la cui versione è precedente o
uguale all'ultima versione accettata viene ignorata, in modo che messaggi client ritardati non possano
sostituire testo più recente. Riaprire un URI avvia un nuovo ciclo di vita dell'overlay.

L'host LSP può continuare a leggere input mentre una richiesta è in esecuzione, ma il lavoro
delle richieste è limitato ed elaborato in ordine di ricezione sul canale. Un client può cancellare una richiesta
in sospeso con `$/cancelRequest`; il server segnala JSON-RPC `-32800`.

## Flusso delle funzionalità di linguaggio

I servizi diretti e il loro ambito sono:

- `VeroScriptAnalyzer`: diagnostici consapevoli del workspace, inclusi i file importati;
- `VeroScriptComplete`: completamento consapevole del contesto e del prefisso;
- `VeroScriptCallHelp`: firme chiamabili e aiuto sulla posizione degli argomenti;
- `VeroScriptHover`: informazioni risolte su simboli e tipi;
- `VeroScriptNavigation`: posizioni di definizione e dichiarazione;
- `VeroScriptFindReferences`: riferimenti nel contesto sorgente richiesto;
- `VeroScriptDocumentHighlight`: riferimenti filtrati al file corrente;
- `VeroScriptOutline`: simboli di documento tolleranti al parsing;
- `VeroScriptWorkspaceSymbols`: simboli appiattiti nell'intero workspace;
- `VeroScriptRename`: target validati e modifiche ai riferimenti risolti nuovamente; e
- `VeroScriptFormat`: modifiche testuali sull'intero documento e su intervalli espansi a righe intere.

L'adapter LSP espone questi servizi tramite completamento e risoluzione del completamento,
hover, definition, declaration, type definition, implementation e
gerarchia dei tipi; simboli di documento, intervalli di selezione e ripiegamento e collegamenti
di documento; token semantici completi e delta; signature help; riferimenti ed
evidenziazioni; prepare rename e rename; formattazione di documento, intervallo e alla digitazione;
le code action `source.formatDocument`, `source.organizeImports` e `refactor.rewrite`;
e simboli del workspace con resolve. `source.organizeImports` viene
restituita quando le importazioni duplicate esatte possono essere rimosse in sicurezza. `refactor.rewrite`
propone implementazioni di metodi generate in una posizione vuota del cursore dentro una
classe o struct. La formattazione di intervallo espande la selezione richiesta a righe
fisiche complete e restituisce l'intervallo di sostituzione effettivo; non richiede
che la selezione copra l'intero documento.

I segmenti di namespace vengono risolti semanticamente, non in base alle maiuscole/minuscole dell'identificatore. Ciò
include i namespace utente annidati e l'albero dei namespace `std::`. Le voci del catalogo host
e i soft builtin possono partecipare ai risultati semantici; le posizioni solo host
usano l'URI virtuale `veroscript:host-bindings`.

Il completamento mantiene `FCompletionItem::MatchQuality` come rango testuale primario
e usa `SortPriority` solo per risolvere eventuali parità. Gli adapter devono preservare
l'ordine dei risultati; `sortText` di LSP rappresenta lo stesso ordinamento e assegna
`preselect` solo a una corrispondenza esatta, esatta senza distinzione tra maiuscole e minuscole o di prefisso
inequivocabilmente migliore. Le parole primitive rimangono `Keyword` in completamento, hover e token
semantici; le parole contenitore sono `TypeAlias`/`type`. Entrambe sono tipi built-in con
dettaglio localizzato, nessuna definizione nel sorgente e non sono mai target di rinomina.
Usare le chiavi di catalogo `tooling.builtin_type.detail` e `tooling.builtin_type.documentation`
per tale testo visualizzato; non tradurre campi di protocollo o identificatori
di tipo.

Gli overload chiamabili che condividono un nome visibile sono raggruppati in una singola voce di
completamento, con una firma orientata al sorgente per riga di dettaglio. Nei contesti di chiamata, il
gruppo usa uno stop snippet di argomento vuoto invece di selezionare i parametri da
un singolo overload. In una posizione vuota o di prefisso identificatore nel corpo di una classe o struct,
il completamento propone anche membri virtuali ereditati accessibili e non final
che non sono già implementati, insieme ai metodi di interfaccia idonei,
inclusi requisiti puri e valori predefiniti virtuali sovrascrivibili. Le firme generiche sono specializzate per il tipo derivato;
il corpo del metodo generato contiene uno stub modificabile `throw 0;`. Le implementazioni pure di interfaccia
omettono `override`. In una posizione vuota del cursore, gli stessi candidati
sono disponibili anche come code action `refactor.rewrite`.

Le voci di completamento generate impostano `FCompletionItem::bOverrideMember`;
`bImplementsInterfaceMember` distingue le implementazioni di interfaccia dagli
override ereditati. `Documentation` usa la lingua attiva del Tooling e
`bInsertTextSnippet` contrassegna lo snippet generato in `InsertText`.

Per un membro di namespace qualificato, `FCompletionItem::Label` e `InsertText`
mantengono il nome foglia e qualsiasi snippet prodotto dal tooling; `LabelDescription`
contiene il namespace qualificato. Durante la serializzazione in LSP, includere il testo snippet
solo se il client annuncia
`textDocument.completion.completionItem.snippetSupport`; altrimenti inviare il
nome foglia come testo normale. Serializzare il namespace come campo LSP standard
`labelDetails.description`.
Il campo opzionale `$valencePresentation` aggiunge l'etichetta/dichiarazione renderizzata per Valence
e gli intervalli semantici UTF-16, che gli altri client LSP possono ignorare. Non deve
alterare filtro, ordinamento o inserimento.

L'adapter LSP dei token semantici unisce gli intervalli semantici risolti con una baseline
del lexer. Il fallback copre parole del linguaggio/di tipo, direttive, macro e
letterali/commenti su ogni riga fisica valida, rimane utilizzabile durante il ripristino del
parsing e rimuove le sovrapposizioni prima di codificare il flusso LSP.

## Diagnostici e localizzazione

I diagnostici sono raggruppati per il file sorgente segnalato dall'analisi. I file importati
ricevono quindi ciascuno la propria notifica `textDocument/publishDiagnostics`.
Il documento analizzato viene pubblicato anche quando è pulito e i file che avevano
diagnostici nell'analisi precedente ma non in quella corrente vengono esplicitamente
azzerati con una lista vuota.

`initialize.locale` è una preferenza BCP 47 per il testo visualizzato dei diagnostici e del
tooling. Le preferenze non supportate preservano il catalogo selezionato dall'ambiente
del processo; file o chiavi mancanti eseguono il fallback su `en-US`. Identificatori diagnostici
stabili e argomenti dei messaggi rimangono dati orientati alla macchina. Campi di protocollo,
URI, percorsi, identificatori, nomi di tipi e testo sorgente non vengono mai tradotti.

## Debug

`VeroScriptDebugSession` mappa caricamento del core, esecuzione, callback di arresto, frame
di stack, ambiti, variabili e valutazione su dati di tooling.
`VeroScriptDapAdapter` mappa tali risultati su messaggi DAP, mentre
`VeroScriptDapStdio` e `VeroScriptDapTcp` forniscono trasporti indipendenti.
Non devono reimplementare valutazione della VM, semantica dei breakpoint o ciclo di vita
degli oggetti.

`VeroScriptDebugSession::SetOutputHandler` riceve l'output svuotato mentre
`Run()` è attivo. Il callback riceve il frammento di testo e un booleano che
distingue lo standard error dallo standard output. `FDebugRunResult` cattura
i flussi completi in `Output` ed `ErrorOutput`, e l'adapter DAP emette
corrispondenti eventi di output `stdout` e `stderr` prima che l'esecuzione termini.

Identificatori di protocollo DAP, percorsi e testo delle espressioni rimangono invariati dalla
localizzazione. Per la configurazione e il contratto LSP rivolti all'utente, consultare
il [Riferimento del Language Server](../../User/it-IT/lsp.md).

## Contratto della sessione di debug

Il core non ha alcun interprete implicito. Gli host nativi selezionano un backend con
`SetVmBackendFactory` / `SetVmBackendPath`, oppure i mutuamente esclusivi
`FDebugLoadOptions::VmBackendFactory` / `VmBackendPath`. `FDapLaunchArgs` e
`FDapStdioRunOptions` trasportano la stessa selezione lato host; questi non sono argomenti
JSON DAP. I prodotti standalone LSP e DAP selezionano già la VM ufficiale.
La sessione di debug mantiene un unico dominio di esecuzione: dopo l'inizio dell'esecuzione la
selezione del backend è fissa, anche attraverso `Clear` e ricaricamenti. Ripetere la
stessa factory, directory o percorso di libreria equivalente nelle opzioni di caricamento è una no-op.
Una selezione del backend rifiutata durante un caricamento azzera il vecchio programma e lo stato
del debugger, così un `Run` successivo non può eseguire codice obsoleto.

Per i caricamenti di debug, una selezione VM `ScriptCompileExtensions` non specificata eredita
la factory del dominio di debug. Le query del workspace preservano una selezione esplicita
della VM del compilatore per singola richiesta. Selezionare una VM del compilatore da sola non esegue estensioni
né disabilita le cache di analisi dei sorgenti ordinari; radici/importazioni effettive e policy di
elaborazione continuano a governare preparazione e idoneità alla cache.

`VeroScriptDebugSession` è indipendente dal protocollo ed è sicura da ospitare direttamente in
un IDE, processo di test o adapter. `LoadSource` e `LoadFile` restituiscono
`FDebugLoadResult` e compilano con overlay, definizioni, policy di importazione e un
catalogo di binding opzionale non di proprietà. `Clear` invalida il modulo caricato e
il relativo stato del debugger. `SetBreakpoint` restituisce un identificatore locale alla sessione e
accetta un'etichetta di file sorgente, una riga in base uno e una condizione opzionale.

`BindBreakpoint` è il percorso più rigoroso dell'adapter: risolve una riga fisica
del sorgente in base uno tramite la mappa del preprocessore contro esattamente un sorgente compilato,
quindi registra solo la posizione preelaborata risolta con
`SetExactBreakpoint`. Non restituisce alcuna registrazione per una richiesta inattiva, mancante,
ambigua o fuori intervallo, o per una richiesta non eseguibile senza alcuna
posizione idonea, insieme a testo visualizzato localizzato. Una richiesta all'interno di una funzione può spostarsi in avanti alla sua
riga fisica eseguibile successiva; l'inizializzazione di modulo richiede una riga esatta.

`SetRunMode` seleziona il comportamento continue, step-in, step-over o step-out.
`SetExecutionBackend`, `SetMaxCallDepth` e `SetJitPolicy` vengono applicati prima
dell'esecuzione della VM. `GetLastJitStats` segnala lo snapshot di esecuzione più recente.
Collegare un debugger forza il backend effettivo su `Vm` e invalida la
cache JIT, così il comportamento del debugger non dipende mai da una voce compilata nativa.

Gli handler di arresto e output sono sincroni. Lo stop handler riceve
`EDebugStopReason`; l'output handler riceve testo più un flag di flusso di errore.
`GetStackTrace`, `GetLocals`, `GetChildren` ed `Evaluate` sono validi mentre
l'esecuzione è in pausa. `SetLocal` e `SetChild` aggiornano il valore in pausa selezionato e restituiscono
errori di valutazione strutturati invece di lanciare errori specifici di protocollo.
`FDebugRunResult` preserva diagnostici, output, output di errore e codice di uscita;
il flag di successo deve essere interpretato separatamente dal codice di uscita.

## Ciclo di vita dell'adapter DAP

`VeroScriptDapAdapter` è un mapper di richieste/eventi in-process, non un server DAP
su rete. Un host chiama `Initialize`, quindi `Launch` o `Attach`, installa i
breakpoint e chiama `ConfigurationDone`. `ConfigurationDone` blocca per tutta la durata di
`Run` ed emette `Stopped`, seguito da eventi di output e terminali ove applicabile.
L'identificatore del thread principale è l'identificatore stabile a thread singolo dell'adapter.

`setBreakpoints` mantiene ID DAP stabili anche quando un sorgente sostituisce le proprie voci.
Prima del caricamento, le sue voci sono in sospeso e non verificate. Il caricamento le riassocia
tramite `BindBreakpoint` ed emette un evento `Breakpoint` per ciascuna voce; gli adapter
di rete lo serializzano come evento standard `breakpoint` con `reason: "changed"`.
La riga DAP restituita è la riga fisica effettivamente associata, non necessariamente quella
richiesta.

Continue, `Next`, `StepIn`, `StepOut`, `StackTrace`, `Scopes`, `Variables`,
`Evaluate` e `SetVariable` sono validi mentre l'adapter segnala un contesto
in pausa. Nel percorso carica-ed-esegui, il callback sincrono dell'evento stopped è
il punto in cui chiamarli; un dominio live gestisce queste richieste sul proprio thread
di protocollo mentre l'esecuzione di proprietà dell'host rimane in pausa.
Il metodo in-process `Attach` (su rete `attachMode: "program"` o omesso)
carica un sorgente o un file con la stessa semantica di `Launch`; non
si collega a una VM già in esecuzione. `Disconnect` riprende un'esecuzione attiva ed
esegue la pulizia dopo il ritorno dell'esecuzione.

Per un runtime persistente preparato dall'host, passare un `IVeroScriptLiveDebugDomain`
all'overload a quattro argomenti di `VeroScriptDapStdio::Run` (o all'overload a due argomenti
di `VeroScriptDapTcp::Run`) e inviare DAP `attach` con
`attachMode: "domain"` e `domainId`.
Il corpo della risposta `initialize` imposta `veroscriptSupportsDomainAttach` su `true`
solo quando al server è stato fornito un bridge di dominio; altrimenti è `false`.
I client devono richiedere che questo campo sia esattamente `true` prima di inviare una richiesta
di attach di dominio. Un campo mancante o falso significa che l'attach di dominio non è disponibile;
non eseguire il fallback su attach di programma o launch, poiché host più vecchi potrebbero ignorare
`attachMode` e caricare un programma.
Quando presente, `attachMode` deve essere la stringa `domain` o `program` su una
richiesta `attach`; `domainId` deve essere una stringa ed è valido solo in modalità dominio.
Campi non validi fanno fallire la richiesta senza eseguire fallback al caricamento del programma.
La risposta attach include identità host/dominio, revisioni di sorgente e binding,
versioni del sorgente e capacità target specifiche del dominio. Le capacità DAP di
`initialize` descrivono l'adapter tra le sue modalità launch e attach;
usare la risposta attach per le operazioni supportate da questo dominio.
`configurationDone`
attiva i breakpoint senza lanciare un programma; la connessione rimane aperta
tra successive chiamate dell'host. L'implementazione del dominio gestisce la configurazione del debugger
prima dell'esecuzione, il dispatch ai safe-point, l'invalidazione dei frame in pausa e la
policy di ripresa alla disconnessione. L'adapter non si collega a una VM già
in esecuzione di codice JIT. Una disconnessione predefinita lascia vivo l'host. L'host deve
mantenere l'oggetto dominio fino alla fine della sessione DAP. Questo protocollo espone un
contesto di debug attivo come thread DAP 1; gli host con chiamate concorrenti devono
serializzare i propri contesti sottoposti a debug per questo dominio.

Gli host in-process possono passare un `IHostBindingCatalog` live tramite gli argomenti di
lancio. Un adapter out-of-process deve usare dati di catalogo serializzati e non può
trattenere il puntatore in-process. Nomi DAP, percorsi, espressioni, coordinate del
sorgente e campi del payload degli eventi sono dati macchina e rimangono invariati dalla
localizzazione.

## Semantica dell'output di debug e del completamento

VeroScriptDebugSession::Run preserva la distinzione tra output osservabile
e completamento del processo:

- FOutputHandler riceve stdout come output con buffering di riga. Una riga completa,
  std::console::flush o il buffer pendente limitato dell'implementazione svuota
  il frammento corrente; stderr viene inoltrato immediatamente.
- FDebugRunResult::Output e FDebugRunResult::ErrorOutput mantengono i flussi completi
  catturati anche quando non è installato alcun output handler. Le eccezioni dell'handler
  sono isolate dal programma sottoposto a debug.
- bSuccess descrive il successo dell'esecuzione, non il risultato del processo. Un
  int main riuscito può quindi avere un ExitCode diverso da zero; un'esecuzione fallita restituisce
  diagnostici e un codice di uscita di errore.
- Il collegamento del debugger forza il backend di esecuzione effettivo su VM e
  invalida la cache JIT. SetExecutionBackend rimane la preferenza pre-debug memorizzata
  e non sovrascrive questa invariante del debugger.
- Il caricamento del sorgente registra le mappe di riga del preprocessore. Breakpoint e posizioni
  di stack vengono rimappati sulle posizioni fisiche del sorgente, mentre i breakpoint condizionali
  e la valutazione di debug usano le definizioni attive e le macro
  predefinite.

## Contratto di trasporto e lancio DAP

`VeroScriptDapStdio::Run` usa il framing Content-Length DAP su flussi di input e output
forniti dal chiamante. `FDapStdioRunOptions` fornisce valori predefiniti per binding live
o cataloghi di binding, argomenti dello script, radici della libreria standard,
ambiente, directory di lavoro e input iniziale. I binding live sono presi in prestito
per la durata di `Run` e hanno precedenza sui percorsi di catalogo; i dati di catalogo
supportano compilazione e analisi, mentre le chiamate native richiedono il registro live.

Launch e Attach in modalità programma accettano `program` o `source` inline, `fileLabel`, `workspace`,
`cwd` o `workingDirectory`, `stopOnEntry`, `args`, `input`, `env` o
`environment`, `stdlibSearchPaths` o `stdlibPath`, percorsi di importazione e importazione
implicita, definizioni e macro predefinite, percorsi di cataloghi di binding, policy di importazione
circolare e accesso al progetto, `backend` e `maxCallDepth`. `args` viene passato a
`main(string[] args)` senza il percorso dello script. L'adapter usa `input` come
stdin iniziale dello script; lo stdin del protocollo DAP non viene inoltrato allo script.
Le modifiche di ambiente hanno ambito limitato all'esecuzione e vengono ripristinate successivamente.

L'adapter rifiuta JSON malformato, backend non supportati, valori di profondità di chiamata
non validi e raccolte sovradimensionate prima di avviare l'esecuzione. I limiti sono
4096 argomenti di script, 2048 percorsi di importazione, importazione implicita o libreria standard
e 1024 voci di ambiente. `Initialize` restituisce metadati di protocollo e
flag di capacità, mentre i nomi dei metodi di protocollo e i campi orientati alla macchina rimangono
identificatori esatti. `jitCapability` identifica il contratto di servizio JIT del core
(attualmente `backend-services`), non il backend selezionato o le sue capacità di codice
nativo; gli host di esecuzione le ottengono da `IJitBackendFactory::GetDescription()`.

Gli host di esecuzione possono selezionare direttamente una factory di backend o chiamare `SetJitBackendPath`
con un percorso UTF-8 esplicito di libreria o directory. Il loader del core verifica la compatibilità
ABI del modulo e mantiene viva la libreria finché le sue factory e i suoi artefatti
sono trattenuti. Non ricerca backend tramite `PATH` o valori predefiniti d'ambiente.
Il tooling non carica un modulo JIT: il campo DAP `backend` memorizza solo una preferenza di
esecuzione e l'esecuzione di debug rimane sulla VM. Per l'attach di dominio, l'host
possiede la selezione del backend e deve preparare il bridge di debug prima dell'esecuzione.

Per un endpoint arrestabile, impostare `FDapTcpRunOptions::Control` su un `FDapTcpRunControl` condiviso e chiamare `RequestStop()` dall'host. Questo risveglia le attese sui socket e scollega un dominio live secondo la sua normale policy di ripresa. Eseguire il join del thread `Run` prima di rilasciare il dominio o scaricare il modulo. Usare un controllo nuovo dopo una richiesta di arresto.

`VeroScriptDapTcp::Run` fornisce lo stesso framing su IPv4 e accetta i client
in sequenza. Il suo indirizzo di binding predefinito è `127.0.0.1`; un indirizzo vuoto o
`0.0.0.0` ascolta su tutte le interfacce. `Port == 0` seleziona una porta effimera e
invoca `OnListening` con la porta associata. `MaxSessions == 1` serve un client,
`0` è illimitato e i valori negativi si comportano come uno. Una disconnessione pulita
di attach non terminante chiude solo il client; una richiesta terminate arresta il ciclo
del server. TCP mappa la terminazione dell'host su un ritorno riuscito del server e preserva
gli altri errori come risultati diversi da zero.

## Lingua DAP e semantica di terminazione dell'attach

DAP stdio tratta initialize.arguments.locale come una preferenza BCP 47. Un
tag non supportato lascia invariato il catalogo selezionato dall'ambiente. La
selezione viene applicata prima della risposta initialize e copre quindi
i diagnostici localizzati emessi dalla sessione successiva.

Launch e Attach in modalità programma accettano le stesse opzioni di caricamento sorgente, inclusi program o
source, fileLabel, percorsi di importazione, definizioni, macro predefinite, overlay di sorgente,
percorsi di importazione implicita, policy di importazione circolare, accesso a livello di progetto, backend e
maxCallDepth. Attach è una forma di richiesta a livello di protocollo per una sessione host;
non esegue un collegamento a una VM a metà esecuzione.

Dopo un Attach riuscito, disconnect imposta per impostazione predefinita terminateDebuggee su false,
mentre una sessione avviata da Launch lo imposta su true. Gli host possono inviare un
valore esplicito di terminateDebuggee. Un valore false rilascia la sessione di debug
corrente senza chiedere all'host collegato di terminare; un valore true richiede
la terminazione dell'host. Per l'attach di dominio, `terminate` e una disconnessione che richiede
la terminazione sono accettati solo quando la risposta attach annuncia
`veroscriptCanTerminate: true`; altrimenti la richiesta fallisce e la connessione di debug
rimane attiva. La cancellazione accettata segue la policy dell'host.
Questa distinzione è importante per gli host TCP che continuano a servire client
secondo la loro policy MaxSessions.

## Debug di una Session esistente

`IVeroScriptLiveDebugDomain` è fornito e mantenuto in vita dall'host. `Info()` restituisce uno snapshot sincronizzato. Le richieste del thread di protocollo accodano lavoro VM ai safe-point di esecuzione; una connessione espone un contesto attivo (thread 1), quindi serializzare le chiamate sottoposte a debug. `Connect()` non deve emettere callback né avviare/ricaricare codice; una connessione fallita non trattiene alcun callback. `Activate()` completa la configurazione. `SetBreakpoints` sostituisce un sorgente in modo atomico e restituisce un risultato per richiesta in ordine con gli ID forniti; non emette eventi duplicati per quell'aggiornamento. `Disconnect()` rimuove i breakpoint della sessione, svuota i callback e rilascia una chiamata in pausa secondo la policy dell'host. La cancellazione rimane un'operazione separata dell'host.

Prima di scollegare un dominio live, l'adapter attende il ritorno delle chiamate pause/cancel inviate. Nuovi controlli falliscono mentre la connessione si chiude; i vecchi controlli non colpiscono mai la connessione successiva, anche quando riutilizza lo stesso oggetto dominio. Il dispatch dei controlli non deve attendere la disconnessione o lavoro accodato al thread che svuota tali chiamate. La disconnessione dell'host e lo svuotamento dei callback vengono eseguiti al di fuori del mutex di controllo dell'adapter. L'host continua a serializzare attach, resume, disconnect e l'accesso allo stato in pausa.

Tutti i callback del bridge e l'ispezione, la valutazione, la mutazione e la ripresa della VM in pausa appartengono al thread di controllo della Session. Un callback di arresto deve elaborare le richieste lì mentre è in pausa. Solo `RequestPause()` e lo shared `FExecutionControl::RequestCancel()` sono controlli cross-thread. Le viste prese in prestito di programma, binding, overlay di sorgente e nome di ingresso scadono al ritorno del callback. Copiare i metadati necessari; gli overlay di sorgente sono la configurazione corrente, non uno snapshot congelato del sorgente. Pubblicare separatamente le revisioni di sorgente e binding.

Vedere [Debug di una Session esistente](../../../../../Extensions/Language/Cpp/Resources/Docs/User/it-IT/session-debugging.md#debug-disconnect-lifetime).

<a id="prepared-host-protocol"></a>

## Debug di un programma preparato dall'host

Un endpoint può optare per un `FDapStdioRunOptions::Host.Mode` ristretto.
`LiveOnly` consente `attachMode: "domain"` esplicito. `PreparedLaunch` accetta
`launchMode: "prepared"` e `PreparedProgramAttach` accetta `attachMode: "program"`.
Per entrambe le richieste preparate, il client verifica la corrispondente capacità di initialize
(`veroscriptSupportsPreparedLaunch` o
`veroscriptSupportsPreparedProgramAttach`) e fornisce `ownerId`
e `programId` dell'host. L'host fissa gli ID nelle sue opzioni e nello snapshot
`Info()` del dominio. Essi identificano il programma selezionato all'interno dell'endpoint
autorizzato. Il lancio preparato attiva il punto di ingresso preparato dall'host. L'attach di programma
abilita il debug sul programma già selezionato.

Il bridge possiede il programma, il punto di ingresso e gli argomenti. L'endpoint ristretto
rifiuta sorgente, percorsi e configurazione di esecuzione del client. Disconnect imposta per impostazione predefinita
il rilascio del debugger e mantiene attivi l'endpoint host e il programma.

Gli host che guidano coroutine di Session possono inviare `EDapEventKind::Coroutine` tramite il
gestore eventi del dominio live. Mantenere stabile la stringa opaca `id` per ciascuna coroutine.
Gli adapter stdio e TCP lo inoltrano come `veroscriptCoroutine` con `threadId` e
`state` (`started`, `resumed`, `yielded`, `waiting`, `cancelled`, `completed` o
`failed`). Se l'host fornisce un percorso sorgente e coordinate, l'adapter applica
l'origine di riga e colonna del client alle coordinate UTF-16 in base uno.

Usare l'hook di esecuzione della Session per osservare attivazione e ripresa e usare il
risultato dell'operazione coroutine dell'host per determinare se si è parcheggiata o è terminata.
`EndExecution()` chiude una singola porzione di esecuzione. Una coroutine parcheggiata non ha frame
DAP in pausa e un evento terminale di coroutine lascia collegato il dominio live.

## Proprietà dell'implementazione

Vedere [Embedding C++ e sessione — Proprietà dell'implementazione](../../../../../Extensions/Language/Cpp/Resources/Docs/Developer/it-IT/session.md#session-debug-implementation).

## Ispezione della memoria

L'ispezione della memoria è trasportata da `FMemoryInspection` tramite le variabili del debugger. Un indirizzo di archiviazione consentito diventa stringa decimale `memoryReference`; `veroMemory` fornisce le stringhe decimali `objectId`, `objectAddress`, `dataAddress` e `byteLength` quando presenti. Preservare la precisione uint64 e l'omissione quando non disponibili. I figli dei metadati sono di sola lettura e non hanno alcun target scrivibile né indirizzo di archiviazione fabbricato. `variablesReference` rimane un handle DAP opaco, indipendente dall'identità dell'oggetto. Non annunciare capacità arbitrarie di lettura/scrittura della memoria.

## Elaborazione in compilazione e metadati sorgente

Gli host nativi passano `FCompileProcessingOptions` tramite `CompileProcessing` sulle opzioni di query, `FWorkspaceOptions`, `FLspStdioRunOptions`, `FDapStdioRunOptions` o `FDapLaunchArgs`. Il tooling installa i processori generali prima del caricamento dei moduli e condivide la preparazione del core con `AnnotationProcessing`. Usare la stessa configurazione per analisi, completamento, navigazione, indicizzazione e caricamento di debug. I registri devono essere congelati; ogni compilazione crea istanze di processore indipendenti. Processori e callback nativi non possono essere inviati nella configurazione JSON LSP/DAP; fornirli all'avvio del servizio.

Il lettore di dipendenze generale ha precedenza sul lettore di annotazioni legacy. Le cache ricontrollano le dipendenze effettivamente lette dai processori e non riutilizzano risultati di processori non memorizzabili in cache. Chiamare `SetOptions` dopo le modifiche alla configurazione. Gli intervalli di origine di proprietà del core mappano le modifiche su `ActiveSource` alle coordinate originali del modulo per navigazione, token semantici, diagnostici e debug. Le dichiarazioni generate mantengono identità sorgente separate di sola lettura. Hover e completamento usano la documentazione delle dichiarazioni del core e rispettano la sua policy di conservazione dei commenti. I tipi e i membri di reflection dei metadati sorgente annunciano firme corrispondenti al core.

## Estensioni di compilazione tramite script

`ScriptCompileExtensions` sulle stesse opzioni di query, workspace e avvio LSP/DAP trasporta le radici delle estensioni del core, la configurazione e la policy di esecuzione. La direttiva a livello sorgente `import compiler "extension.vs";` segue le regole del preambolo del core. Completamento, navigazione dei percorsi e collegamenti di documento riconoscono tale direttiva; la navigazione risolve il target senza eseguire i suoi processori.

Per modificare il sorgente di implementazione di un'estensione, fornire `GetScriptCompileServiceCatalog()` tramite `Bindings` della query oppure esportare quel catalogo in un file `bindingCatalogPaths` LSP. Questo catalogo fornisce tipi e firme `std::compiler` con callback segnaposto solo di compilazione. Non fornisce un servizio di esecuzione al codice runtime ordinario.

Gli snapshot semantici verificano l'esistenza e il contenuto delle risorse lette dai callback di script, incluse le risorse inizialmente mancanti. Anche le revisioni degli overlay e le modifiche al codice delle estensioni invalidano i risultati. Con un lettore di risorse personalizzato, i risultati semantici dello script vengono analizzati ex novo perché il lettore combinato codice/risorse del task di estensione chiuso non può essere trattenuto come callback riutilizzabile. Le risposte full/delta confrontano comunque il flusso di token pubblicato. Gli host devono chiamare `SetOptions` quando cambia la configurazione delle estensioni.

## Modifiche di protocollo e coordinate sorgente

La formattazione di intervallo e alla digitazione preserva i frammenti di commenti multiriga e stringhe raw. Formattare il letterale completo o il documento per regolare il codice circostante; formattare un frammento non deve reinterpretarne il contenuto come codice eseguibile.

LSP monitora i cataloghi di binding configurati insieme agli script quando il client supporta il monitoraggio dinamico dei file. Un evento su un catalogo forza un ricaricamento anche quando timestamp e dimensione sono invariati. Senza un evento, le modifiche a uno dei due stamp vengono rilevate prima delle query. I cataloghi non validi o non disponibili mantengono l'ultimo snapshot riuscito e ne segnalano lo stato. Le modifiche di configurazione sostituiscono i watcher di catalogo registrati.

I percorsi dei cataloghi LSP e DAP sono normalizzati e deduplicati usando le regole di identità dei moduli della piattaforma; gli alias di maiuscole/minuscole di Windows identificano lo stesso file. DAP valida un catalogo sostitutivo e la configurazione di lancio prima di sostituire i binding del programma caricato. Una richiesta rifiutata durante la validazione lascia intatti quel programma e i suoi indici di funzioni native.

Un ricaricamento di debug cancellato o con eccezione azzera bytecode, binding, snapshot sorgente e breakpoint precedenti prima di propagare l'eccezione. Un successivo caricamento riuscito può riutilizzare la sessione di debug. DAP trasforma queste eccezioni di caricamento in risposte di richiesta fallite e mantiene disponibile la connessione per un altro caricamento.

DAP espone il thread 1 e rifiuta le richieste per altri thread. `stackTrace` rispetta `startFrame` e `levels`, incluso zero per tutti i frame rimanenti, mentre `totalFrames` descrive lo stack completo. La paginazione preserva le identità dei frame in stato di pausa.

`FDebugStackFrame.Column` usa colonne fisiche in byte UTF-8. `FDapStackFrame.Column` usa colonne UTF-16 in base uno; l'adapter stdio applica la preferenza zero/uno del client. Le sessioni di debug caricate catturano le correzioni di colonna prima che i metadati sorgente vengano ridotti, inclusi i sorgenti importati e generati. Una modifica successiva su disco non cambia quelle coordinate. I domini live devono restituire colonne UTF-16 nei loro stack frame DAP.

## Ambienti di moduli risolti

Le opzioni di analisi, query, workspace e debug accettano `ModuleEnvironment`, lo stesso `FModuleEnvironment` immutabile usato dalla compilazione del core. `FLspStdioRunOptions` e `FDapStdioRunOptions` lo espongono agli host di embedding. Pubblicare un ambiente completo e mantenere i suoi binding compatibili con qualsiasi catalogo live esplicito; cataloghi in conflitto producono diagnostici. Un nuovo ambiente di workspace invalida i suoi indici. Le dipendenze di risorse osservate dai processori vengono ricontrollate anche senza una modifica al documento.

Il resolver del core fornisce importazioni mappate, overlay, proprietà del sorgente, visibilità delle dipendenze, configurazione di elaborazione e risorse. Il completamento e la navigazione delle importazioni usano tale resolver. I candidati host rispettano le origini dei binding e i tipi nativi esposti dalle firme pubbliche visibili. Il fallback finale del completamento non enumera il catalogo host quando il parsing non riesce a ripristinare il suo ambito. I metadati di query standard provengono dal catalogo della libreria standard del core, incluso `std::i18n`; le proprietà native con solo getter mantengono la classificazione semantica `property` e `readonly`.

Quando viene fornito un ambiente, LSP annuncia `capabilities.experimental.veroscriptModuleEnvironment` con fingerprint di compilazione/esecuzione e `moduleSourceMethod: "veroscript/moduleSource"`. Una richiesta con `{ "uri": "veroscript-module:/..." }` restituisce `uri`, `languageId`, `text`, `readOnly` e il fingerprint di compilazione dello snapshot accessibile, oppure `null` per un modulo non disponibile o non autorizzato. Le risposte sorgente rimangono entro il budget di frame del protocollo. I client che supportano questi moduli in memoria devono fornire un provider di contenuto documento per lo schema URI e chiamare il metodo annunciato; la navigazione dei file ordinari continua a usare URI di file.

La navigazione legittima delle riesportazioni rende leggibile anche il target transitivo restituito senza esporre ogni modulo transitivo. I documenti `veroscript-module:` sono di sola lettura; la rinomina non restituisce modifiche che li alterano.

Le sessioni di debug conservano l'ambiente per l'esecuzione e ne validano le dipendenze esterne. `TryGetSource` e DAP `sourceReference` forniscono sorgenti congelati per buffer principale inline, moduli in memoria o codice generato. Un buffer principale inline viene catturato anche con un'etichetta di file fisica, così un file su disco mancante o obsoleto non sostituisce il testo compilato. Un overlay di sorgente restituisce la versione effettivamente compilata, mentre il testo di modulo invariato viene preso in prestito dall'ambiente immutabile. Reload/clear invalida i vecchi riferimenti sorgente. Gli host di dominio live esistenti continuano a fornire sorgenti tramite il proprio callback sorgente del dominio.

Gli overlay di sorgente seguono la regola last-wins del loader per un'identità di percorso. I buffer dell'editor sovrascrivono coerentemente gli snapshot sorgente dell'ambiente in riferimenti, rinomina, documentazione e mappatura sorgente dei diagnostici; percorsi di overlay ripetuti non vengono indicizzati come documenti diversi.

I controlli di accesso ai membri conservano le identità di tipo qualificate: nomi foglia uguali in namespace diversi non concedono accesso private, protected o friend. Una grafia breve deve identificare la stessa dichiarazione non ambigua e una dichiarazione globale ha precedenza sugli omonimi in namespace. Anche le grafie esplicite di ricevitore globale come `::Same` si risolvono su tale dichiarazione globale.

L'organizzazione delle importazioni rimuove solo le dichiarazioni globali di importazione duplicate complete in un singolo blocco ininterrotto, confermate tramite la preelaborazione del modulo con la configurazione e i buffer correnti del workspace. Le righe riscritte da macro sorgente, host o pubbliche importate e i rami inattivi vengono preservati. Le righe che non possono essere confermate, ad esempio dopo una dipendenza irrisolta, vengono conservate. Direttive, commenti, altre dichiarazioni e confini di ambito terminano un blocco. Contenuti dei letterali e istruzioni aggiuntive vengono preservati; righe fisiche continuate o errori lessicali fanno rinunciare alle modifiche l'organizzatore. L'azione elimina solo le righe duplicate e preserva i caratteri di fine riga originali.

<!-- docs-navigation -->

---

[Documentazione sviluppatore](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/it-IT/index.md)

Lingua: [en-US](../en-US/workspace-and-debug.md) · [de-DE](../de-DE/workspace-and-debug.md) · [es-ES](../es-ES/workspace-and-debug.md) · [fr-FR](../fr-FR/workspace-and-debug.md) · [it-IT](workspace-and-debug.md) · [ja-JP](../ja-JP/workspace-and-debug.md) · [ko-KR](../ko-KR/workspace-and-debug.md) · [pt-BR](../pt-BR/workspace-and-debug.md) · [ru-RU](../ru-RU/workspace-and-debug.md) · [zh-CN](../zh-CN/workspace-and-debug.md) · [zh-TW](../zh-TW/workspace-and-debug.md)
