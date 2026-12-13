# C# BindGen

`VeroScriptCSharpBindGen` consuma il modello semantico del frontend C# ed emette metadati Binding Catalog v1. Gli output opzionali sono la registrazione live senza reflection per `VeroScriptCSharp`, un riferimento API e un bridge AOT per i programmi C# generati.

## Scelta degli output

La CLI richiede `--catalog`. `--registration`, `--aot-bridge`, `--api-reference` e `--api-reference-dir` selezionano output aggiuntivi; ometti le opzioni di registrazione e bridge per la generazione di soli metadati. Un Catalog descrive il contratto di binding e non installa callback eseguibili. Compila la registrazione live con `VeroScript.CSharp`. Compila il bridge AOT con le dichiarazioni gestite originali e il programma C# generato; quel percorso usa chiamate dirette senza reflection o `VeroScriptInterop`.

La libreria ha valori predefiniti diversi: `CSharpBindGenOptions.EmitRegistrationSource` ed `EmitApiReference` sono `true`, mentre `EmitAotBridgeSource` è `false`. Per generare metadati senza alcuno degli adattatori eseguibili, imposta esplicitamente sia `EmitRegistrationSource=false` sia `EmitAotBridgeSource=false`. Una limitazione di un adattatore opzionale non rende automaticamente non supportati i metadati del Catalog corrispondenti.

## Regole di input condivise

Per impostazione predefinita vengono considerati classi, struct, enum pubblici e membri pubblici. `--require-attribute` seleziona i tipi contrassegnati con `[VeroScriptBinding]`; `[VeroScriptIgnore]` esclude le dichiarazioni. Tipi o membri host generici, async, puntatori, tipi nullable o delegati, parametri opzionali o `params`, operatori, ritorni per riferimento, campi per riferimento, indexer, membri required e overload non rappresentabili vengono rifiutati. I costruttori delle classi astratte vengono omessi. Ulteriori restrizioni specifiche per l'output sono descritte di seguito.

### Chiavi dei contenitori

Le chiavi delle mappe e delle mappe ordinate, così come gli elementi degli
insiemi, possono essere `sbyte`, `int`, `uint`, `long`, `ulong`, `string` o un
enum dichiarato. `sbyte` viene mappato al tipo `char` a 8 bit con segno di
VeroScript; altre forme di chiave falliscono prima che un Binding Catalog
raggiunga l'importer runtime.

## Limiti della registrazione live

I contenitori generati live sono array/liste, mappe, insiemi, code o stack a un solo livello con elementi scalari, stringa o enum dichiarati. Le chiavi delle mappe e gli elementi degli insiemi devono inoltre soddisfare le regole sulle chiavi indicate sopra. I contenitori annidati e gli elementi di tipo oggetto host non sono supportati da questo generatore. Multi-mappe, multi-insiemi, code di priorità e deque richiedono l'API dei valori dell'SDK o un wrapper host esplicito.

La registrazione live rifiuta campi, proprietà e metodi statici di tipo contenitore con `VSCB3004`. Rifiuta inoltre le struct che espongono campi di istanza pubblici, proprietà o metodi non costruttori con `VSCB3001`, inclusi i membri di istanza di sola lettura. Queste sono restrizioni del generatore live: la generazione di soli metadati e il bridge AOT hanno controlli propri. Il bridge AOT rifiuta i metodi di istanza pubblici delle struct, i campi di istanza scrivibili e i setter pubblici ordinari con `VSCB3006`, perché non può preservare la riscrittura sul ricevitore boxed; consulta [C# AOT](aot.md).

## Comando per file singolo

```powershell
veroscript-csharp-bindgen HostApi.cs `
  --catalog generated/bindings.json `
  --registration generated/Bindings.g.cs `
  --aot-bridge generated/Bindings.Aot.g.cs `
  --api-reference generated/Bindings.vs.txt
```

## Comando per progetto e output

```powershell
veroscript-csharp-bindgen Models/A.cs Models/B.cs `
  --catalog generated/bindings.json `
  --registration generated/Bindings.g.cs `
  --aot-bridge generated/Bindings.Aot.g.cs `
  --api-reference-dir generated/api `
  --manifest generated/bindings.manifest.json
```

La modalità progetto unisce le dichiarazioni parziali, assegna riferimenti stabili agli input e prepara tutti gli output selezionati prima della sostituzione. Un errore di generazione lascia intatti gli output esistenti; un errore di scrittura attiva un ripristino best-effort. `--reference` è ripetibile. `--language-version` seleziona la versione della sintassi C# e per impostazione predefinita è `latest`. `--api-reference` e `--api-reference-dir` sono mutualmente esclusivi. Per combinare i file di riferimento API con `--manifest`, usa `--api-reference-dir`; `--manifest` da solo non richiede l'output di riferimento API.

## Confini di esecuzione

I callback live possono essere eseguiti contemporaneamente sui worker della VM; sincronizza lo stato condiviso dell'host. Il bridge AOT chiama direttamente le dichiarazioni gestite. Mantieni insieme il Catalog, il bridge, le dichiarazioni originali e il programma generato provenienti dalla stessa generazione.

## Confini dei contenitori generati

I metadati del Binding Catalog possono descrivere mappe ordinate. La registrazione live rifiuta `SortedDictionary<TKey, TValue>` con `VSCB3002` e il bridge AOT generato lo rifiuta con `VSCB3003`; usa un wrapper host esplicito per l'integrazione eseguibile. Il marshalling live dei contenitori crea istantanee gestite: solo i parametri `ref`/`out` vengono riscritti dopo un callback riuscito. Le mutazioni sui contenitori passati per valore non aggiornano il contenitore dello script. I bridge AOT passano direttamente i contenitori gestiti supportati e ne preservano l'identità di oggetto.

## Percorsi di output collegati

Su Windows, gli alias di percorso `\\?\`, `\\.\` e volume GUID vengono confrontati in base alla loro posizione finale nel filesystem. Questi alias non possono aggirare gli stessi controlli; i percorsi di output distinti rimangono supportati.

Le CLI di BindGen e Transpiler risolvono i collegamenti di directory e file esistenti prima di preparare l'output. I percorsi attraverso symlink o junction di Windows non possono sovrascrivere un sorgente di input o nominare due volte lo stesso output. Gli output distinti all'interno di directory collegate rimangono supportati.

Le classi host astratte mantengono i metodi supportati e le istanze restituite dalle factory; i loro costruttori vengono omessi dal Catalog, dalla registrazione live e dal bridge AOT. I tipi annidati che dipendono da un tipo esterno generico vengono rifiutati con `VSCB1001`, incluse le esportazioni selezionate tramite attributo.

I parametri AOT `ref`, `out`, `in` e `ref readonly` preservano l'archiviazione condivisa per scalari direttamente compatibili e contenitori supportati. I parametri per riferimento che richiedono la conversione della rappresentazione di stringa, carattere, enum o oggetto host falliscono con `VSCB3007`; genera il Catalog con `EmitRegistrationSource=false` ed `EmitAotBridgeSource=false` per fornire un bridge parziale esplicito.

## Collisioni dei nomi di output

I nomi dei riferimenti API di BindGen vengono confrontati senza distinzione tra maiuscole e minuscole su ogni host. Gli input con lo stesso stem ricevono hash di percorso stabili; qualsiasi collisione residua riceve un suffisso numerico. L'allocazione segue l'ordine dei percorsi di input, quindi riordinare l'elenco di input non cambia questi nomi. Usa i record dei riferimenti API restituiti o il manifest per individuare i file `.api.vs.txt` generati.

<a id="binding-marker-attributes"></a>

Gli attributi marker appartengono alle dichiarazioni di input; l'SDK non inietta le loro definizioni. Le opzioni della libreria usano per impostazione predefinita `BindingAttributeName="VeroScriptBindingAttribute"` e `IgnoreAttributeName="VeroScriptIgnoreAttribute"` e possono selezionare nomi equivalenti. La registrazione live generata usa per impostazione predefinita `VeroScript.GeneratedBindings.VeroScriptCSharpBindings`; `RegistrationNamespace` e `RegistrationClassName` la personalizzano. Questi nomi non abilitano la registrazione quando tale output è disabilitato.

<!-- docs-navigation -->

---

[Documentazione utente](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../en-US/bindgen.md) · [de-DE](../de-DE/bindgen.md) · [es-ES](../es-ES/bindgen.md) · [fr-FR](../fr-FR/bindgen.md) · [it-IT](bindgen.md) · [ja-JP](../ja-JP/bindgen.md) · [ko-KR](../ko-KR/bindgen.md) · [pt-BR](../pt-BR/bindgen.md) · [ru-RU](../ru-RU/bindgen.md) · [zh-CN](../zh-CN/bindgen.md) · [zh-TW](../zh-TW/bindgen.md)
