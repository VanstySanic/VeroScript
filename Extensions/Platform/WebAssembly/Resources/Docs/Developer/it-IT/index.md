# Documentazione tecnica WebAssembly di VeroScript

Questa directory documenta l'SDK WebAssembly privo di interfaccia utente. È vincolata a
`VeroScriptWebAssembly.h`, `VeroScriptWebAssemblyC.h`, ai binding TypeScript, alla build Emscripten
e ai test su browser. Non documenta un editor, un'applicazione HTML, un framework CSS
o un prodotto frontend.

## Superfici pubbliche

Il modulo WebAssembly espone tre superfici correlate:

- L'API C++ `VeroScript::WebAssembly::FRuntime` è il wrapper rivolto all'implementazione.
- La C ABI WebAssembly espone handle di runtime opachi, strutture di risultato, input da file
  virtuali, selezione della lingua, scoperta dei cataloghi disponibili e operazioni di esecuzione.
- Il modulo TypeScript generato e i file di dichiarazione costituiscono la superficie SDK rivolta
  al browser e devono rimanere in parità con i contratti C e C++.

Il runtime WebAssembly dipende dal Core del linguaggio, dall'API host C++ e dagli asset condivisi
della libreria standard e della localizzazione. Non deve introdurre un secondo contratto per il
linguaggio o la versione bytecode.

## Policy di esecuzione

Consulta [ABI WebAssembly, artefatti e contratto di rilascio — Capacità di programma e input](release-contract.md#web-execution-policy).

La baseline pubblicata non annuncia thread worker a livello di script. Uno script
non limitato viene fermato terminando il Web Worker proprietario. L'input interattivo
sospende il runtime mentre il provider attende l'input; su un singolo modulo Wasm può essere
attiva una sola esecuzione interattiva alla volta.

## Regole di artefatti e binding

La libreria standard e i cataloghi di localizzazione sono incorporati nel filesystem virtuale
generato. Il set di artefatti di rilascio, le dichiarazioni generate e i controlli di parità dei
binding costituiscono un unico contratto. Qualsiasi modifica a `VeroScriptWebAssemblyC.h`, ai
binding TypeScript, ai campi dei risultati, ai nomi dei backend, ai tag di lingua o ai nomi dei
file generati richiede l'aggiornamento congiunto dei test di parità e dei test su browser.

La selezione della lingua utilizza tag BCP 47 canonici scoperti dai cataloghi incorporati.
L'implementazione non deve codificare in modo fisso il numero di lingue supportate. Chiavi di
catalogo, identificatori API, nomi dei backend, diagnostica e valori di versione non vengono mai tradotti.

## Dettagli dell'API di runtime

`createVeroScriptRuntime()` crea il runtime con supporto Asyncify per l'input interattivo,
mentre `createFastVeroScriptRuntime()` è la factory preferita a bassa latenza quando tutto
l'input è fornito in anticipo. `runSource` è sincrona dopo la creazione del modulo;
`runSourceInteractive` restituisce una promise e mantiene lo stato di VM/script sospeso mentre
il provider attende l'input. Su un singolo modulo Wasm può essere attiva una sola esecuzione
interattiva. Le eccezioni del provider rifiutano la promise dopo che il runtime ha lasciato in
modo sicuro la propria attesa di input.

`runSource` accetta un'etichetta di file, overlay opzionali di sorgenti, standard input,
argomenti dello script e un backend selezionato. Sono supportati i punti di ingresso
`void main(string[] args)` e `int main(string[] args)`; un risultato intero diverso da zero
rimane comunque un'esecuzione riuscita e viene restituito come `exitCode`. L'input con NUL
incorporati viene rifiutato. Lo spawn non fa parte della baseline browser pubblicata, quindi un
tentativo di creare un worker dallo script segnala la diagnostica di errore strutturata invece di
bloccare il modulo Wasm.

Quando l'artefatto annuncia `supportsCompiledPrograms`, `compileSource` analizza e compila un
grafo di sorgenti una sola volta e restituisce un `VeroScriptProgram` di proprietà. Le chiamate
ripetute a `run` usano uno stato di esecuzione nuovo riutilizzando il programma compilato;
`runInteractive` è disponibile solo sull'artefatto con supporto Asyncify. I programmi devono
essere rilasciati prima del relativo runtime, e la dismissione del runtime rilascia eventuali
handle di programma residui. Il supporto ai programmi compilati è una capacità dell'artefatto,
non una nuova versione di bytecode o del linguaggio.

## Pagine di dettaglio

- [Runtime e binding WebAssembly](runtime-and-bindings.md)
- [ABI WebAssembly, artefatti e contratto di rilascio](release-contract.md)
- [Contratto di build e artefatti WebAssembly](build-and-artifacts.md)

## Handle C ABI di runtime e programma

L'handle di runtime C ABI è controllato da un solo chiamante alla volta. Il puntatore restituito
da una chiamata che produce un risultato è di proprietà del runtime fino alla successiva
operazione che sostituisce tale risultato o fino alla distruzione del runtime. Durante un'attesa
di input Asyncify, i getter con stato e le operazioni testuali non sono disponibili; gli host
devono riprovare dopo il completamento della chiamata interattiva.

`vero_web_supports_threads` segnala se l'artefatto è stato compilato con concorrenza di script
basata su pthread. L'artefatto browser predefinito usa invece Web Worker indipendenti per
programmi concorrenti. Questa capacità è distinta dai flag SDK `supportsInteractiveInput` e
`supportsCompiledPrograms`.

I punti di ingresso di contesto accettano coppie prese in prestito di percorso/sorgente per file
virtuali. Il punto di ingresso di compilazione crea un handle di programma di proprietà del
runtime; `run_program` e `run_program_interactive` riutilizzano il modulo compilato con uno stato
di esecuzione nuovo. `vero_web_destroy_program` rilascia tale handle e deve essere chiamato prima
di scartare un runtime proprietario del programma quando è richiesta una pulizia deterministica.

## Fonte di verità

Usa gli header pubblici WebAssembly, `Bindings/`, l'implementazione WebAssembly nativa, gli script
di build Emscripten, l'audit degli artefatti, i controlli di parità delle dichiarazioni, i test
smoke e i test su browser come fonte di verità. Questo documento deve essere aggiornato a ogni
modifica di ABI WebAssembly, artefatti generati, policy di esecuzione, provider di input,
annullamento o impacchettamento degli asset.

<!-- docs-navigation -->

---

[Documentazione per sviluppatori](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/it-IT/index.md)

Lingua: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
