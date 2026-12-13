# Compilare una libreria e un'applicazione

Prerequisiti: una CLI corrispondente con i servizi Build e Application, spazio di archiviazione scrivibile e l'esempio `hello` distribuito. Questa attività usa solo contenuto script; non sono richiesti installazione di provider nativi né servizi di rete.

Sostituire `/absolute/hello` con un percorso assoluto sul proprio sistema; su Windows, ad esempio, `C:/work/hello`.

1. Usare il collegamento del manifest per individuare l'esempio `hello`, quindi copiare l'intera directory dell'esempio nel percorso assoluto scrivibile scelto. Mantenere `src` e `package`. Ispezionare prima il piano, poi compilare il target `application` con il profilo `release`. La build include automaticamente la dipendenza libreria.

   [veroscript-build.json](../../../../../VeroScriptBuild/Resources/Examples/hello/veroscript-build.json)

```sh
veroscript build --path /absolute/hello --profile release --target application --plan --json
veroscript build --path /absolute/hello --profile release --target application
veroscript /absolute/hello/dist/release/portable/application/sample.vsapp
```

2. Il piano riporta il grafo delle dipendenze senza eseguire passaggi personalizzati. Una build riuscita crea `dist/release/portable/application/sample.vsapp` e l'artefatto libreria. Eseguire l'app stampa `result: 42` e restituisce `0`. Un piano o una build falliti devono essere corretti prima dell'esecuzione; la sola generazione non stabilisce il successo dell'esecuzione.

3. Modificare la risposta della libreria in `43`, ottenere un nuovo piano e ricompilare. L'output atteso diventa `result: 43`. Non modificare il contenitore generato; mantenere sorgenti e configurazione di build come input.

[Build](../../../../../VeroScriptBuild/Resources/Docs/User/it-IT/index.md) · [Application](../../../../../VeroScriptApplication/Resources/Docs/User/it-IT/index.md)

## Input sorgente

- [veroscript-build.json](../../../../../VeroScriptBuild/Resources/Examples/hello/veroscript-build.json)
- [src/main.vs](../../../../../VeroScriptBuild/Resources/Examples/hello/src/main.vs)
- [src/library.vs](../../../../../VeroScriptBuild/Resources/Examples/hello/src/library.vs)
- [package/veroscript-package.json](../../../../../VeroScriptBuild/Resources/Examples/hello/package/veroscript-package.json)
- [package/scripts/library.vs](../../../../../VeroScriptBuild/Resources/Examples/hello/package/scripts/library.vs)

## Flusso di lavoro con dipendenze esterne bloccate

Per impacchettare un'applicazione desktop le cui dipendenze si installano al primo avvio da un manifest bloccato:

1. Usare un target concreto non portatile (`"platform": "host"`) in `veroscript-build.json`, mantenere `veroscript-project.json` e `veroscript.lock` nella radice del progetto e aggiungere un target bundle con `"environment": {"mode": "external", "provision": "locked"}`.
2. Compilare il bundle (`veroscript build --path /absolute/project`).
3. Verificare il comportamento in sola lettura prima del primo avvio (`--check` e `--no-install` escono con codice diverso da zero senza creare `--application-data-root`), poi eseguire avvio a freddo, avvio a caldo ed esportazione manuale per Runtime puramente consumer:

```sh
veroscript-runtime --check --offline --application-data-root /absolute/data-root /absolute/ext-locked.vsapp
veroscript-runtime --offline --application-data-root /absolute/data-root /absolute/ext-locked.vsapp -- arg1
veroscript-runtime --offline --no-install --application-data-root /absolute/data-root /absolute/ext-locked.vsapp -- arg1
veroscript-runtime --check --offline --application-data-root /absolute/data-root /absolute/ext-locked.vsapp

# Pure-consumer Runtime manual export:
veroscript-runtime --export-dependencies /absolute/export-dir /absolute/ext-locked.vsapp
veroscript install --path /absolute/export-dir --locked --offline
veroscript-runtime --path /absolute/export-dir /absolute/ext-locked.vsapp -- arg1
```

Risultati attesi: il primo `--check` esce con codice diverso da zero senza scrivere `/absolute/data-root`; l'avvio a freddo esegue il provisioning dell'ambiente bloccato esatto ed esegue l'app; l'avvio a caldo e il secondo `--check` riescono senza reinstallare; `--export-dependencies` scrive `veroscript-project.json` e `veroscript.lock` per l'installazione bloccata offline.

<!-- docs-navigation -->

---

[Tutorial](../index.md)

Lingua: [en-US](../../en-US/toolchain/23-application-build.md) · [de-DE](../../de-DE/toolchain/23-application-build.md) · [es-ES](../../es-ES/toolchain/23-application-build.md) · [fr-FR](../../fr-FR/toolchain/23-application-build.md) · [it-IT](23-application-build.md) · [ja-JP](../../ja-JP/toolchain/23-application-build.md) · [ko-KR](../../ko-KR/toolchain/23-application-build.md) · [pt-BR](../../pt-BR/toolchain/23-application-build.md) · [ru-RU](../../ru-RU/toolchain/23-application-build.md) · [zh-CN](../../zh-CN/toolchain/23-application-build.md) · [zh-TW](../../zh-TW/toolchain/23-application-build.md)
