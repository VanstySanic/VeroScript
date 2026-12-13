# C++ AOT

Il backend AOT traduce VeroScript in codice sorgente C++17 per una build nativa. È adatto alle distribuzioni che non necessitano di caricamento dinamico degli script a runtime e desiderano che il compilatore dell'host produca l'eseguibile o la libreria finale.

## Generazione da riga di comando

```powershell
veroscript aot script.vs -o generated.cpp
```

L'output è un'unità di traduzione C++, non un eseguibile collegato. Include il codice di supporto alla compatibilità richiesto. Compilarlo e collegarlo con una toolchain C++17 compatibile e con le librerie di sistema necessarie. I binding host richiedono inoltre le corrispondenti implementazioni dell'host.

## API programmatica

`VeroScriptCppAot` espone due livelli di generazione:

- `EmitCppFromSource` e `EmitCppFromFile` generano una singola stringa sorgente C++ oppure scrivono un singolo file di output. La scrittura su file è transazionale e i percorsi di sorgente e output devono essere diversi.
- `EmitCppFromProgram` emette codice a partire da un `FProgram` già compilato.
- `EmitCppSourceBundleFromProgram` emette un `FCppAotSourceBundle` contenente `Files` e `ManifestJson`.
- `BuildCppSourceBundle` ricostruisce un bundle a partire da un sorgente C++ generato.
- `FCppCodegenBackend` espone il backend standard di generazione del codice denominato `cpp` con estensione `.cpp`.

I nomi dei bundle accettano lettere ASCII, cifre, `_` e `-`. I nomi di dispositivo Windows (`CON`, `PRN`, `AUX`, `NUL`, `COM1`–`COM9`, `LPT1`–`LPT9`) sono rifiutati senza distinzione tra maiuscole e minuscole su ogni piattaforma, in modo che tutti i file generati restino portabili. Nomi come `CON_model` e `COM10` rimangono validi.

Le API sorgente accettano percorsi di import, definizioni, nomi di tipi host noti, percorsi di import impliciti e le politiche sugli import circolari e sull'accesso a livello di progetto. L'API basata su programma è appropriata quando l'host gestisce già la compilazione e desidera riutilizzare il programma validato.

Un ambiente privo di catalogo di binding può comunque utilizzare binding host espliciti tramite `FCodegenOptions::Bindings`. Preparazione e verifica utilizzano lo stesso catalogo; il progetto di destinazione deve implementare le dichiarazioni generate delle funzioni libere. L'AOT autonomo continua a rifiutare i programmi che richiedono contratti di pacchetto nativi a runtime.

## Bundle sorgente

Un `FCppAotSourceBundle` è una distribuzione sorgente deterministica. Il file `.cpp` di ingresso ricostruisce un'unica unità di traduzione a partire dai frammenti `.generated.inl` di runtime e di programma; il manifest dichiara lo standard C++ minimo e il requisito della libreria di threading. Non compilare i frammenti come unità di traduzione separate né trattare il bundle come un insieme di moduli collegabili indipendentemente.

Il layout a singola unità di traduzione preserva l'istanziazione dei template, il linkage interno e l'ordine di inizializzazione globale. Un bundle è utile per i sistemi di build che desiderano i file generati e i metadati come un unico artefatto atomico.

Le variabili globali di primo livello degli script e i campi statici delle classi mantengono l'isolamento per worker di VeroScript nel C++ generato. Lo storage globale viene emesso dietro accessor con stato `thread_local` locale alla funzione. Il primo accesso su un worker inizializza le globali nell'ordine di dichiarazione dello script; l'entry point generato stabilisce tale stato prima di chiamare `main`. Un worker che raggiunge una globale successivamente riceve il proprio stato inizializzato, quindi il codice host deve comunque sincronizzare lo stato condiviso esplicitamente attraverso i confini documentati di concorrenza e binding.

Quando una lambda in una funzione membro utilizza il ricevitore, il C++ generato preserva la semantica del linguaggio: un ricevitore di classe viene trattenuto come oggetto condiviso e continua a osservare le mutazioni dei campi, mentre un ricevitore struct viene catturato come snapshot di valore. Le lambda annidate mantengono il ricevitore già catturato. Una lambda senza catture non può utilizzare `this` e una lambda che cattura un ricevitore di classe da un distruttore viene rifiutata perché il ricevitore sta già entrando in distruzione.

Il generatore può utilizzare lo storage automatico per una variabile locale di classe quando l'analisi dimostra che l'oggetto non può sfuggire al proprio ambito lessicale. Un oggetto restituito, un riferimento a un membro di un oggetto o una chiusura che sfugge all'ambito mantengono invece la proprietà condivisa. Si tratta di un'ottimizzazione dello storage generato; non modifica l'identità della classe, il comportamento del distruttore o le regole di ciclo di vita del linguaggio.

## Ambito supportato e confini

Il backend copre la superficie pubblica del linguaggio, inclusi classi, struct, interfacce, ereditarietà, dispatch virtuale, funzioni e tipi generici, vincoli di interfaccia, contenitori, overload, parametri predefiniti e variadici, parametri per riferimento, lambda, enum, operatori, `nullptr`, `switch`, `foreach`, etichette, salti e le librerie documentate per stringhe, matematica, file e percorsi.

Gli operatori numerici scalari `++` e `--` valutano il proprio target una sola volta, mantengono vivi i proprietari temporanei durante l'operazione e preservano la promozione, il narrowing controllato e il comportamento di overflow della VM. Gli operatori `++` e `--` in overload sui tipi utente non sono attualmente supportati; usare un metodo di aggiornamento esplicito per tali tipi.

In una lista di inizializzazione dei campi del costruttore all'interno di un tipo generico aperto, il target C++ supporta l'inizializzazione diretta da `T` a `T`. Costruire un parametro di tipo di campo senza vincoli con zero o più argomenti viene rifiutato durante l'emissione AOT; utilizzare un tipo di campo concreto oppure costruire il valore prima di passarlo come `T`.

VM e AOT condividono le regole del linguaggio sorgente ma non ogni confine di esecuzione. La VM è la scelta migliore per caricamento dinamico, debug e hot reload. AOT utilizza thread dell'host per la concorrenza generata; validare nel progetto di destinazione i binding host, il ciclo di vita dei callback, la sincronizzazione e i servizi di runtime specifici della distribuzione.

## Copertura sintattica attuale

C++ AOT emette anche letterali `char` a 8 bit con segno, gruppi di dichiarazioni locali dello stesso tipo, `do`/`while` e liste classiche di inizializzatori o espressioni di passo nei cicli `for`. Preserva lo shadowing lessicale: ogni inizializzatore di dichiarazione viene valutato nell'ambiente VeroScript precedente prima che il nuovo binding diventi visibile. Il C++ generato può utilizzare temporanei di igiene o nomi locali distinti per mantenere intatta questa regola del sorgente; tali nomi di implementazione non fanno parte dell'ABI AOT né costituiscono una modifica del comportamento a livello sorgente.

## Supporto alla memoria runtime

L'AOT autonomo attualmente non supporta query, buffer, viste o tipi di `std::memory`. Chiamate effettive o utilizzi di questi tipi producono un errore di generazione esplicito; l'importazione inutilizzata di `memory.vs` o `core.vs` rimane supportata.

[SDK runtime](index.md)

## Ritorni per riferimento e ciclo di vita della valutazione

<a id="reference-return-lifetime"></a>

Quando una chiamata che restituisce un riferimento viene letta come valore, AOT copia quel valore prima di rilasciare il ricevitore salvato, incluse le chiamate senza argomenti. Il binding per riferimento rimane distinto dalla conversione di valore e dalla deduzione generica. I riferimenti numerici utilizzano la stessa promozione, gli stessi controlli di narrowing e gli stessi controlli di overflow dei valori ordinari. L'assegnazione tramite un metodo che restituisce un riferimento valuta il ricevitore e gli argomenti, invoca il metodo una sola volta, quindi valuta il lato destro.

Un alias locale può trattenere lo storage del ricevitore per l'accesso diretto a un campo di classe oppure per un metodo risolto non sovrascrivibile che restituisce direttamente il proprio campo non statico e non riferimento. Il ricevitore, le sue basi, i campi e i tipi derivati noti non devono richiedere pulizia da script né possedere risorse opache. Il rebinding del ricevitore originale non invalida tale alias. I riferimenti allo storage globale ordinario e ai ricevitori struct diretti restano supportati.

Trattenere lo storage di un campo nella VM non posticipa la distruzione lato script. AOT rifiuta quindi esplicitamente questi percorsi di riferimento su classi quando è richiesta pulizia gestita. Restituire un alias trattenuto localmente, un'origine di riferimento non dimostrata o un riferimento che sfugge dallo storage di un callable trattenuto richiede anch'esso il backend VM; il generatore segnala il caso non supportato.

Gli alias indicizzati persistenti e i ritorni di riferimento indicizzati richiedono percorsi di storage gestiti. Anche i riferimenti persistenti ottenuti da ricevitori valore temporanei richiedono proprietari gestiti. Questi casi sono esplicitamente rifiutati da AOT; utilizzare il backend VM.

I campi impliciti delle struct, inclusi i campi generici e gli elementi degli array a dimensione fissa inizializzati per default, utilizzano la normale selezione del costruttore predefinito ed eseguono il corpo del costruttore selezionato. Gli inizializzatori di campo espliciti costruiscono i propri valori direttamente senza prima costruirli per default.

## Elaborazione in compilazione e metadati sorgente

`FCodegenOptions::CompileProcessing` configura i processori di sorgente e di dichiarazione. La preparazione preserva ciascuna istanza del processore attraverso le fasi e i programmi preparati vengono emessi senza rieseguire i relativi processori. I metadati sorgente in fase di compilazione e le dichiarazioni generate possono alimentare C++ AOT. Le query runtime sui metadati sorgente (annotazioni, commenti, nodi di dichiarazione/sorgente e definizioni di annotazione) richiedono la VM; l'emissione C++ autonoma segnala un errore esplicito.

## Estensioni di compilazione tramite script e overlay sorgente

`FCppCodegenBackend` inoltra `FCodegenOptions::ScriptCompileExtensions`, `SourceOverlays` e `StdlibSearchPaths` al loader del core. `EmitFromFile` utilizza la stessa risoluzione degli overlay di ingresso di Core/Session, incluse le voci fornite interamente in memoria; un percorso vuoto viene rifiutato. `EmitFromSource` utilizza il proprio argomento sorgente esplicito per l'ingresso e gli overlay per le dipendenze.

Gli script di compilazione vengono eseguiti solo durante la generazione. Il C++ applicativo emesso non trattiene la loro VM né richiede binding solo di compilazione a runtime. I binding host applicativi richiedono comunque le corrispondenti implementazioni sul target. Configurare binding solo di compilazione, controlli, limiti e dipendenze come descritto in [embedding](embedding.md); le query runtime sui metadati sorgente richiedono comunque la VM.

## Template `pair` definiti dall'utente

I tipi `pair<T, U>` definiti dall'utente utilizzano normali campi e metodi generici. Quando questo template a due parametri sostituisce il builtin soft, l'AOT autonomo rifiuta `entries()` sulle mappe e l'iterazione di coppie chiave/valore; utilizzare il backend VM per queste operazioni. L'iterazione dei valori di mappa di un tipo `pair` utente rimane supportata.

<a id="cleanup-container-operations"></a>

L'AOT C++ autonomo rifiuta `array<T>.remove` / `remove_at` e l'assegnazione indicizzata a `map<K,T>` / `ordered_map<K,T>` quando la struct `T` richiede pulizia lato script, inclusa la pulizia posseduta dai suoi campi o dalle sue basi. Queste restrizioni si applicano alle operazioni elencate; VM, Mixed e JIT le supportano pienamente.

L'AOT C++ autonomo supporta il mantenimento o la pubblicazione di `this` di una classe durante una costruzione riuscita. Se la costruzione fallisce mentre un altro riferimento trattiene ancora il ricevitore, il programma generato segnala un errore fatale anziché riprendere tramite un `catch` dello script con pulizia ritardata dei sotto-oggetti. Utilizzare il backend VM o Core AOT quando questo caso richiede un ripristino gestito. I riferimenti temporanei rilasciati durante lo srotolamento (unwinding) non attivano questa restrizione.

<a id="standalone-file-io"></a>

Le operazioni C++ autonome su file supportate accettano percorsi UTF-8 e rifiutano i caratteri NUL incorporati. Su Windows, i percorsi assoluti lunghi, inclusi i percorsi UNC completi, ricevono la gestione nativa dei percorsi lunghi; i percorsi relativi rimangono relativi e non ricevono automaticamente un prefisso di percorso esteso. Continuano ad applicarsi i limiti del filesystem, dei permessi e del sistema operativo. Ciò è distinto dalle regole lessicali di interrogazione dei percorsi nel [riferimento foundation](../../../../../../../VeroScript/Resources/Docs/User/it-IT/standard-library/foundation.md).

Anche gli argomenti per riferimento indicizzati richiedono un'identità di elemento gestita dal Core. L'AOT sorgente C++ autonomo li rifiuta anziché riassociare un riferimento a uno storage sostitutivo o accettare un elemento mancante dopo l'esecuzione degli argomenti successivi. Utilizzare Core AOT, VM, Mixed o JIT per queste chiamate; le normali letture e assegnazioni indicizzate restano supportate.

<!-- docs-navigation -->

---

[Documentazione utente](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../en-US/aot.md) · [de-DE](../de-DE/aot.md) · [es-ES](../es-ES/aot.md) · [fr-FR](../fr-FR/aot.md) · [it-IT](aot.md) · [ja-JP](../ja-JP/aot.md) · [ko-KR](../ko-KR/aot.md) · [pt-BR](../pt-BR/aot.md) · [ru-RU](../ru-RU/aot.md) · [zh-CN](../zh-CN/aot.md) · [zh-TW](../zh-TW/aot.md)
