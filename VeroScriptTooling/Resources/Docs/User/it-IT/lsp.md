# VeroScript Language Server

`veroscript-lsp` è il language server di VeroScript. Comunica tramite
standard input e standard output usando messaggi JSON-RPC con framing `Content-Length`.
Un editor o un altro client LSP deve avviare l'eseguibile del language server
dalla stessa distribuzione di VeroScript usata dal progetto.

Il server utilizza direttamente il compilatore e il motore di tooling. Condivide quindi
le regole del linguaggio, le importazioni, lo stato del preprocessore, i metadati di binding host e il
catalogo diagnostico con lo strumento a riga di comando. Un editor deve passare le stesse
impostazioni di progetto a entrambi i processi invece di implementare un secondo parser.

Hover restituisce Markdown strutturato: un'intestazione del simbolo, firme VeroScript in blocchi di codice
con gli overload su righe separate, documentazione e posizione della definizione. I riepiloghi hover
nativi di Tooling e CLI rimangono in testo normale.

## Ciclo di vita e trasporto

L'ordine normale delle richieste è:

1. inviare `initialize`;
2. attendere la risposta e inviare `initialized`;
3. inviare i messaggi relativi a documenti, workspace e funzionalità di linguaggio;
4. inviare `shutdown` e attendere la relativa risposta; e
5. inviare la notifica `exit`.

La notifica `exit` cancella l'analisi semantica in coda e attiva, così l'arresto del processo non attende la scadenza del budget di analisi.

Il server accetta messaggi JSON-RPC dal canale mentre una richiesta è in esecuzione.
Il worker di protocollo applica gli aggiornamenti dei documenti in ordine di ricezione. Un client può inviare `$/cancelRequest`
per una richiesta in sospeso. Una richiesta cancellata restituisce il codice di errore JSON-RPC `-32800`.
Le scansioni dei simboli su workspace chiuso verificano la cancellazione in modo cooperativo durante l'enumerazione dei
file e tra le singole analisi dei file. Le richieste hanno inoltre una scadenza limitata lato server,
così una query obsoleta dell'editor non può mantenere attiva indefinitamente una grande scansione del workspace.
La coda di ingresso è limitata e applica backpressure invece di
crescere senza limite.

Se il client annuncia la registrazione dinamica per `workspace/didChangeWatchedFiles`,
il server invia `client/registerCapability` dopo `initialized` e richiede
watcher per `**/*.vs` e `**/*.[vV][sS][lL][iI][bB]`. I client senza supporto alla registrazione dinamica
possono configurare autonomamente tali pattern e inviare esplicitamente notifiche
`workspace/didChangeWatchedFiles`.

`Content-Length` è misurato in byte UTF-8. Intestazioni e corpo sono separati
da una riga CRLF vuota. Gli errori di protocollo o il JSON malformato vengono segnalati sullo
stream di errore del processo. Un `exit` inviato senza un `shutdown` riuscito produce un
risultato del processo diverso da zero.

Gli URI di file seguono le regole standard LSP per gli URI di file. Un URI UNC come
`file://server/share/module.vs` rimane un percorso di rete e compie il round-trip senza
perdere i componenti host o share.

## Analisi semantica e budget delle richieste

Gli aggiornamenti dei documenti vengono applicati in ordine di ricezione. L'analisi dei token semantici viene eseguita su un worker separato con snapshot di documenti e binding di proprietà, consentendo a hover e completamento di rispondere mentre la colorazione è in corso. Gli snapshot parsati validi e i flussi completi di token vengono riutilizzati per i documenti invariati. Le modifiche ai documenti o alle dipendenze invalidano i risultati interessati; modifiche alle impostazioni di analisi, ai file monitorati e ai binding attivano la rianalisi. Modificare solo i budget delle richieste, il tracciamento o i limiti di risultato conserva gli snapshot semantici esistenti; i limiti di rilevamento del workspace aggiornano la ricerca simboli senza azzerare i programmi parsati. Prima di riutilizzare un risultato in cache, le dipendenze su disco vengono verificate sia tramite metadati del file sia tramite digest del contenuto, in modo che riscrivere una dipendenza su disco non aperta con la stessa dimensione e ora di modifica invalidi comunque i risultati interessati di `definition`, `references` e `rename`. Un'analisi superata restituisce `-32801` e non può pubblicare token obsoleti.

<a id="installed-gui-diagnostics"></a>

Per i progetti con analisi GUI installata abilitata, i diagnostici dei documenti vengono eseguiti in background. Una volta validata una preparazione, il server può riutilizzarla quando si passa tra documenti usati di recente per rispondere a token semantici, vai alla definizione, hover, completamento e signature help. Le modifiche al documento, ai suoi input o all'ambiente dei pacchetti possono invalidare la preparazione e attivare una nuova analisi.

Nei progetti di grandi dimensioni, l'analisi a freddo o modifiche pesanti possono comunque superare il budget predefinito dei token semantici; se una richiesta di evidenziazione semantica scade (`-32001`), riprovare una volta completata l'analisi in background per la versione corrente del documento. Le richieste sulla stessa versione condividono snapshot semantici esatti con rigoroso isolamento di generazione, così il lavoro cancellato o superato non può far trapelare risultati obsoleti (`TOOL-01`). Le richieste di rinomina (`textDocument/rename`) validano i binding semantici post-rinomina, rifiutano le rinomine in conflitto e preservano gli archi di override dei metodi virtuali in modo che la rinomina non interrompa mai un override esistente né introduca accidentalmente un nuovo dispatch di override (`TOOL-03`). Le modifiche del workspace usano `documentChanges` versionati e richieste `codeAction/resolve` obsolete o target modificati su disco vengono rifiutati in sicurezza. La quota `maxWorkspaceFiles` conta solo i file chiusi su disco e non penalizza i buffer aperti nell'editor.

Chiudere e riaprire lo stesso URI avvia un nuovo ciclo di vita del documento: i vecchi ID risultato dei token semantici vengono scartati anche se il numero di versione riparte. Una richiesta delta con un vecchio ID riceve dati completi dei token; usare il nuovo `resultId` restituito per le richieste successive.

I budget iniziano quando il worker di protocollo esegue il dispatch di una richiesta. Il tempo in coda dell'analisi semantica conta nel relativo budget; il tempo trascorso nella coda di ingresso no. Il lavoro cancellato restituisce `-32800`, il lavoro scaduto restituisce `-32001`. Le richieste scadute in coda vengono rilasciate senza attendere un'analisi attiva. Per compatibilità, impostare solo `lspRequestTimeoutMs` imposta anche il budget di analisi; impostare esplicitamente `lspAnalysisTimeoutMs` per separarli. Il tracciamento segnala i tempi di `lex`, `preprocess`, `parse`, risoluzione delle importazioni (`imports`), simboli, query, codifica e coda di analisi. `load` include le sue fasi annidate di parsing/preprocessing/importazione; i tempi non devono essere sommati come costi esclusivi.

I timeout del client devono tenere conto anche dell'attesa nella coda di protocollo e del lavoro di aggiornamento documenti/diagnostici. Questi budget cooperativi di analisi non garantiscono un tempo massimo di risposta end-to-end.

## Inizializzazione e configurazione

`initialize.locale` è una preferenza linguistica BCP 47 per i diagnostici e altro
testo visualizzato prodotto dal tooling. Impostarla prima di aprire i documenti. Il language
server applica l'oggetto `veroscript` in `initializationOptions` e accetta
lo stesso oggetto in `workspace/didChangeConfiguration.settings`:

```json
{
	"locale": "en-US",
	"initializationOptions": {
		"veroscript": {
			"importPaths": ["src", "shared"],
			"stdlibPath": "stdlib",
			"defines": ["FEATURE_SCORE=1"],
			"implicitImportPaths": [],
			"allowCircularImports": true,
			"allowProjectWideAccess": false,
			"lspTraceAnalysis": false,
			"maxCompletionItems": 512,
			"maxWorkspaceSymbolResults": 2000,
			"maxReferenceResults": 5000,
			"maxWorkspaceFiles": 10000,
			"maxWorkspaceFileBytes": 2097152,
			"bindingCatalogPaths": ["bindings/core.json", "bindings/game.json"],
			"predefinedMacros": [
				{
					"name": "FEATURE",
					"parameters": ["value"],
					"variadic": false,
					"body": "value",
					"sourceName": "host"
				}
			]
		}
	}
}
```

| Impostazione | Tipo | Significato |
| --- | --- | --- |
| `importPaths` | array di stringhe | Radici aggiuntive di ricerca dei moduli. |
| `stdlibPath` | stringa | Radice di ricerca della libreria standard. Un valore vuoto azzera la radice personalizzata. |
| `defines` | array di stringhe | Definizioni del preprocessore di tipo oggetto, come `FEATURE_SCORE=1`. |
| `implicitImportPaths` | array di stringhe | File resi disponibili a ogni sorgente analizzato, soggetti alle normali regole di visibilità. |
| `allowCircularImports` | booleano | Indica se sono accettate dipendenze cicliche tra moduli. |
| `allowProjectWideAccess` | booleano | Indica se le dichiarazioni non esportate possono essere condivise a livello di progetto. |
| `lspRequestTimeoutMs` | intero | Scadenza delle richieste interattive in millisecondi (50–30000), predefinito 2000. |
| `lspAnalysisTimeoutMs` | intero | Budget semantico full/delta in millisecondi (50–30000), predefinito 5000. Se uno dei due timeout è impostato esplicitamente, anche i diagnostici in background per i progetti che usano pacchetti installati utilizzano il budget di analisi effettivo. Senza alcun override, un nuovo server usa un budget diagnostico separato di 60000 ms. |
| `lspTraceAnalysis` | booleano | Emette i tempi di analisi tramite `window/logMessage`, predefinito false. |
| `maxCompletionItems` | intero | Numero massimo di voci di completamento restituite in un elenco (32–5000); un elenco troncato è marcato come incompleto. |
| `maxWorkspaceSymbolResults` | intero | Numero massimo di simboli restituiti da una richiesta `workspace/symbol` (64–20000). |
| `maxReferenceResults` | intero | Numero massimo di posizioni restituite da una richiesta references (64–50000). |
| `maxWorkspaceFiles` | intero | Numero massimo di file `.vs` chiusi indicizzati sotto le radici del workspace LSP (1–100000). |
| `maxWorkspaceFileBytes` | intero | Limite di dimensione per singolo file per l'indicizzazione del workspace chiuso (1024–67108864 byte). |
| `bindingCatalogPaths` | array di stringhe | File ordinati di catalogo di binding host. I cataloghi vengono uniti e le definizioni duplicate vengono rifiutate. |
| `predefinedMacros` | array di oggetti | Macro funzione in stile host con `name`, `parameters`, `variadic`, `body` e `sourceName` opzionale. |

I percorsi e le definizioni delle macro devono corrispondere all'invocazione CLI usata per lo stesso
progetto. `bindingCatalogPaths` viene verificato all'avvio del server e nuovamente quando
i file cambiano. Un catalogo modificato viene ricaricato e tutti i documenti aperti vengono
rianalizzati; un catalogo non registra callback di runtime da solo.

La risposta `initialize` contiene anche `serverInfo` con nome del server,
versione del prodotto generata, piattaforma host e capacità JIT. Questi campi
descrivono la distribuzione in esecuzione; i client possono visualizzarli, ma non devono
codificare rigidamente una versione particolare né dedurre la semantica del linguaggio dal valore
della piattaforma o JIT.

## Capacità annunciate

Il server annuncia le seguenti capacità LSP:

| Capacità | Contratto |
| --- | --- |
| Sincronizzazione testo | Notifiche open/close, modifiche incrementali e notifiche di salvataggio con testo. |
| Completamento | Caratteri trigger `.`, `:` e `@`; le voci di completamento includono la documentazione risolta quando disponibile. Resolve la preserva e promuove `detail` in Markdown solo quando la documentazione è assente. |
| Hover | Dettaglio risolto del simbolo e documentazione contigua del sorgente o dell'host. I tag sorgente `@param` e `@return(s)` usano etichette localizzate. |
| Definition e declaration | Le richieste definition e declaration si risolvono sulle posizioni delle dichiarazioni VeroScript. |
| Type definition | Naviga alla dichiarazione corrispondente di classe, struct, interfaccia, enum o alias di tipo, con ripristino per buffer incompleti. |
| Implementation | Trova tipi derivati concreti e override corrispondenti di interfacce/membri virtuali; non associa implementation a definition. |
| Document symbols | Simboli annidati, inclusi namespace utente e standard. |
| Selection ranges | Intervalli padre di token, riga e intero documento. |
| Document links | Risolve i target tra virgolette di `import` e `#include` tramite percorsi di ricerca moduli e documenti aperti. |
| Folding ranges | Intervalli di ripiegamento lexer-safe per blocchi, commenti contigui e gruppi di importazioni. |
| Semantic tokens | Token completi e aggiornamenti delta completi; le richieste di intervallo non sono annunciate. |
| Signature help | Caratteri trigger `(` e `,`. |
| References e highlights | Riferimenti nel workspace più evidenziazioni nel documento consapevoli di lettura/scrittura. |
| Rename | `prepareRename` è supportato prima di `rename`. |
| Formatting | Formattazione dell'intero documento, formattazione di intervallo espansa a righe e formattazione locale alla digitazione dopo `;`, `}` o nuova riga. |
| Code actions | `source.formatDocument`, rimozione sicura delle importazioni duplicate `source.organizeImports` e `refactor.rewrite` per implementazioni di metodi generate; `codeAction/resolve` è supportato. |
| Workspace symbols | Ricerca senza distinzione tra maiuscole e minuscole su buffer aperti, radici del workspace configurate e simboli host/soft disponibili. |

## Superficie dei metodi di protocollo

Il server accetta questi messaggi di ciclo di vita e sincronizzazione:

- `initialize`, `initialized`, `shutdown` ed `exit`;
- `textDocument/didOpen`, `textDocument/didChange`, `textDocument/didSave` e
  `textDocument/didClose`;
- `workspace/didChangeConfiguration`, `workspace/didChangeWorkspaceFolders`
  e `workspace/didChangeWatchedFiles`; e
- `$/cancelRequest` per cancellare una richiesta in sospeso.

I metodi di richiesta delle funzionalità sono:

- `textDocument/completion` e `completionItem/resolve`;
- `textDocument/hover`, `textDocument/definition`,
  `textDocument/declaration`, `textDocument/typeDefinition` e
  `textDocument/implementation`;
- `textDocument/prepareTypeHierarchy`, `typeHierarchy/supertypes` e
  `typeHierarchy/subtypes`;
- `textDocument/documentSymbol`, `textDocument/selectionRange`,
  `textDocument/documentLink` e `textDocument/foldingRange`;
- `textDocument/semanticTokens/full` e
  `textDocument/semanticTokens/full/delta`;
- `textDocument/signatureHelp`, `textDocument/references` e
  `textDocument/documentHighlight`;
- `textDocument/prepareRename` e `textDocument/rename`;
- `textDocument/formatting`, `textDocument/rangeFormatting`,
  `textDocument/onTypeFormatting`, `textDocument/codeAction` e
  `codeAction/resolve`; e
- `workspace/symbol` e `workspaceSymbol/resolve`.

## Sincronizzazione dei documenti

Il server utilizza la sincronizzazione incrementale LSP (`textDocumentSync.change = 2`).
Ogni modifica viene applicata all'overlay in memoria corrente nell'ordine inviato dal
client. Il server accetta sia modifiche dell'intero testo sia modifiche con intervallo. Le posizioni di riga
e carattere LSP sono in base zero e usano unità di codice UTF-16.

Le versioni dei documenti sono monotone all'interno di ogni ciclo di vita di apertura di un URI. Un `didChange` la cui versione non è
più recente dell'ultima versione accettata viene ignorato, impedendo che messaggi ritardati dell'editor
sostituiscano testo più recente. `didSave` può includere il testo completo e
aggiorna l'overlay prima della pubblicazione dei diagnostici. `didClose` rimuove
l'overlay e azzera i diagnostici pubblicati in precedenza per quell'URI.

I buffer aperti sovrascrivono i file su disco durante la risoluzione delle importazioni. Ciò significa che un
modulo importato può essere analizzato in base al suo contenuto attuale nell'editor anche prima
che venga salvato.

`initialize.workspaceFolders` (o `rootUri`) stabilisce radici esplicite di indicizzazione per
i file chiusi. `workspace/didChangeConfiguration` applica le nuove impostazioni del workspace
e rianalizza i documenti aperti. `workspace/didChangeWorkspaceFolders`
aggiunge e rimuove tali radici prima di rianalizzare i documenti aperti. Una notifica
`workspace/didChangeWatchedFiles` invalida l'indice dei simboli del workspace
e rianalizza i documenti aperti affinché le modifiche su disco diventino visibili.

## Diagnostici e funzionalità di linguaggio

Dopo `didOpen`, un `didChange` accettato, `didSave` o una modifica alla configurazione del
workspace, il server pubblica `textDocument/publishDiagnostics`. I diagnostici sono
raggruppati per file sorgente, inclusi i file importati segnalati dall'analizzatore. Quando
un file torna pulito, il server pubblica un array di diagnostici vuoto affinché i marcatori obsoleti
dell'editor scompaiano. Ogni diagnostico include la sua gravità LSP, il messaggio,
il codice stabile quando disponibile e `source: "veroscript"`.

I risultati delle query seguono il modello del linguaggio anziché le maiuscole/minuscole dell'identificatore:

- Il completamento raggruppa gli overload chiamabili con lo stesso nome visibile in una sola voce
  ed elenca ciascuna firma orientata al sorgente su una riga di dettaglio separata. In un contesto
  di chiamata, un chiamabile in overload usa uno stop di argomento vuoto, come
  `Select(${0})`, invece di indovinare quali parametri di overload inserire.
  Un chiamabile non in overload può includere uno snippet LSP come
  `Helper(${1:count}, ${2:name})`; i completamenti di tipi generici possono includere snippet
  come `HostPair<${1}, ${2}>`. Se `<`
  segue l'intervallo di sostituzione, con eventuali spazi o tabulazioni, il server omette
  lo snippet generico e inserisce solo il nome del tipo, evitando un secondo `<`.
  Il completamento di un chiamabile omette il proprio snippet quando una `(` di apertura segue già
  il target, evitando di duplicare la sintassi di chiamata.
  Il testo snippet viene inviato solo quando il client annuncia
  `textDocument.completion.completionItem.snippetSupport`; altrimenti l'inserimento
  esegue il fallback a testo normale. Con supporto snippet, le funzioni host variadiche di formattazione
  usano uno stop di argomento vuoto nei contesti di chiamata, ad esempio
  `print(${0})`, anziché segnaposto derivati dal dettaglio combinato degli overload.
  Senza supporto snippet, viene inserito solo il nome della funzione. I cataloghi host
  e i soft builtin partecipano al completamento.
- In una posizione valida vuota o di prefisso identificatore nel corpo di una classe o struct,
  il completamento può generare dichiarazioni per membri virtuali ereditati accessibili
  non final che non sono già stati implementati, più
  i metodi di interfaccia idonei, inclusi requisiti non implementati e
  valori predefiniti virtuali sovrascrivibili. Le firme generiche vengono
  specializzate per il tipo derivato. Accettare un candidato inserisce uno scheletro di metodo
  con un corpo modificabile `throw 0;`; le implementazioni pure di interfaccia non
  aggiungono `override`. In una posizione vuota del cursore, gli stessi candidati sono
  disponibili come code action `refactor.rewrite`. I client senza supporto snippet
  ricevono testo di metodo semplice.
- Un completamento da un namespace qualificato mantiene il proprio nome foglia in `label` e
  usa uno snippet chiamabile o di tipo generico disponibile in `insertText` (e
  `textEdit.newText` quando presente) se il client ne annuncia il supporto;
  altrimenti inserisce il nome foglia come testo normale. Il suo contenitore si trova nel campo
  standard `labelDetails.description`. I metadati opzionali `$valencePresentation`
  forniscono a Valence testo renderizzato di etichetta/dichiarazione e intervalli semantici UTF-16;
  altri client LSP possono ignorarli. Non modificano mai filtro,
  ordinamento o testo inserito.
- Il completamento dei segmenti di namespace mantiene la foglia in `label` e `filterText`. In
  un sito di espressione o istruzione, accettare un namespace inserisce `::` a meno che un
  separatore non segua già l'intervallo di sostituzione; i target `using namespace`
  inseriscono solo la foglia.
- Il completamento ordina la qualità della corrispondenza testuale prima della priorità contestuale: esatta,
  esatta senza distinzione tra maiuscole e minuscole, prefisso, confine di parola/camel-case, contenuta, poi
  corrispondenze di sottosequenza. Il campo `sortText` trasporta quell'ordine completo. La prima
  voce viene contrassegnata `preselect` solo quando il suo livello esatto, esatto case-insensitive o
  di prefisso è strettamente migliore di ogni altra voce restituita.
- Le parole primitive e contenitore sono tipi built-in. Una grafia primitiva rimane
  `keyword` in completamento, hover e token semantici; una grafia contenitore
  è `type`/alias di tipo. Entrambe forniscono dettaglio hover localizzato, non hanno definizione
  nel sorgente e non possono essere rinominate.
- `completionItem/resolve` conserva la voce di completamento originale e preserva la
  documentazione fornita. Se la documentazione è assente ma `detail` è presente,
  resolve espone `detail` come documentazione Markdown.
- Hover legge i commenti contigui prima delle dichiarazioni nel sorgente. Le voci di completamento
  per macro del preprocessore definite nel sorgente possono trasportare il commento precedente;
  la documentazione di completamento host proviene dai metadati di binding. Hover formatta i
  tag sorgente `@param`, `@return` e `@returns` con etichette localizzate.
- Hover, definition, type definition, references, rename e token semantici
  trattano ogni segmento di namespace confermato come un namespace. Ciò include i namespace
  utente annidati e l'albero riservato `std::`. L'input incompleto è gestito come
  stato dell'editor; hover può usare l'ultimo snapshot strutturalmente utilizzabile quando il
  token corrente è invariato.
- `textDocument/declaration` è compatibile con la ricerca di definizione perché
  VeroScript non ha un target di dichiarazione anticipata separato in questo protocollo.
- `textDocument/implementation` restituisce tipi derivati e override corrispondenti di interfacce o
  membri virtuali; sono idonei solo i membri virtual, override o abstract non final
  con firme di parametri e const corrispondenti. Le corrispondenze ambigue per nome di tipo
  sono omesse e la richiesta non si maschera da ricerca di definizione.
- `textDocument/prepareRename` valida il simbolo e ne restituisce l'intervallo esatto
  e il segnaposto. I namespace utente possono essere rinominati insieme ai loro usi
  qualificati. I namespace della libreria standard sono di sola lettura e restituiscono un errore di rinomina.
- La ricerca di type-definition preferisce la navigazione semantica e può recuperare una
  dichiarazione di tipo corrispondente da un outline tollerante al parsing o da un'intestazione di dichiarazione incompleta.
- Gli intervalli di selezione si annidano dal token sotto il cursore alla sua riga e poi
  all'intero documento.
- I collegamenti di documento riconoscono percorsi di modulo tra virgolette dopo `import` o `#include`
  (incluso un prefisso `export` opzionale). Usano il resolver di moduli del core,
  inclusa la directory corrente, i percorsi di ricerca configurati, le radici della libreria standard
  e i documenti aperti non salvati. I target non risolti mantengono un collegamento locale.
- Il delta dei token semantici restituisce un payload dati completo quando il risultato
  precedente è sconosciuto o obsoleto. Quando l'identificatore di risultato corrisponde, restituisce
  la modifica contigua minima del flusso di interi (o una lista di modifiche vuota) e un
  nuovo identificatore di risultato.
- La legenda completa dei token semantici è `namespace`, `type`, `class`, `enum`,
  `interface`, `struct`, `variable`, `property`, `enumMember`, `function`,
  `method`, `macro`, `keyword`, `decorator`, `decoratorArgument`, `constant`,
  `label`, `string`, `number`, `comment` e `preprocessor`. Una baseline lessicale
  classifica inoltre parole del linguaggio/di tipo, intestazioni di direttive e nomi di
  macro. Copre ogni riga fisica valida senza sovrapporre intervalli LSP e
  rimane disponibile mentre l'analisi delle dichiarazioni si ripristina da input incompleto.
- Il completamento e la navigazione dei membri seguono le regole rigorose di `.` / `::`: `obj.` propone membri di istanza e membri statici accessibili tramite istanza; `Type::` propone membri statici, tipi annidati, valori enum e metodi qualificati idonei; `obj.Ancestor::` propone metodi di istanza di antenati direttamente chiamabili; e `Super::` propone campi e metodi accessibili della base immediata. Completamento, hover, signature help, outline, definition, references e rename riconoscono anche dichiarazioni `concept`, abbreviazioni `template<Concept T>`, clausole finali `requires (...)` e firme di riferimento `const` a due livelli (`T&`, `T const&`, `const T&`, `const T const&`).
- La formattazione di intervallo espande in sicurezza una selezione a righe fisiche complete e
  preserva il rientro del blocco contenitore. La formattazione preserva letteralmente la spaziatura dei token per gli argomenti di macro che partecipano alla stringificazione `#` (`TOOL-02`). La formattazione dell'intero documento, di intervallo e alla digitazione
  rispetta `insertSpaces`: `insertSpaces=false` emette una tabulazione per livello;
  altrimenti `tabSize` imposta gli spazi per livello, con limite a 16 e valore predefinito
  quattro quando assente o non valido. La formattazione alla digitazione applica la stessa modifica
  locale sicura per riga dopo `;`, `}` o nuova riga.
- Una richiesta di code-action restituisce `source.formatDocument` a meno che `context.only`
  non lo escluda. Restituisce inoltre `source.organizeImports` solo quando righe di importazione
  duplicate esatte possono essere identificate e rimosse in sicurezza; tale azione
  rimuove solo quei duplicati.
- In una posizione vuota del cursore nel corpo di una classe o struct, una richiesta di code-action
  può restituire anche azioni `refactor.rewrite` per le stesse implementazioni di metodi
  generate offerte dal completamento. `context.only` può filtrare queste
  azioni tramite `refactor` o `refactor.rewrite`.
- Le query di workspace-symbol non distinguono tra maiuscole e minuscole e si dividono sugli spazi bianchi. Confrontano
  nomi di simboli, nomi qualificati, contenitori, dettagli ed etichette di file; sono accettati sia `::`
  sia il separatore legacy `.`. Le corrispondenze esatte e di prefisso precedono le
  corrispondenze fuzzy di sottosequenza. Ogni voce trasporta un `data.veroscriptSymbolId` stabile;
  `workspaceSymbol/resolve` aggiorna i suoi campi detail e container e preserva
  la voce originale quando l'ID è sconosciuto.
- I simboli di documento e i simboli del workspace espongono i contenitori namespace. La stessa
  identità di dichiarazione viene restituita una sola volta anche se osservata tramite più
  percorsi importati. Le voci del catalogo host senza file sorgente usano
  l'URI `veroscript:host-bindings` e un intervallo nullo.

Quando una richiesta non ha risultati applicabili, il server restituisce il risultato LSP null o
vuoto appropriato a quel metodo. I metodi non supportati restituiscono JSON-RPC
`-32601`; i parametri malformati restituiscono `-32602` laddove il metodo richiede un
documento o una posizione specifica.

## Localizzazione

Il server utilizza la stessa policy di localizzazione della CLI e del runtime. La
lingua in `initialize.locale` modifica la presentazione dei diagnostici e del tooling,
non la semantica dello script o la risoluzione dei simboli. Gli ID/codici dei messaggi rimangono il confine
di integrazione stabile; i client non devono ramificare sul testo tradotto dei messaggi.
File o chiavi tradotti mancanti eseguono il fallback al catalogo `en-US`.

## Riferimenti correlati

- [Modulo Tooling](index.md) per la superficie C++ di query e workspace.
- [Riferimento CLI](../../../../../VeroScriptCli/Resources/Docs/User/it-IT/index.md) per opzioni di compilazione,
  argomenti dello script e comandi dei pacchetti.
- [Binding host e cataloghi di binding](../../../../../Extensions/Language/Cpp/Resources/Docs/User/it-IT/bindings.md) per campi dei cataloghi,
  validazione e registrazione a runtime.
- [Debug](debugging.md) per il trasporto DAP separato.

## Sorgenti di moduli forniti dall'host

Il language server Runtime standalone usa i pacchetti installati per ogni file aperto. Cerca il progetto più vicino all'interno della cartella del workspace contenitore. Se il file appartiene a più cartelle, usa la cartella più specifica. I file esterni al workspace, inclusi i file aperti con un elenco vuoto di cartelle workspace, avviano la ricerca dalla propria directory. Quando nessun progetto è selezionato, il server può usare l'ambiente del componente Runtime o SDK corrente.

Per un progetto al di sopra del confine del workspace, impostare `initializationOptions.veroscript.packageEnvironmentPath` sulla sua directory. I percorsi relativi partono dalla directory di avvio del server. Impostare `packageComponentRoot` su `true` per selezionare invece un componente Runtime o SDK verificato. Un host che fornisce un ambiente di moduli risolto tramite l'API Tooling mantiene tale ambiente per la propria connessione.

L'analisi dei pacchetti usa i moduli pubblici installati e i cataloghi di binding e rilegge l'ambiente dopo modifiche allo stato dei pacchetti. Eseguire esplicitamente il gestore pacchetti per installare dipendenze o ripristinare una transazione in sospeso. Il server registra il progetto interessato e il codice diagnostico del gestore pacchetti quando il suo ambiente non può essere utilizzato.

I sorgenti su disco usano URI di file. I client che supportano sorgenti di moduli dinamici impostano `capabilities.experimental.veroscriptModuleEnvironment.dynamicModuleSources` su `true` all'inizializzazione. Se il server annuncia la stessa capacità, passare l'intero URI `veroscript-module:` restituito nel campo `uri` di una richiesta `veroscript/moduleSource`. L'URI identifica il progetto, la generazione installata e lo snapshot di compilazione. La risposta fornisce testo di sola lettura e ripete l'identità corrispondente. Se lo snapshot è scaduto, il server restituisce `-32801` così il client può chiedere all'utente di navigare nuovamente. Gli ambienti fissi forniti dall'host continuano ad annunciare il proprio fingerprint di inizializzazione e restituiscono `null` per sorgenti non disponibili.

Per una dichiarazione di tipo ordinaria in una libreria compilata, il server può aprire il testo preelaborato conservato in una vista di sola lettura. La risposta `veroscript/moduleSource` per questa vista include `sourceView: "preprocessed"`. Il server omette le posizioni quando non può verificare il testo sorgente o le coordinate corrispondenti.

<a id="rename-line-endings"></a>

## Fine riga per la rinomina

Sia `textDocument/prepareRename` sia `textDocument/rename` rifiutano un CR isolato. Se un documento interessato dalla rinomina ne contiene uno, il server non restituisce modifiche. Convertire i documenti interessati in LF o CRLF e riprovare.

<!-- docs-navigation -->

---

[Documentazione utente](index.md) · [VeroScript](../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../en-US/lsp.md) · [de-DE](../de-DE/lsp.md) · [es-ES](../es-ES/lsp.md) · [fr-FR](../fr-FR/lsp.md) · [it-IT](lsp.md) · [ja-JP](../ja-JP/lsp.md) · [ko-KR](../ko-KR/lsp.md) · [pt-BR](../pt-BR/lsp.md) · [ru-RU](../ru-RU/lsp.md) · [zh-CN](../zh-CN/lsp.md) · [zh-TW](../zh-TW/lsp.md)
