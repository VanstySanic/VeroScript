# Runtime e binding WebAssembly

## Factory di runtime

`createVeroScriptRuntime()` è la factory con supporto Asyncify per l'input interattivo.
`createFastVeroScriptRuntime()` omette la strumentazione dello stack Asyncify sull'intero
programma ed è il percorso preferito quando tutto l'input viene fornito prima dell'esecuzione.
Entrambe le factory espongono lo stesso contratto del linguaggio e dei risultati laddove i flag
di capacità lo consentano.

`runSource` è sincrona dopo la creazione del modulo. `runSourceInteractive` mantiene lo stato
di VM/script sospeso mentre un provider di input attende una riga logica. Su un singolo modulo
Wasm può essere attiva una sola esecuzione interattiva. Un'eccezione del provider rifiuta la
promise dopo che il runtime ha lasciato in modo sicuro la propria attesa di input.

Consulta [SDK WebAssembly/WASM](../../User/it-IT/index.md#runtime-factory-configuration).

## Input e risultati

Le esecuzioni accettano un'etichetta di file, file virtuali opzionali, standard input,
argomenti dello script e un backend selezionato `vm`, `mixed` o `jit`. Sono supportati
`void main(string[] args)` e `int main(string[] args)`. Un risultato intero diverso da zero
rimane comunque un'esecuzione riuscita e viene restituito come `exitCode`. L'input con NUL
incorporati viene rifiutato.

La baseline browser non annuncia thread worker a livello di script. Un programma non limitato
viene fermato terminando il Web Worker proprietario. I programmi indipendenti devono usare
moduli di runtime o worker indipendenti.

Consulta [ABI WebAssembly, artefatti e contratto di rilascio — Capacità di programma e input](release-contract.md#web-execution-policy).

La reflection eseguibile di campi e metodi funziona nei backend `vm` e `mixed`. Lo spawn di
task callable, come lo spawn di task legacy, non è disponibile nei moduli browser pubblicati
senza pthread. Gli helper `is_file`, `is_directory` e `remove_dir` accedono solo al filesystem
virtuale del modulo, inclusi i file incorporati della libreria standard; non possono accedere
ai file locali del visitatore.

## Programmi compilati

`compileSource` accetta l'etichetta del file sorgente e i file virtuali in memoria e restituisce
un risultato più un `VeroScriptProgram` di proprietà opzionale. L'handle di programma può essere
eseguito ripetutamente con nuovi input, argomenti e selezione del backend senza rianalizzare il
grafo dei sorgenti. Ogni esecuzione dispone di uno stato nuovo; la diagnostica di compilazione
rimane nel risultato di compilazione.

`VeroScriptProgram.dispose()` rilascia l'handle nativo ed è idempotente al confine dell'SDK.
Il runtime traccia i programmi attivi e li rilascia durante la propria dismissione. L'esecuzione
compilata interattiva richiede l'artefatto Asyncify, un provider `readLine` e nessun'altra
esecuzione interattiva attiva su quel modulo WebAssembly.

## Superficie completa di sorgenti e programmi compilati

L'SDK TypeScript mappa `runSource` su `vero_web_run_source_with_context`, inclusi gli argomenti
dello script, il backend selezionato e le coppie di file virtuali in memoria. `compileSource`
mappa su `vero_web_compile_source_with_context`; un risultato riuscito possiede un
`VeroScriptProgram`. `VeroScriptProgram.run` usa `vero_web_run_program` e `runInteractive` usa
`vero_web_run_program_interactive` disponibile solo su Asyncify. Un'esecuzione di programma
riceve uno stato VM nuovo e può scegliere i propri input, argomenti e backend.

La superficie C++ nativa offre le operazioni corrispondenti `FRuntime::RunSource`,
`RunSourceWithInputStream` e `CheckSource`, oltre a `SetLanguage` e `GetAvailableLanguages`.
La C ABI espone inoltre punti di ingresso per argomenti, opzioni, contesto, compilazione,
programma, esecuzione interattiva e verifica del contesto. Gli array e le stringhe C ABI sono
presi in prestito per la durata della chiamata; i JSON restituiti e i puntatori ai risultati
seguono le regole di durata di proprietà del runtime. `VeroScriptResult` mantiene backend,
output, output di errore, diagnostica, tempi, handle di programma e statistiche JIT per singola
esecuzione come campi separati.

## Mappatura dei campi di risultato e JIT

`VeroScriptResult.jit` è null per verifica, compilazione, errori API o un'esecuzione da sorgente che non riesce a caricarsi. Un'esecuzione caricata restituisce contatori per singola esecuzione anche quando l'esecuzione viene rifiutata prima dell'inizializzazione dello script, come nel caso di una richiesta esplicita `jit` senza backend. Tutti i contatori sono zero nei moduli pubblicati. `directNativeCalls` e `compileAttempts` sono statistiche, non valori di versione del linguaggio o dell'ABI.

## Memoria gestita

Consulta [SDK WebAssembly/WASM — Memoria gestita](../../User/it-IT/index.md#managed-memory-contract).

## Pulizia in caso di errore e istantanee

Un errore di allocazione nel bridge di input e un overflow di dimensione Wasm32 ripristinano lo stack nativo e restituiscono un risultato API fallito, preservando il modulo per esecuzioni successive. La fault injection copre l'esecuzione sia da sorgente sia compilata con `vm` e `mixed`, incluso il ripristino dopo ogni errore. Il normale EOF mantiene il comportamento esistente.

La pulizia in caso di errore preserva la proprietà: l'allocazione di input interattivo viene rilasciata anche se la copia della relativa riga solleva un'eccezione, e un programma compilato viene rimosso se il suo JSON di risultato non può essere prodotto prima che l'handle raggiunga il chiamante. I lease in sola lettura creano un'istantanea di proprietà; `toArray` restituisce tale istantanea senza una seconda copia completa. I test di regressione coprono la durata indipendente delle istantanee e variabili globali di memoria gestita ripristinate dopo un'esecuzione compilata fallita.

## Compatibilità con il Core e diagnostica

Consulta [SDK WebAssembly/WASM — Compatibilità con il Core e diagnostica](../../User/it-IT/index.md#compiler-diagnostics).

## Proprietà interattiva

Le chiamate interattive ricontrollano il modulo dopo aver letto le opzioni. Le richieste rientranti o su moduli dismessi vengono rifiutate prima di assumere la proprietà del provider di input, preservando un'esecuzione attiva e il relativo input rimanente.

Le tabelle di puntatori a stringhe vengono allocate dal conteggio effettivo degli elementi sottoposti a marshalling, in modo che un'iterazione personalizzata o mutevole dell'array non possa scrivere oltre un'allocazione basata sulla lunghezza iniziale. Sia gli helper sincroni sia quelli asincroni validano il limite Wasm32. La dismissione del runtime visita i programmi tracciati senza creare un secondo array.

Consulta [SDK WebAssembly/WASM — Proprietà interattiva](../../User/it-IT/index.md#input-provider-failures).

## Output su console e capacità

Consulta [SDK WebAssembly/WASM — Output su console e capacità](../../User/it-IT/index.md#console-capabilities).

Nomi di colore non validi, modalità di cancellazione, coordinate del cursore, tipi di argomenti o numero di argomenti producono comunque diagnostica prima del fallback per terminale non supportato. Il runtime rimane riutilizzabile dopo il rifiuto. Il testo catturato viene restituito in `VeroScriptResult` al termine dell'esecuzione.

## Funzionalità attuali del linguaggio

Consulta [SDK WebAssembly/WASM — Funzionalità attuali del linguaggio](../../User/it-IT/index.md#compiler-and-application-services).

La C ABI pubblicata e le opzioni TypeScript non espongono `FModuleEnvironment`, la registrazione di estensioni native, i provider di risorse o `FEngineConfig::I18nServices`. Il Core supporta la registrazione nativa statica su WebAssembly per build C++ personalizzate; le librerie dinamiche desktop non possono essere caricate nei motori pubblicati. Queste integrazioni host richiedono un artefatto configurato separatamente. Gli overlay di sorgenti e la proprietà dei programmi esistenti mantengono i rispettivi contratti.

## Corrispondenza dei nomi delle annotazioni

Consulta [SDK WebAssembly/WASM — Corrispondenza dei nomi delle annotazioni](../../User/it-IT/index.md#annotation-name-matching).

Registrazioni di annotazioni in conflitto con nomi accettati sovrapposti producono una diagnostica di compilazione. Entrambi i motori applicano la stessa policy durante verifica, esecuzione da sorgente e creazione di programmi compilati. I programmi compilati mantengono le proprie policy di definizione; ricompila per modificarle. La Web C ABI e le opzioni TypeScript rimangono invariate. Ricompila pacchetti di sviluppo e cache precedenti dopo modifiche al contratto dei metadati dei sorgenti; gli handle di programma dell'SDK restano in memoria.

## Esecuzione del Core e limiti

Consulta [SDK WebAssembly/WASM — Esecuzione del Core e limiti](../../User/it-IT/index.md#numeric-and-library-limits).

L'esecuzione ripetuta di programmi compilati può riutilizzare lo spazio di lavoro interno mentre ogni esecuzione parte con variabili globali, locali e argomenti dello script nuovi, anche dopo un errore. Ricompila entrambe le varianti Wasm ed esegui nuovamente i gate di rilascio SDK esistenti dopo modifiche al Core. I record di verifica SDK precedenti coprono solo i rispettivi artefatti registrati.

<!-- docs-navigation -->

---

[Documentazione per sviluppatori](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/it-IT/index.md)

Lingua: [en-US](../en-US/runtime-and-bindings.md) · [de-DE](../de-DE/runtime-and-bindings.md) · [es-ES](../es-ES/runtime-and-bindings.md) · [fr-FR](../fr-FR/runtime-and-bindings.md) · [it-IT](runtime-and-bindings.md) · [ja-JP](../ja-JP/runtime-and-bindings.md) · [ko-KR](../ko-KR/runtime-and-bindings.md) · [pt-BR](../pt-BR/runtime-and-bindings.md) · [ru-RU](../ru-RU/runtime-and-bindings.md) · [zh-CN](../zh-CN/runtime-and-bindings.md) · [zh-TW](../zh-TW/runtime-and-bindings.md)
