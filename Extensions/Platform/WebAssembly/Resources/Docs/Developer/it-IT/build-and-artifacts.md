# Contratto di build e artefatti WebAssembly

## Strumenti di build e verifica

Compila il motore con Emscripten e CMake. La versione verificata dell'SDK Emscripten è `4.0.23`.
La verifica richiede Node.js 20 o successivo con npm e un browser Chromium. La versione verificata di Node.js è `24.19.0`.

## Moduli Emscripten

Il target CMake WebAssembly collega `VeroScriptWebAssembly` al Core e crea due eseguibili
dal punto di ingresso del modulo condiviso: `veroscript-engine` con supporto all'input
interattivo e `veroscript-engine-fast` senza di esso. Entrambi incorporano `stdlib/` e
`localization/` nel filesystem virtuale.

I moduli generati esportano funzioni di allocazione, query sulla versione ABI WebAssembly e sulle
capacità dei thread, creazione/distruzione, selezione della lingua, scoperta dei cataloghi,
esecuzione/verifica dei sorgenti, opzioni dei sorgenti e punti di ingresso del contesto interattivo.
L'elenco delle esportazioni fa parte del contratto SDK generato.

## Generazione dei sorgenti SDK

La build copia il sorgente TypeScript e le dichiarazioni nella directory di output
WebAssembly. Gli header pubblici nativi, le dichiarazioni TypeScript generate e i test di parità
devono concordare. Un file generato non deve mai essere modificato manualmente per nascondere una discrepanza.

Dalla radice del repository, rigenera le dichiarazioni con la nota SPDX e l'indentazione a Tab usando il comando seguente. Quindi esegui `npm --prefix Extensions/Platform/WebAssembly/VeroScriptWebAssembly run typecheck` per verificare la parità.

```sh
npm --prefix Extensions/Platform/WebAssembly/VeroScriptWebAssembly run generate:declarations
```

## Verifiche di rilascio

L'audit degli artefatti richiede il set completo di moduli interattivo/veloce, le dichiarazioni
generate e il sorgente SDK. I test smoke su browser verificano l'esecuzione headless,
l'input interattivo, il comportamento dell'event loop, l'esecuzione su Web Worker e la terminazione
del worker. I budget di dimensione sono limiti di revisione del rilascio, non limiti ABI.

## Parità di esportazioni e dichiarazioni

L'elenco di esportazioni Emscripten generato deve includere la query sulla capacità dei thread,
le query su lingua e cataloghi, le chiamate di opzioni/contesto dei sorgenti, creazione/esecuzione/distruzione
di programmi compilati, esecuzione interattiva dei programmi e verifica del contesto.
Il binding TypeScript deve rilevare dinamicamente le esportazioni aggiuntive per i programmi compilati
affinché gli artefatti precedenti a tale capacità restino utilizzabili senza inventare operazioni non supportate.

I test su browser devono coprire array di file virtuali presi in prestito, riutilizzo e pulizia
degli handle di programma, stato nuovo a ogni esecuzione del programma, input interattivo mentre
un programma è sospeso, scoperta e selezione della lingua, durata dei puntatori ai risultati e il
ramo della capacità dei thread. Nessuno di questi controlli altera il contratto del linguaggio o
della versione bytecode.

## Spazio di lavoro dello stack interattivo

Il motore interattivo alloca uno stack di salvataggio Asyncify da 1 MiB dall'heap Wasm quando l'esecuzione si sospende e lo libera dopo il ripristino dell'esecuzione. Ciò supporta le attese di input all'interno di chiamate annidate a metodi associati (bound method). La rientranza nativa profonda rimane soggetta allo stack di chiamata dell'host. Il motore veloce non dispone di uno spazio di lavoro Asyncify.

Lo stack di salvataggio è separato dallo stack C/C++ da 16 MiB e conserva i frame nativi quando i metodi associati rientrano nella VM. I gate di rilascio sospendono e ripristinano due volte 32 chiamate annidate a metodi associati nell'esecuzione da sorgente e da programma compilato sia con `vm` sia con `mixed`. Verificano inoltre che il Core rifiuti 128 rientranze native annidate con `diag.call_stack_overflow` prima di richiedere l'input, per poi rieseguire con successo lo stesso programma con annidamento inferiore in Node e Chromium.

<!-- docs-navigation -->

---

[Documentazione per sviluppatori](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/it-IT/index.md)

Lingua: [en-US](../en-US/build-and-artifacts.md) · [de-DE](../de-DE/build-and-artifacts.md) · [es-ES](../es-ES/build-and-artifacts.md) · [fr-FR](../fr-FR/build-and-artifacts.md) · [it-IT](build-and-artifacts.md) · [ja-JP](../ja-JP/build-and-artifacts.md) · [ko-KR](../ko-KR/build-and-artifacts.md) · [pt-BR](../pt-BR/build-and-artifacts.md) · [ru-RU](../ru-RU/build-and-artifacts.md) · [zh-CN](../zh-CN/build-and-artifacts.md) · [zh-TW](../zh-TW/build-and-artifacts.md)
