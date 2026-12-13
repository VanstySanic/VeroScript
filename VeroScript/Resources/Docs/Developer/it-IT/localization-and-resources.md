# Risorse di localizzazione e distribuzione

Questa pagina è destinata ai manutentori dei cataloghi e agli autori di build/pacchetti. Per la selezione della lingua, i cataloghi personalizzati e l'utilizzo dell'SDK, consulta [Localizzazione delle diagnostiche](../../User/it-IT/localization.md).

## Proprietà dei sorgenti e distribuzione

I cataloghi sorgente appartengono a ciascun modulo o area sotto `Resources/Localization/<culture>/`. Solo i messaggi utilizzati da più strumenti Python appartengono all'area condivisa Python. Le build e i pacchetti assemblano i cataloghi richiesti dalle rispettive dipendenze nella directory distribuita `localization/`. I pacchetti Runtime/Core SDK includono le dipendenze CLI, Tooling, LSP, DAP e Interop; WebAssembly include i cataloghi core e di integrazione C++; i pacchetti Python includono i cataloghi core, C++, Interop e degli strumenti Python. I cataloghi dell'interfaccia utente IDE e dell'installer rimangono separati.

```text
VeroScript/Resources/Localization/<culture>/
  language.json, runtime.json, shared.json, host-binding.json, memory.json, i18n.json
Extensions/Language/Cpp/VeroScriptCpp/Resources/Localization/<culture>/embedding.json
VeroScriptInterop/Resources/Localization/<culture>/interop.json
VeroScriptTooling/Resources/Localization/<culture>/
  tooling.json, lsp.json, dap.json
Extensions/Language/Python/Resources/Localization/<culture>/python-tools.json
Extensions/Language/Python/VeroScriptPythonFrontend/Resources/Localization/<culture>/python-frontend.json
Extensions/Language/Python/VeroScriptPythonBindGen/Resources/Localization/<culture>/python-bindgen.json
Extensions/Language/Python/VeroScriptPythonTranspiler/Resources/Localization/<culture>/python-transpiler.json
Extensions/Language/Python/VeroScriptPythonAot/Resources/Localization/<culture>/python-aot.json
VeroScriptInstaller/App/Resources/Localization/<culture>/
```

Durante l'esecuzione diretta da un checkout dei sorgenti, il core scopre i propri cataloghi e ciascun modulo SDK o tooling aggiunge la propria directory `Resources/Localization`. I cataloghi caricati esplicitamente e distribuiti rimangono autorevoli; le risorse sorgente non estendono una sostituzione caricata con successo.

## Scoperta dei sorgenti

`VERO_LOCALIZATION_DIR` seleziona una radice di localizzazione completa. Se non è impostata o non può essere caricata, il core tenta le seguenti posizioni in ordine e si ferma al primo albero valido:

1. `localization` accanto all'eseguibile, poi `../assets/localization` relativo alla directory dell'eseguibile;
2. fino a otto antenati della directory dell'eseguibile: la directory `localization` di ciascun antenato, poi i cataloghi core di un modulo sorgente rilevato in quell'antenato o tra i suoi figli immediati del repository;
3. `localization` nella directory di lavoro corrente;
4. scoperta del modulo sorgente nella directory corrente, nel suo genitore e poi nel genitore del genitore; un modulo rilevato contribuisce con `VeroScript/Resources/Localization`.

La scoperta dei sorgenti accetta un modulo contenente `VeroScript/Public/VeroScriptVersion.h`, oppure un repository contenente `CMakeLists.txt` con esattamente uno di tali figli immediati. La directory esterna può essere rinominata; un modulo sorgente mancante o ambiguo viene ignorato. `InitializeModuleFromEnvironment` aggiunge un albero `Resources/Localization` relativo al modulo solo dopo che l'inizializzazione ha selezionato cataloghi sorgente. Gli alberi espliciti o distribuiti caricati con successo mantengono il proprio insieme di risorse.

## Verifiche di rilascio

- Ogni distribuzione deve includere una directory `en-US` completa e valida;
- ogni lingua aggiuntiva richiesta da un rilascio deve essere copiata, incorporata o pacchettizzata con l'host di destinazione;
- i percorsi delle culture tradotte e gli ID messaggio devono essere sottoinsiemi della baseline inglese;
- non usare il vecchio layout orientato al dominio `en.json`/`zh-CN.json`; il formato attuale è `<culture>/<component>.json`;
- gli ID delle diagnostiche sono più stabili del testo visualizzato, quindi host, LSP e DAP devono usare `MessageId` per la logica;
- dopo la pacchettizzazione, verifica l'insieme delle lingue disponibili, il fallback in inglese per le chiavi mancanti e la sostituzione dei segnaposto diagnostici.


## Risorse mobili e localizzazione

L'inventario condiviso dei cataloghi mobili, i percorsi di distribuzione e la procedura di caricamento esplicito sono mantenuti in [Mobile](../../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/Developer/it-IT/index.md#mobile-localization).

La proprietà dei buffer di traduzione, gli errori e la manutenzione delle esportazioni sono specificati in [Interop](../../../../../VeroScriptInterop/Resources/Docs/Developer/it-IT/abi-and-lifetime.md#localization-abi).

<!-- docs-navigation -->

---

[Documentazione sviluppatori](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/it-IT/index.md)

Lingua: [en-US](../en-US/localization-and-resources.md) · [de-DE](../de-DE/localization-and-resources.md) · [es-ES](../es-ES/localization-and-resources.md) · [fr-FR](../fr-FR/localization-and-resources.md) · [it-IT](localization-and-resources.md) · [ja-JP](../ja-JP/localization-and-resources.md) · [ko-KR](../ko-KR/localization-and-resources.md) · [pt-BR](../pt-BR/localization-and-resources.md) · [ru-RU](../ru-RU/localization-and-resources.md) · [zh-CN](../zh-CN/localization-and-resources.md) · [zh-TW](../zh-TW/localization-and-resources.md)
