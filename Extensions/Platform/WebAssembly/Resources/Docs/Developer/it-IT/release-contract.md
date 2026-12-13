# ABI WebAssembly, artefatti e contratto di rilascio

## Tre superfici pubbliche

`VeroScriptWebAssembly.h` è la facciata C++, `VeroScriptWebAssemblyC.h` è la C ABI WebAssembly e il wrapper TypeScript con le dichiarazioni forma l'SDK browser. Mantieni coerenti tra queste superfici i campi comuni dei risultati, i nomi dei backend, i tag di lingua e il comportamento di input. La separata ABI Interop nativa non definisce l'ABI WebAssembly.

## Nomi e compatibilità

Usa il modulo e il target CMake `VeroScriptWebAssembly`, il namespace C++ `VeroScript::WebAssembly` e il punto di ingresso TypeScript `veroscript-webassembly.ts`. L'archivio SDK è `VeroScriptWebAssemblySDK`; l'installer è `VeroScriptWebAssemblyInstaller`. Preserva i nomi C ABI `vero_web_*`, `VeroWeb*` e `VERO_WEB_*` alla versione ABI `0.1.1`. Il profilo installer `web`, il componente `web-sdk` e l'ID prodotto `dev.veroscript.web` identificano i record di installazione esistenti.

## Artefatti e verifica di rilascio

Pubblica il set completo di otto file: coppie `.mjs`/`.wasm` interattiva e veloce, wrapper `.ts`/`.d.ts` ed entrambe le dichiarazioni `.d.mts` del motore. I file della libreria standard e di localizzazione sono incorporati nel filesystem virtuale. Esegui il type-check dei binding e delle dichiarazioni, verifica l'inventario completo e testa l'SDK generato in Chromium headless, inclusi input interattivo, Web Worker e terminazione dei Worker. L'audit degli artefatti impone budget di download Release di 17 MiB per il Wasm interattivo e 11 MiB + 64 KiB per il Wasm veloce. Questi sono limiti di rilascio, non limiti ABI; superare una sola verifica sui sorgenti non attesta l'accettazione su browser.

La baseline attuale include tipi numerici esatti e ambiti di tipo annidati, locali e generici.

Il prodotto Web assembla staticamente `VeroScriptBytecodeVm`. Verifiche dei sorgenti, estensioni del compilatore, esecuzioni dirette e programmi riutilizzabili usano questo interprete selezionato esplicitamente.

Entrambi i motori Wasm supportano catture inizializzate, closure `mutable` e variabili locali `static` tramite il Core. Le catture per valore sono in sola lettura per impostazione predefinita; i valori funzione copiati condividono il proprio ambiente, mentre una nuova valutazione di lambda crea un nuovo ambiente. Le variabili locali statiche si inizializzano al primo utilizzo e riprovano in caso di errore di inizializzazione. Ogni esecuzione del programma riparte da zero, incluse le sue variabili locali statiche; questo vale anche per le esecuzioni interattive. La Web ABI e l'API TypeScript rimangono invariate.

## ABI e localizzazione

Versione semantica del runtime, versione ABI WebAssembly, versione bytecode, flag di capacità e lingua selezionata sono valori separati. Scopri i tag di catalogo BCP 47 disponibili a runtime. Non tradurre identificatori API, campi di protocollo, ID diagnostici o versioni, e non derivare il comportamento da un numero fisso di lingue.

## Capacità di programma e input

Mantieni allineate esportazioni C ABI, dichiarazioni TypeScript e rilevamento delle capacità. Il supporto compile-once richiede le esportazioni compile, run e destroy; l'esecuzione interattiva dei programmi richiede inoltre l'esportazione interattiva Asyncify. Un'esportazione aggiuntiva assente significa che la capacità non è disponibile; non fabbricare mai un handle di programma.

Gli array di contesto dei sorgenti contengono un numero corrispondente di percorsi e sorgenti UTF-8, presi in prestito solo per la durata della chiamata. Gli handle di programma appartengono al runtime che li ha creati e non possono essere spostati tra istanze di runtime. Il JSON del risultato trasporta diagnostica, output, policy backend richiesta, tempi e contatori JIT. La verifica di rilascio deve coprire riutilizzo degli handle, stato nuovo a ogni esecuzione, distruzione, sospensione interattiva e selezione della lingua.

<a id="web-execution-policy"></a>

I moduli pubblicati non selezionano alcun backend JIT. `vm` interpreta il bytecode; `mixed` rimane l'impostazione predefinita ed esegue anch'esso tramite la VM. `jit` restituisce la diagnostica strutturata `diag.jit_execution_requires_an_explicitly_selected_backend_file_directory_or_factory` prima di eseguire gli inizializzatori dell'applicazione o `main`, o prima di richiedere input. I livelli di esecuzione JIT nativi appartengono a `Modules/Execution/VeroScriptAsmJit`; i moduli Web non includono né caricano dinamicamente tale backend JIT. I chiamanti esistenti che usavano `jit` devono selezionare `vm` o `mixed`. I nomi delle policy e gli ID C ABI rimangono stabili; `result.backend` registra la policy richiesta e tutti i contatori JIT sono zero.

<!-- docs-navigation -->

---

[Documentazione per sviluppatori](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/it-IT/index.md)

Lingua: [en-US](../en-US/release-contract.md) · [de-DE](../de-DE/release-contract.md) · [es-ES](../es-ES/release-contract.md) · [fr-FR](../fr-FR/release-contract.md) · [it-IT](release-contract.md) · [ja-JP](../ja-JP/release-contract.md) · [ko-KR](../ko-KR/release-contract.md) · [pt-BR](../pt-BR/release-contract.md) · [ru-RU](../ru-RU/release-contract.md) · [zh-CN](../zh-CN/release-contract.md) · [zh-TW](../zh-TW/release-contract.md)
