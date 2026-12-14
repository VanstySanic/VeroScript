# SDK WebAssembly/WASM

`VeroScriptWebAssembly` è un SDK WebAssembly privo di interfaccia utente per browser e altri host
JavaScript. Fornisce verifica ed esecuzione dei sorgenti in memoria. Non include HTML, CSS,
un editor o un framework UI; l'host è responsabile del rendering di output e diagnostica.

Un host browser necessita di supporto a WebAssembly, moduli ECMAScript e `bigint` per gli interi
Wasm a 64 bit. Compila il wrapper TypeScript in un modulo ECMAScript come parte della build
dell'applicazione host. Le distribuzioni con worker utilizzano anche i Web Worker.

<a id="runtime-factory-configuration"></a>

Le factory TypeScript copiano la configurazione del chiamante prima di creare un'istanza Emscripten. Lo stesso oggetto di opzioni, incluso un oggetto congelato (`Object.freeze`), può essere riutilizzato per runtime indipendenti senza che le loro esportazioni, heap o proprietà vengano condivisi. Le opzioni `locateFile` e `wasmBinary` dichiarate vengono preservate anche quando ereditate.

## Artefatti e distribuzione

Distribuisci il runtime generato e le relative dichiarazioni come un unico set abbinato:

| Artefatto | Scopo |
| --- | --- |
| `veroscript-engine.mjs` | Modulo Emscripten con supporto all'input interattivo. |
| `veroscript-engine.wasm` | Binario WebAssembly per il runtime standard. |
| `veroscript-engine-fast.mjs` | Modulo Emscripten per esecuzioni non interattive a bassa latenza. |
| `veroscript-engine-fast.wasm` | Binario WebAssembly per il runtime veloce. |
| `veroscript-webassembly.ts` | Sorgente del wrapper TypeScript. |
| `veroscript-webassembly.d.ts` | Dichiarazioni TypeScript per il wrapper e la C ABI WebAssembly. |
| `veroscript-engine.d.mts` e `veroscript-engine-fast.d.mts` | Dichiarazioni delle opzioni dei moduli Emscripten. |

La libreria standard e i cataloghi di localizzazione sono incorporati nel filesystem virtuale del
modulo generato. Import come `import "string.vs"` non richiedono pertanto un download separato
della libreria standard.

Il punto di ingresso TypeScript carica su richiesta il motore Emscripten selezionato.
L'importazione del wrapper non scarica alcun motore; scegliere il runtime veloce carica solo il
motore veloce, mentre scegliere il runtime standard carica solo il motore interattivo.

L'SDK WebAssembly non contiene la CLI desktop, la libreria condivisa Interop né risorse UI.
Se lo compili autonomamente, usa l'SDK Emscripten e mantieni allineate le versioni di `.mjs`,
`.wasm`, dichiarazioni e ABI. I file generati sono artefatti di rilascio e non devono essere
modificati manualmente.

## Scelta di un runtime

Usa `createVeroScriptRuntime` quando uno script può mettersi in pausa per input asincrono.
Usa `createFastVeroScriptRuntime` per verifiche ed esecuzioni ordinarie in cui tutto l'input è
già disponibile:

```TypeScript
import {
	createFastVeroScriptRuntime,
	createVeroScriptRuntime,
} from "./veroscript-webassembly";

const runtime = await createFastVeroScriptRuntime();
console.log(runtime.supportsInteractiveInput); // false
runtime.dispose();

const interactive = await createVeroScriptRuntime();
console.log(interactive.supportsInteractiveInput); // true
interactive.dispose();
```

Il runtime veloce omette la strumentazione Asyncify sull'intero programma. Non può eseguire
`runSourceInteractive`; chiamare quel metodo genera un errore. Il runtime standard supporta
callback asincroni `readLine` e mantiene lo script sospeso finché la promise restituita non si
risolve.

## Backend di esecuzione

`runSource` e `runSourceInteractive` accettano `vm`, `mixed` o `jit`:

I moduli pubblicati non selezionano alcun backend JIT. `vm` interpreta il bytecode; `mixed` rimane l'impostazione predefinita ed esegue anch'esso tramite la VM. `jit` restituisce la diagnostica strutturata `diag.jit_execution_requires_an_explicitly_selected_backend_file_directory_or_factory` prima di eseguire gli inizializzatori dell'applicazione o `main`, o prima di richiedere input. I chiamanti esistenti che usavano `jit` devono selezionare `vm` o `mixed`. I nomi delle policy e gli ID C ABI rimangono stabili; `result.backend` registra la policy richiesta e tutti i contatori JIT sono zero.

## API TypeScript

Il wrapper esporta i seguenti tipi e funzioni pubblici:

| API | Significato |
| --- | --- |
| `VeroScriptDiagnosticSeverity` | `"error"`, `"warning"`, `"info"` o `"hint"`. |
| `VeroScriptExecutionBackend` | `"vm" \| "mixed" \| "jit"`. |
| `VeroScriptLanguage` | Tipo stringa aperto contenente un tag BCP 47 canonico. |
| `VeroScriptDiagnostic` | Gravità, messaggio, codice, file e riga e colonna con indice a partire da 1. |
| `VeroScriptResult` | `abiVersion`, `operation`, `success`, `exitCode`, `exitRequested`, `backend`, `output`, `errorOutput`, `diagnostics`, `programHandle` opzionale, `timings` e `jit`. |
| `VeroScriptJitStatistics` | `compileAttempts`, `compiledEntries`, `bridgeTrampolineEntries`, `linearTrampolineEntries`, `vmTrampolineEntries`, `unsupportedEntries`, `dispatchAttempts`, `dispatches`, `fallbacks`, `hotFunctions` e `directNativeCalls` per una singola esecuzione. `directNativeCalls` conta le chiamate native legate alla generazione che bypassano il bridge di valori della VM. |
| `VeroScriptRuntime.supportsThreads` | Indica se l'artefatto annuncia la concorrenza a livello di script basata su pthread. Gli artefatti browser pubblicati restituiscono `false`. |
| `VeroScriptRuntime.supportsCompiledPrograms` | Indica se l'artefatto supporta handle di programma compile-once, run-many. Gli artefatti pubblicati attuali restituiscono `true`. |
| `VeroScriptVirtualFile` | Overlay di importazione `{ path: string; source: string }`. |
| `VeroScriptSourceOptions` | `fileLabel` opzionale e `files` virtuali. |
| `VeroScriptRunOptions` | Opzioni sorgente più `input`, `args` e `backend`. |
| `VeroScriptInteractiveRunOptions` | Opzioni sorgente più `args`, `backend` e `readLine`. |
| `VeroScriptInputRequest` | Indice della richiesta di input con base zero passato a `readLine`. |
| `VeroScriptProgram` | Un programma compilato con operazioni `disposed`, `run`, `runInteractive` e `dispose`. |
| `VeroScriptCompileResult` | Risultato della compilazione e un `VeroScriptProgram` opzionale; una compilazione fallita non restituisce mai un programma. |
| `VeroScriptProgramRunOptions` | `input`, `args` e `backend` per singola esecuzione di un programma compilato. |
| `VeroScriptProgramInteractiveRunOptions` | `args`, `backend` e `readLine` per singola esecuzione interattiva di un programma compilato. |
| `VeroScriptRuntime` | Stato del runtime, selezione della lingua, verifica, esecuzione e dismissione. |
| `VeroScriptEngineModuleOptions` | Opzioni del modulo Emscripten inoltrate dalle factory: `locateFile(path, prefix)` o un `wasmBinary` precaricato. |
| `createVeroScriptRuntime(options?)` | Crea un runtime con supporto all'input interattivo. |
| `createFastVeroScriptRuntime(options?)` | Crea un runtime non interattivo a bassa latenza. |
| `runtime.compileSource(source, options?)` | Compila sorgente e file virtuali una sola volta per esecuzioni ripetute. |

Il normale schema di esecuzione è:

```TypeScript
import { createVeroScriptRuntime } from "./veroscript-webassembly";

const runtime = await createVeroScriptRuntime();
try {
	runtime.setLanguage("zh-CN");
	const result = runtime.runSource(
		`int main(string[] args)
{
	print("argument count={}", len(args));
	return 0;
}`,
		{
			fileLabel: "main.vs",
			args: ["alpha", "beta"],
			backend: "mixed",
		},
	);
	console.log(result.output, result.diagnostics);
}
finally
{
	runtime.dispose();
}
```

Le chiamate a metodi associati (bound method) e altre rientranze native nella VM sono soggette alla protezione dello stack di piattaforma del Core. Un annidamento eccessivo restituisce `diag.call_stack_overflow`. Questa protezione è distinta dal limite di profondità di chiamata per la normale ricorsione interpretata. Riduci l'annidamento delle rientranze native prima di riprovare.

## Compila una volta, esegui molte volte

Per esecuzioni ripetute di sorgenti invariati, chiama `compileSource` una volta e riutilizza il
programma restituito. In questo modo si evita di ripetere parsing, risoluzione degli import,
analisi semantica e generazione del bytecode:

```TypeScript
const compiled = runtime.compileSource(
	`int main(string[] args)
{
	return len(args);
}`,
	{ fileLabel: "main.vs" },
);

if (compiled.program) {
	const first = compiled.program.run({ args: ["one", "two"], backend: "mixed" });
	const second = compiled.program.run({ args: ["one"], backend: "vm" });
	console.log(first.exitCode, first.timings?.executeMs, first.jit?.dispatches);
	console.log(second.exitCode, second.timings?.executeMs);
	compiled.program.dispose();
}
```

La compilazione accetta lo stesso `fileLabel` e l'overlay virtuale `files` della verifica dei
sorgenti, ma non `input`, `args` o `backend` di runtime. Ogni chiamata successiva a `program.run`
riceve uno stato di esecuzione nuovo e può scegliere il proprio input, gli argomenti e il backend.
Il bytecode compilato è condiviso; lo stato della VM e le statistiche JIT sono per singola esecuzione.

Il runtime standard supporta anche `program.runInteractive({ args, backend, readLine })`.
Il runtime veloce non supporta l'esecuzione interattiva. Usa i flag di capacità
`supportsCompiledPrograms` e `supportsInteractiveInput` quando lavori con artefatti le cui
dichiarazioni potrebbero provenire da un rilascio diverso. Chiama `program.dispose()` quando
l'handle non serve più; la dismissione del runtime rilascia tutti gli handle di programma residui.

Le `options` delle factory vengono inoltrate al modulo Emscripten generato. Usa
`locateFile(path, prefix)` quando il file `.wasm` viene servito da un URL personalizzato, oppure
`wasmBinary` quando il binario è già stato caricato come `ArrayBuffer` o `Uint8Array`.

`checkSource` valida il sorgente senza invocare `main`. `runSource` verifica ed esegue il sorgente.
Sia `void main(string[] args)` sia `int main(string[] args)` sono punti di ingresso validi.
Un `int main` riuscito con valore diverso da zero mantiene `success` a true e viene segnalato
tramite `exitCode`. Il wrapper rifiuta i caratteri NUL e valida il JSON ABI restituito prima di
esporlo all'host.

## Risultati e stato di uscita

`VeroScriptResult.success` indica se compilazione ed esecuzione sono terminate normalmente; non
equivale a `exitCode === 0`. Un `int main` riuscito può restituire un codice di uscita diverso da
zero. `exitRequested` è true solo quando lo script ha chiamato esplicitamente `exit(n)`; un
normale `return` da `int main` non lo imposta.

`backend` contiene il backend selezionato per un'esecuzione ed è `null` per verifiche o errori API.
Una compilazione riuscita ha `operation: "compile"` e un `programHandle` non nullo; una
compilazione fallita non ha alcun programma. `timings.compileMs` misura la compilazione e
`timings.executeMs` misura l'esecuzione di un programma. L'oggetto opzionale `jit` riporta
l'attività JIT di quella esecuzione; i moduli pubblicati hanno contatori JIT pari a zero.
`output` ed `errorOutput` contengono il testo catturato. La diagnostica usa coordinate sorgente
con base 1.

## Selezione della lingua

I runtime Web partono in modo deterministico con `en-US`. Usa i metadati del catalogo invece di
codificare un elenco fisso di lingue:

```TypeScript
const languages = runtime.availableLanguages;
runtime.setLanguage("ja-JP");
console.log(runtime.language);
```

È possibile selezionare solo i cataloghi incorporati nella build Web corrente. La lingua
selezionata viene riapplicata prima di ogni operazione del wrapper. Lo stato sottostante della
localizzazione vale per l'intero processo all'interno di un modulo Wasm, quindi non usare in modo
concorrente due runtime nello stesso modulo con requisiti linguistici diversi; usa Web Worker
separati per l'isolamento.

## File virtuali importati

`files` fornisce moduli non salvati per una singola verifica o esecuzione. I percorsi e i sorgenti
devono formare voci accoppiate e l'overlay non scrive su un filesystem reale:

```TypeScript
const result = runtime.runSource(
	`import "helper.vs";

int main()
{
	return answer();
}`,
	{
		fileLabel: "main.vs",
		files: [{
			path: "helper.vs",
			source: `export int answer()
{
	return 42;
}`,
		}],
	},
);
```

## Input interattivo

Usa il runtime standard e `runSourceInteractive` quando lo script usa `read_line`, input tipizzato
o `pause`:

```TypeScript
const result = await runtime.runSourceInteractive(source, {
	args: [],
	readLine: async ({ index }) => terminal.readLine(index),
});
```

Restituisci `null` per indicare la fine del file (EOF). Su un modulo Wasm può restare in attesa
una sola esecuzione interattiva alla volta. Il wrapper TypeScript rifiuta altre operazioni e la
dismissione mentre l'input è in attesa. A livello di C ABI diretta, l'intero modulo è protetto:
creazione e getter testuali restituiscono null, le operazioni testuali con stato restituiscono un
errore API, i getter numerici e le operazioni sui programmi restituiscono zero, e la distruzione
viene ignorata fino al completamento della chiamata interattiva. Le operazioni di memoria
restituiscono Busy (9), i getter dei risultati di memoria restituiscono zero e il rilascio dei
lease rimane disponibile.

Un errore di allocazione del bridge di input o una riga che supera l'intervallo di allocazione Wasm32 restituisce un risultato API fallito. Il modulo rimane disponibile per esecuzioni successive; `null` segnala comunque un normale EOF.

## Confini tra host e pagina

Le chiamate ordinarie `runSource` e `checkSource` sono sincrone dopo la creazione del modulo.
Eseguile in un Web Worker affinché uno script non limitato non possa bloccare il thread principale
della pagina; termina il Worker per arrestare tale script. Riutilizza un singolo runtime invece di
creare un modulo WebAssembly a ogni richiesta.

La baseline browser attuale non promette `spawn` a livello di script come API di concorrenza
cross-browser. I pthread del browser non sono richiesti, quindi l'integrazione pubblicata non
necessita di header COOP/COEP. `supportsThreads` è `false` per entrambi gli artefatti pubblicati.
Le operazioni su canali, mutex, semafori e valori sincronizzati che non avviano un task restano
disponibili all'interno di una singola esecuzione; tentare di eseguire `spawn` segnala
`diag.failed_to_spawn_task_thread`. Esegui programmi indipendenti in Web Worker separati. L'input
asincrono è supportato solo dal runtime standard. Per il flusso di lavoro passo-passo sull'input
interattivo, consulta il [tutorial sull'input interattivo dell'SDK WebAssembly](../../../../../../../Resources/Docs/Tutorials/it-IT/toolchain/16-web-interactive-input.md).

## Facciata C++ e C ABI

Anche le esecuzioni da sorgente riuscite tramite `FRuntime` espongono le stesse statistiche JIT
del risultato JSON, inclusa `directNativeCalls`.

Il codice WebAssembly può usare `VeroScript::WebAssembly::FRuntime`, incluse selezione della
lingua, verifica dei sorgenti, esecuzione dei sorgenti, file virtuali, flussi di input, nomi dei
backend e conversione del risultato in JSON. La facciata C++ attuale espone direttamente le
operazioni di verifica/esecuzione dei sorgenti; la proprietà dei programmi compile-once è esposta
dalla C ABI e dal wrapper TypeScript.

Gli host che non usano il wrapper TypeScript possono includere `VeroScriptWebAssemblyC.h`.
La C ABI espone anche `vero_web_compile_source_with_context`, `vero_web_run_program`,
`vero_web_run_program_interactive` e `vero_web_destroy_program`. Un handle di programma compilato
appartiene al proprio runtime, può essere eseguito con uno stato nuovo e deve essere rilasciato
prima della distruzione del runtime. Gli ID dei backend sono `0 = VM`, `1 = Mixed` e `2 = JIT`.
La stringa della lingua rimane valida fino a un cambio di lingua riuscito o alla distruzione del
runtime. La stringa JSON delle lingue disponibili rimane valida fino alla successiva query delle
lingue disponibili o alla distruzione del runtime. Gli altri JSON restituiti sono di proprietà del
runtime fino alla chiamata API successiva che restituisce testo di proprietà del runtime o fino
alla distruzione; stringhe e array di input sono presi in prestito solo per la durata della chiamata.

Per l'ABI di processo multilinguaggio di livello inferiore, consulta l'[SDK Interop](../../../../../../../VeroScriptInterop/Resources/Docs/User/it-IT/index.md).

## Memoria gestita

API host: `runtime.memory` / `runtime.memory.setLimits` (bigint). Consulta il riferimento [`std::memory`](../../../../../../../VeroScript/Resources/Docs/User/it-IT/standard-library/memory.md) per proprietà, quote, scadenza delle viste e lease.

<a id="managed-memory-contract"></a>

La facciata host supporta buffer, slice, copie, letture/scritture scalari, istantanee e lease espliciti. Dimensioni, offset, quote, ID e interi a 64 bit usano `bigint`; letture e scritture scalari accettano ordine little o big endian. `fromArray` acquisisce un'istantanea di proprietà, inclusi input `Buffer` di Node.js, e `toArray` restituisce una copia. Dismissione delle regioni al termine dell'uso. Un lease fissa lo storage di supporto, impedisce il ridimensionamento e rimane rilasciabile anche dopo la dismissione del runtime. `withBytes` accetta solo callback sincroni: non rilasciare quel lease, non trattenere viste scrivibili e non espandere l'heap Wasm all'interno del callback. I lease in sola lettura espongono copie; le viste scrivibili vengono ricostruite tra i callback dopo la crescita dell'heap. Le chiamate di memoria con stato vengono rifiutate mentre l'input interattivo è attivo.

Le regioni host e le sessioni script hanno quote separate, inizialmente 16 MiB per buffer e 32 MiB trattenuti in ciascun contesto. `runtime.memory.setLimits` modifica solo le quote delle regioni host; zero significa illimitato. Queste quote coprono lo storage di byte gestito, non l'intero heap Wasm né una sandbox completa.

## Compatibilità con il Core e diagnostica

<a id="compiler-diagnostics"></a>

Il compilatore incorporato prepara dichiarazioni cross-file e accetta annotazioni strutturate; le annotazioni sconosciute restano metadati. L'SDK browser non registra processori di annotazioni nativi. Importa `delegate.vs` per `std::delegate` e `std::multicast_delegate`, i cui membri usano nomi in minuscolo. La diagnostica preserva `error`, `warning`, `info` e `hint`; i risultati riusciti possono contenere diagnostica non di errore. L'esecuzione da sorgente conserva la diagnostica di compilazione, mentre i programmi riutilizzabili la espongono nel risultato di compilazione. Il bytecode usa l'identificatore fisso `VSBC` e la versione di formato `0.7.1`. Ricompila pacchetti e cache provenienti da build di sviluppo precedenti.

## Proprietà interattiva

Le chiamate interattive ricontrollano il modulo dopo aver letto le opzioni. Le richieste rientranti o su moduli dismessi vengono rifiutate prima di assumere la proprietà del provider di input, preservando un'esecuzione attiva e il relativo input rimanente.

<a id="input-provider-failures"></a>

Gli errori del provider di input dell'SDK e le promise rifiutate interrompono l'esecuzione corrente e rifiutano con l'errore originale; tipi di risultato non validi e righe contenenti NUL rifiutano con `TypeError`. L'errore ripristina lo stack nativo ed esegue la pulizia, così da non poter essere confuso con un EOF seguito da normale esecuzione dello script. Il runtime e il programma compilato rimangono riutilizzabili. `null` indica sempre un normale EOF. I provider non marcati su modulo diretto mantengono il fallback EOF esistente in caso di input rifiutato o non valido.

## Output su console e capacità

<a id="console-capabilities"></a>

`std::console::write` accoda testo senza ritorno a capo a `output`; `flush` svuota lo standard output. `std::console::error` utilizza il canale diagnostico a righe dell'host: una riga finale non terminata riceve un ritorno a capo in `errorOutput`. L'SDK non dispone di un host terminale: le query di capacità restituiscono `false`, le dimensioni sono zero e le operazioni valide su colore, cursore e cancellazione restituiscono `false` senza sequenze di escape né eliminazione del testo catturato. Il supporto all'input asincrono è indipendente dalle capacità del terminale.

Nomi di colore non validi, modalità di cancellazione, coordinate del cursore, tipi di argomenti o numero di argomenti producono comunque diagnostica prima del fallback per terminale non supportato. Il runtime rimane riutilizzabile dopo il rifiuto. Il testo catturato viene restituito in `VeroScriptResult` al termine dell'esecuzione.

## Funzionalità attuali del linguaggio

<a id="compiler-and-application-services"></a>

Entrambi i motori supportano `pair<T, U>` / `std::pair` in minuscolo, `std::attribute<T>`, `std::bind_method` e i moduli incorporati `attribute.vs`, `callable.vs`, `i18n.vs`, `compiler.vs` e `traits.vs`. Il `std::i18n::context` applicativo supporta testo letterale, formattazione nominale tipizzata e istantanee indipendenti; la sua lingua non modifica la lingua diagnostica dell'SDK. L'SDK non fornisce provider di risorse o formattatori applicativi.

`import compiler "builder.vs";` può caricare un'estensione di compilazione script da `files` durante `checkSource`, `compileSource` o `runSource`. La verifica può quindi eseguire codice di estensione anche se non chiama `main` dell'applicazione. Il Core applica i propri limiti predefiniti per le estensioni e la policy delle capacità. Usa un Web Worker quando la compilazione deve restare interrompibile dal frontend. Gli errori delle estensioni producono diagnostica e lasciano il runtime riutilizzabile.

## Spazio di lavoro dello stack interattivo

L'input interattivo può sospendersi all'interno di chiamate annidate a metodi associati (bound method). La rientranza nativa profonda rimane soggetta allo stack di chiamata dell'host; il motore veloce richiede che l'input sia fornito prima dell'esecuzione.

## Corrispondenza dei nomi delle annotazioni

<a id="annotation-name-matching"></a>

I nomi delle annotazioni distinguono tra maiuscole e minuscole per impostazione predefinita. Un'estensione di compilazione script può impostare `annotation_definition.case_sensitive = false` prima della registrazione per selezionare il case folding ASCII indipendente dalla lingua per quella definizione. Le sottoscrizioni dei processori e la reflection tramite `has_annotation`, `find_annotations` e `annotation_info.matches_name` seguono la policy. `name()` e `raw_text()` preservano la grafia del sorgente; `definition().case_sensitive()` segnala la policy. Per le annotazioni `@Name`, `find_annotations` e `matches_name` richiedono il prefisso `@`; `has_annotation` consente di ometterlo. Nomi degli argomenti, chiavi dei metadati e annotazioni non registrate rimangono sensibili a maiuscole e minuscole.

## Esecuzione del Core e limiti

<a id="numeric-and-library-limits"></a>

Il Core fornisce `std::bigint` e `std::rational` tramite `bigint.vs`, `rational.vs` e `core.vs`. Essi preservano valori interi e razionali esatti all'interno della VM; usa `to_string()` per esportare testo esatto. Sono distinti dal `bigint` JavaScript usato per gli argomenti ABI Wasm a larghezza fissa. Tipi generici annidati, tipi annidati ereditati e tipi locali seguono le regole di visibilità e accesso del Core.

`runtime.setStandardLibraryLimits(maxTextBytes, maxReadBytes, maxSplitParts)` accetta limiti `bigint` a 64 bit senza segno per byte di testo per operazione, byte di lettura massiva e parti di suddivisione. Zero non aggiunge alcun limite host; gli argomenti omessi si reimpostano a zero. Le modifiche si applicano alle esecuzioni successive da sorgente e interattive e alla successiva esecuzione di programmi compilati esistenti. Le modifiche vengono rifiutate durante l'attesa di input interattivo. Questi limiti sono separati dalle quote di memoria gestita e dai limiti numerici del Core; non limitano l'intero heap Wasm. La Web API utilizza i limiti numerici finiti predefiniti del Core.

<!-- docs-navigation -->

---

[Documentazione utente](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
