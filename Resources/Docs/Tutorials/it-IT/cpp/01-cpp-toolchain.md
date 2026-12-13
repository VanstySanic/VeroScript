# 18: Scegliere e usare i moduli della toolchain C++

Questo tutorial completa un flusso di lavoro di integrazione nativa. Deciderai se ti occorre incorporamento, generazione di binding, conversione da C++ a VeroScript oppure AOT, poi eseguirai lo strumento più piccolo che porta a termine il compito.

Prerequisiti: `veroscript`, Cpp BindGen e Transpiler corrispondenti nel percorso di ricerca eseguibili, oltre a una directory di lavoro scrivibile. I percorsi seguenti descrivono i tuoi input: preparare dichiarazioni supportate in `Include/Types.hpp` e `Include/Api.hpp`, definizioni sorgente in `Source/Types.cpp` e `Source/Game.cpp` e un file `script.vs` valido, oppure sostituire ogni percorso con i propri file esistenti. I comandi vengono eseguiti da quella directory di lavoro. I risultati attesi sono un `bindings.json` unificato con riferimenti API e manifest, moduli VeroScript generati con source map e `generated.cpp` per il passaggio AOT; generare questi file non registra callback host a runtime.

## Passaggio 1: scegliere il confine

Usare la [documentazione dell'SDK C++](../../../../../Extensions/Language/Cpp/Resources/Docs/User/it-IT/index.md) come mappa di riferimento:

- usare `VeroScriptCpp` quando un'applicazione C++ possiede una sessione attiva o chiama funzioni script;
- usare `VeroScriptCppBindGen` quando le dichiarazioni C++ sono la sorgente di un catalogo di binding;
- usare `VeroScriptCppTranspiler` quando un sottoinsieme sorgente C++ supportato deve diventare moduli VeroScript;
- usare `VeroScriptCppAot` o `veroscript aot` quando VeroScript deve diventare sorgente C++17 per una build nativa.

Questi strumenti hanno direzioni diverse. BindGen descrive un'API nativa, Transpiler converte il comportamento sorgente e AOT converte VeroScript per la compilazione nativa. Non usare l'uno come sostituto dell'altro.

## Passaggio 2: generare un catalogo di binding

Partire dalle dichiarazioni C++ che fanno parte dell'interfaccia host:

```powershell
VeroScriptCppBindGen Include/Types.hpp Include/Api.hpp `
  --catalog build/bindings.json `
  --api-reference-dir build/api `
  --manifest build/bindings.manifest.json
```

Aprire il catalogo e un riferimento API. Preparare `script.vs` affinché chiami una funzione dichiarata nel catalogo, quindi validare il catalogo e verificare lo script. L'host deve registrare le callback native corrispondenti prima di eseguire lo script.

```powershell
veroscript bindings validate build/bindings.json
veroscript --check --binding-catalog build/bindings.json script.vs
```

Se BindGen segnala una dichiarazione non supportata, mantenere esplicito il confine: adattare l'API C++ o registrare un wrapper intenzionale verso l'host. Non indebolire il catalogo per far sembrare valida una regola di puntatore o proprietà non supportata.

## Passaggio 3: convertire un sottoinsieme sorgente C++ supportato

Quando il sorgente stesso deve diventare VeroScript, eseguire il Transpiler e richiedere una source map:

```powershell
VeroScriptCppTranspiler Source/Types.cpp `
  -o build/Types.vs `
  --source-map build/Types.vs.map.json
```

Per più file, usare la modalità progetto affinché le dichiarazioni vengano analizzate e unite prima del commit dell'output:

```powershell
VeroScriptCppTranspiler Source/Types.cpp Source/Game.cpp `
  --output-dir build/generated `
  --manifest build/generated/transpile.manifest.json
```

Aprire il file `.vs` generato, eseguire `veroscript --check` e ispezionare la source map prima di integrarlo in un workspace. L'output di progetto non è un linker: collisioni di collegamento interno e semantica non supportata di proprietà, puntatori, eccezioni, template o archiviazione restano errori.

## Passaggio 4: generare codice sorgente nativo da VeroScript

Copiare il file autonomo [hello.vs](../../../../../VeroScript/Resources/Scripts/examples/hello.vs) nella directory di lavoro come `aot_input.vs` per questo passaggio.

```powershell
veroscript aot aot_input.vs -o build/generated.cpp
```

Il risultato è sorgente C++17, non un eseguibile. Compilarlo nel progetto host target e verificare durata delle callback, sincronizzazione dell'host e collegamento runtime. Per artefatti sorgente multi-file deterministici, usare l'API programmatica `FCppAotSourceBundle` e mantenere insieme sorgente di ingresso, frammenti generati e manifest.

Le variabili globali di livello superiore e i campi statici di classe generati restano isolati per ciascun worker nativo. AOT inizializza gli accessor globali di ogni worker in ordine di dichiarazione prima di `main`; non usare le globali generate come meccanismo implicito di condivisione tra thread. Usare canali o stato host sincronizzato quando i worker devono scambiare dati.

Quando una lambda membro usa il proprio ricevitore, AOT preserva la semantica del tipo sorgente: un ricevitore classe resta un oggetto attivo trattenuto, mentre un ricevitore struct è uno snapshot per valore. Le lambda annidate preservano il ricevitore già catturato e una lambda senza catture non può usare `this`. C++ AOT rifiuta inoltre una cattura del ricevitore classe dal corpo di un distruttore perché il ricevitore sta già entrando in distruzione.

## Esercizi

1. Generare un catalogo e confrontare una voce del catalogo con la registrazione host.
2. Eseguire il transpiling di due input C++ in modalità progetto e ispezionare i moduli generati e le source map nel manifest.
3. Generare sorgente AOT per uno script che usa un canale, poi documentare quale stato host deve essere sincronizzato quando il codice generato viene eseguito sui worker.

Successivamente, tornare a [Binding host e integrazione di script](../advanced/12-host-bindings.md) per il flusso passo passo di sessione e catalogo. Usare il [riferimento SDK C++](../../../../../Extensions/Language/Cpp/Resources/Docs/User/it-IT/index.md) quando occorre il confine API completo.

<!-- docs-navigation -->

---

[Tutorial](../index.md)

Lingua: [en-US](../../en-US/cpp/01-cpp-toolchain.md) · [de-DE](../../de-DE/cpp/01-cpp-toolchain.md) · [es-ES](../../es-ES/cpp/01-cpp-toolchain.md) · [fr-FR](../../fr-FR/cpp/01-cpp-toolchain.md) · [it-IT](01-cpp-toolchain.md) · [ja-JP](../../ja-JP/cpp/01-cpp-toolchain.md) · [ko-KR](../../ko-KR/cpp/01-cpp-toolchain.md) · [pt-BR](../../pt-BR/cpp/01-cpp-toolchain.md) · [ru-RU](../../ru-RU/cpp/01-cpp-toolchain.md) · [zh-CN](../../zh-CN/cpp/01-cpp-toolchain.md) · [zh-TW](../../zh-TW/cpp/01-cpp-toolchain.md)
