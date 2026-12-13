# C# AOT

`veroscript aot --target=csharp` converte un programma VeroScript verificato in
fase di compilazione in codice sorgente C#. L'applicazione generata può essere
compilata normalmente o pubblicata con .NET NativeAOT. Non carica
`VeroScriptInterop` a runtime ed è separata dall'SDK gestito di embedding
`VeroScriptCSharp`.

## Confine di runtime

Il progetto generato ha come target .NET 8 o .NET 9. L'host fornisce l'SDK
.NET e sceglie la pubblicazione framework-dependent, self-contained o NativeAOT
in fase di compilazione. Il sorgente VeroScript viene verificato come un unico
grafo di moduli prima dell'emissione del codice C#; il sorgente generato non
dipende da un'installazione di VeroScript dopo la generazione.

## Output a file singolo

```powershell
veroscript aot --target=csharp app.vs -o Program.cs
```

Usa `-I`/`--import-path` per i moduli dell'applicazione che non si trovano
accanto al file di ingresso:

```powershell
veroscript aot --target=csharp -I modules app.vs -o Program.cs
```

L'output è un file sorgente C#, non un eseguibile. Aggiungilo a un progetto in
stile SDK con target `net8.0` o `net9.0`, quindi compilalo o pubblicalo con
`dotnet`. Il file di output viene sostituito solo dopo una generazione riuscita.

## Bundle sorgente

Per un output multi-file deterministico, usa `--output-dir` e `--bundle-name`:

```powershell
veroscript aot --target=csharp app.vs --output-dir generated --bundle-name App
dotnet publish generated/App.csproj -c Release -r win-x64 --self-contained true
```

Il bundle contiene `App.runtime.g.cs`, `App.program.g.cs`, `App.entry.g.cs`,
`App.csproj` e `App.manifest.json`. Il manifest registra l'elenco dei file
generati e l'ordine delle unità di compilazione. I file sono normali unità di
classi parziali; non è richiesta alcuna inclusione testuale né dipendenza
runtime al momento della generazione.

<a id="aot-project-inputs"></a>

### Input host nei progetti generati

Il `.csproj` generato utilizza `EnableDefaultCompileItems=false`: vengono compilati solo i suoi elementi `Compile` espliciti. Aggiungi le dichiarazioni gestite originali dell'host e il bridge AOT generato come input aggiuntivi del progetto; collocare quei file accanto al progetto non li include automaticamente. L'implementazione della classe parziale del bridge deve essere compilata con il programma generato nello stesso assembly. Preserva ogni unità di compilazione generata elencata nel manifest. Il sorgente di registrazione VM live è un artefatto separato di integrazione dell'SDK.

La rigenerazione del bundle sostituisce il file di progetto generato. Riapplica gli elementi `Compile` aggiuntivi dopo la rigenerazione, oppure includi le unità generate e gli input host da un progetto di proprietà dell'applicazione. Consulta il [tutorial sui binding](../../../../../../../Resources/Docs/Tutorials/it-IT/csharp/01-csharp-source-tools.md) per i percorsi concreti e la sequenza di compilazione.

## Confine supportato ed esclusioni deliberate

Il backend supporta valori scalari e stringhe, `pair` mutabile, `auto`, array
dinamici, mappe, mappe ordinate, multi-mappe, multi-mappe ordinate, insiemi,
multi-insiemi, multi-insiemi ordinati, code, code di priorità, stack, deque,
funzioni libere, generici aperti non vincolati, valori predefiniti, variadici,
overload, parametri `ref` scrivibili, sintassi di chiamata di estensione,
namespace, `using namespace`, enum, globali, importazioni, flusso di controllo
strutturato, `switch`, etichette e salti, `throw` di valori script,
`try`/`catch`/`finally` tipizzati/per riferimento/catch-all, aritmetica
verificata, mappatura delle righe sorgente e i moduli sorgente algorithm,
numeric e deterministic random. Sono inoltre supportati valori funzione e
chiamate indirette, lambda a espressione/blocco, catture per valore/per
riferimento/miste, parametri callable `ref`/`in`, delegati che restituiscono
riferimenti, classi script e struct di valore, campi, costruttori, metodi di
istanza/statici/virtuali, ereditarietà singola di classi, tipi oggetto generici
non vincolati, ritorni per riferimento e alias di riferimento locali.

Ciò include i letterali `char` a 8 bit con segno, i gruppi di dichiarazioni
locali dello stesso tipo, `do`/`while` e le liste di espressioni di
inizializzazione o passo del `for` classico. Le stringhe ordinarie e raw
preservano l'esatta sequenza di byte VeroScript, inclusi i byte isolati
introdotti da `\xNN`; gli scalari di nuova riga Unicode vengono emessi come
sequenze di escape in modo da non invalidare i letterali C# generati o i
commenti di posizione sorgente.

I parametri di tipo generici e variabili locali, campi, binding di cicli/catch e
parametri lambda che oscurano lessicalmente altri identificatori ricevono nomi
C# igienici. Un inizializzatore viene emesso rispetto all'ambiente VeroScript
precedente prima che il suo nuovo binding sia visibile, anche nei casi in cui C#
lo legherebbe altrimenti a se stesso o rifiuterebbe l'annidamento.

In una lista di inizializzatori di campi del costruttore all'interno di un tipo
generico aperto, il target C# supporta l'inizializzazione diretta da `T` a `T`.
La costruzione di un parametro di tipo di campo non vincolato con zero o più
argomenti viene rifiutata durante l'emissione AOT; usa un tipo di campo concreto
o costruisci il valore prima di passarlo come `T`.

Classi host, struct, enum, costruttori, metodi, campi/proprietà, costanti
statiche, valori scalari/stringa/enum/host, `ref`/`in`/`out` e contenitori
gestiti primitivi direttamente compatibili del Binding Catalog v1 possono essere
sottoposti a lowering tramite `--binding-catalog` e il bridge AOT generato. Il
bridge utilizza chiamate gestite dirette e non richiede reflection a runtime. I
membri di istanza di struct mutabili e i target `ref` scrivibili non validi
vengono rifiutati anziché essere emessi con semantica con perdita.

I parametri e i tipi di ritorno delle lambda possono essere espliciti o dedotti
da un target `fn(...) -> T`. Le factory di cattura preservano le istantanee `[=]`
di VeroScript; le catture `[&]` ed esplicite `&name` usano celle di chiusura
gestite. Quando una lambda utilizza un membro di istanza, un `this` di classe
catturato trattiene il ricevitore e vede le successive modifiche ai campi,
mentre un `this` di struct catturato è un'istantanea di valore. Le lambda
annidate preservano il ricevitore già catturato. Una lambda senza catture non
può utilizzare `this`. Le forme di delegati non supportate ricevono
dichiarazioni di delegati generate quando possono comunque essere rappresentate
dal contratto AOT.

Queste restrizioni sono deliberate: l'emitter segnala una diagnostica invece di
alterare silenziosamente la semantica.

## Esclusioni deliberate

Interfacce e implementazione di interfacce, classi base concrete multiple,
ereditarietà non pubblica o di struct, distruttori deterministici, dichiarazioni
friend/using-member, parametri di tipo generici vincolati o con valore
predefinito, overload di membri che differiscono solo per constness del metodo o
direzione del riferimento scrivibile rispetto a sola lettura, corpi
precompilati, destrutturazione di mappe, `foreach` per riferimento, array nativi
a dimensione fissa, operatori/indexer host, membri host generici,
incremento/decremento di proprietà host e contenitori host che richiedono
conversione degli elementi vengono rifiutati. L'incremento/decremento postfisso è
limitato alle variabili locali o globali. Gli l-value composti con effetti
collaterali e le assegnazioni composte a proprietà host con ricevitori non
locali vengono rifiutati. I nomi di tipo appiattiti duplicati tra moduli devono
essere rinominati.

`concurrent.vs`, `channel<T>` raw, `task<T>` e `task_group<T>` non sono
supportati da C# AOT. Usa [SDK C#](index.md) con la VM nativa quando il
programma richiede la libreria standard di concorrenza.

## Scelta tra C# AOT e SDK C#

Usa C# AOT quando l'artefatto di distribuzione è un progetto C# generato o un
eseguibile NativeAOT. Usa [SDK C#](index.md) quando l'host necessita della VM
nativa, concorrenza a runtime, caricamento dinamico, binding host, reflection,
intercettazione, callback di mutazione, pacchetti o diagnostica JIT.

Per le dichiarazioni C#, usa [Frontend C#](frontend.md) e [C# BindGen](bindgen.md)
per produrre il Catalog e, quando necessario, il bridge AOT senza reflection
consumato da questo backend.

Le conversioni da virgola mobile a intero di C# AOT troncano verso zero e verificano il valore binario rispetto all'intervallo di destinazione prima del cast. Preservano i valori interi a 64 bit rappresentabili senza arrotondamento decimale. I target senza segno rifiutano gli input negativi, incluse le frazioni negative; NaN, infinito e valori fuori intervallo falliscono.

<a id="aot-floating-conversions"></a>

C# AOT preserva la conversione del core attraverso double quando converte interi in float, incluse l'aritmetica mista e le assegnazioni composte. I confronti misti in virgola mobile utilizzano operandi double; il resto in virgola mobile genera l'errore del core secondo cui il modulo è definito solo per gli interi.

## Supporto alla memoria runtime

L'AOT standalone attualmente non supporta query, buffer, viste o i tipi di `std::memory`. Le chiamate effettive o l'uso di questi tipi producono un errore esplicito di generazione; l'importazione di `memory.vs` o `core.vs` non utilizzati rimane supportata.

[SDK runtime](index.md)

## Preparazione delle dichiarazioni e limiti di cattura

La generazione C# utilizza la preparazione delle dichiarazioni del Core, incluse le definizioni out-of-line e i metodi generati. Gli host nativi possono fornire processori di annotazioni tramite `FCodegenOptions.AnnotationProcessing` quando utilizzano `FCSharpCodegenBackend`; il codice del processore deve rimanere valido durante la generazione.

I binding catturati per valore sono di sola lettura per impostazione predefinita. Una lambda `mutable` preserva le modifiche alle proprie catture proprietarie tra una chiamata e l'altra; i valori funzione copiati condividono l'ambiente, mentre valutazioni separate creano ambienti indipendenti. Le catture con inizializzatore per valore vengono valutate una sola volta, da sinistra a destra, nell'ambito che le racchiude. Catturare un binding const con il suo nome ordinario ne preserva lo stato di sola lettura. Le variabili `static` locali scalari vengono inizializzate al primo utilizzo e condividono l'archiviazione per dichiarazione, anche tra chiusure provenienti dalla stessa espressione lambda; le istanziazioni generiche e le invocazioni del punto di ingresso generato hanno stato separato. Un'inizializzazione fallita può essere ritentata e l'inizializzazione ricorsiva fallisce. Le catture di riferimento inizializzate, le variabili static locali non scalari e l'accesso a una variabile static locale di una funzione esterna da una lambda annidata richiedono il percorso runtime del Core e vengono rifiutati dalla generazione C# standalone.

C# AOT standalone supporta query sulle capacità della console, dimensioni, colori, cursore e operazioni di pulizia. L'output reindirizzato non segnala controlli e non emette sequenze di escape. Il confine di ingresso ripristina gli attributi originali della console Windows e lo stato del cursore; gli altri terminali reimpostano lo stile e mostrano il cursore dopo modifiche di stile/visibilità, anche in caso di errore dello script.

C# AOT condivide un unico tipo di delegato generato per alias primitivi equivalenti nelle firme callable, inclusi parametri/ritorni per riferimento e contenitori di valori annidati. `long`/`int64` e `unsigned long`/`uint64` rimangono equivalenti; segno, larghezza, identità nominale degli oggetti e qualificatori `ref`/`const ref` rimangono distinti.

## Template pair definiti dall'utente

I tipi `pair<T, U>` definiti dall'utente utilizzano normali campi e metodi generici. Quando questo template a due parametri sostituisce il soft builtin, l'AOT standalone rifiuta `entries()` delle mappe e l'iterazione di coppie chiave/valore; usa il backend VM per queste operazioni. L'iterazione dei valori di mappa di un tipo pair utente rimane supportata.

La generazione da file con opzioni (`FCSharpCodegenBackend.EmitFromFile` ed `EmitCSharpSourceBundleFromFile`) carica l'entry e le importazioni tramite il module loader del Core. Gli ambienti di moduli immutabili e `SourceOverlays` si applicano anche ai percorsi di ingresso virtuali. L'output standalone rifiuta i contratti di pacchetti nativi che richiedono un adattatore runtime di destinazione.

Anche l'overload con opzioni `EmitCSharpSourceBundleFromProgram` utilizza il catalogo di binding pubblicato dall'ambiente di moduli e rifiuta cataloghi espliciti in conflitto.

Il punto di ingresso generato inizializza i dati statici e le variabili globali dello script nell'ordine registrato dal compilatore, all'interno del confine di errore di esecuzione prima di `main`. Le eccezioni negli inizializzatori ed `exit` utilizzano la stessa gestione dell'esecuzione del punto di ingresso. Letture o riferimenti anticipati a memoria non-`int` prima dell'inizializzazione richiedono il runtime del Core: il relativo valore zero grezzo non può essere rappresentato fedelmente da campi C# tipizzati. Il controllo all'avvio segue le chiamate note staticamente e i binding callable diretti. I target callable di avvio non risolti mentre tale memoria rimane non inizializzata vengono rifiutati; la sola creazione di un callable differito rimane supportata. Scritture lineari prima di una lettura anticipata e normali letture anticipate di zero per `int` rimangono supportate.

Dopo che la compilazione del Core ha avuto successo, grafi eccessivamente profondi di
chiamate di funzioni all'avvio e inizializzatori di tipo vengono rifiutati con una
diagnostica che richiede il runtime del Core. Ciò limita lo stack nativo di
ispezione del generatore; la ricorsione ordinaria e le chiamate sequenziali
all'avvio rimangono supportate.

<!-- docs-navigation -->

---

[Documentazione utente](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../en-US/aot.md) · [de-DE](../de-DE/aot.md) · [es-ES](../es-ES/aot.md) · [fr-FR](../fr-FR/aot.md) · [it-IT](aot.md) · [ja-JP](../ja-JP/aot.md) · [ko-KR](../ko-KR/aot.md) · [pt-BR](../pt-BR/aot.md) · [ru-RU](../ru-RU/aot.md) · [zh-CN](../zh-CN/aot.md) · [zh-TW](../zh-TW/aot.md)
