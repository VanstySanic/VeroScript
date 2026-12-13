# Python BindGen

`VeroScriptPythonBindGen` converte le dichiarazioni dal sottoinsieme Python
tipizzato supportato in JSON Binding Catalog v1. Legge il sorgente
staticamente; non importa moduli, non esegue decoratori e non costruisce
oggetti Python. Il catalogo descrive una superficie host e non è
un'implementazione runtime.

## Dichiarazioni supportate

La superficie di binding iniziale include funzioni pubbliche, classi,
dataclass, enum `IntEnum` e `IntFlag`, campi di istanza annotati, costruttori,
metodi di istanza/statici/di classe e proprietà. Le classi Python e le
dataclass sono rappresentate come classi host perché le istanze Python hanno
semantica di riferimento. I campi annotati producono un getter live e, salvo
disabilitazione nella definizione generata, un setter di proprietà.

Firme dinamiche o non tipizzate, variadici, argomenti predefiniti, variabili
globali di modulo, ereditarietà non supportata e annotazioni di tipo non
rappresentabili falliscono in modo sicuro (fail closed). Il catalogo generato
deve contenere ogni enum referenziato e i relativi valori sottostanti. A
runtime, `bind_module` e `bind_modules` richiedono che la classe enum fornita
derivi da `IntEnum` o `IntFlag`; una semplice `Enum` viene rifiutata. I membri
e i valori interi dell'enum a runtime devono corrispondere esattamente al
catalogo. Anche i descrittori dei membri devono corrispondere al catalogo: un
metodo di istanza deve rimanere un metodo di istanza e una dichiarazione
`staticMethod` deve rimanere un metodo statico o di classe. Dichiarazioni
obsolete o non corrispondenti falliscono prima che la sessione venga modificata.

L'implementazione runtime viene registrata separatamente tramite le API host di
`VeroScriptPython`.

## Comando per file singolo

```powershell
python -m veroscript_python_bindgen host_api.py `
  --module-name host `
  --catalog host.bindings.json `
  --api-reference host.vs.txt `
  --validate `
  --veroscript veroscript
```

`--validate` richiede alla CLI di VeroScript di validare il catalogo generato.
`--api-reference` emette un riferimento leggibile per le persone; non viene
compilato come implementazione. Il catalogo è comunque richiesto anche quando
viene richiesto solo un riferimento. `--timeout <seconds>` limita la
validazione esterna e deve essere un numero finito positivo.

## Comando per progetto

```powershell
python -m veroscript_python_bindgen package/models.py package/service.py `
  --project-root . `
  --output-dir generated/bindings `
  --validate `
  --veroscript veroscript
```

`--output-dir` seleziona la modalità progetto, anche per un singolo input. Più input la richiedono obbligatoriamente. `--project-root` e `--manifest` sono validi solo in modalità progetto; `--manifest` sovrascrive il percorso di output del manifest. La modalità progetto non può essere combinata con `--catalog`, `--api-reference` o `--module-name`. Gli output vengono preparati insieme in staging con rollback best-effort; conserva il manifest con il catalogo e i riferimenti corrispondenti.

La modalità progetto emette un unico `bindings.json` unificato, un riferimento
API per input e `bindgen.manifest.json` usando scritture in staging con
rollback best-effort. I riferimenti tipizzati tra moduli vengono risolti
rispetto al set di dichiarazioni unificato prima della validazione del catalogo.
Usa il manifest con gli stessi file generati; non trattare i riferimenti per
singolo input come cataloghi separati.

## Confine della libreria e fiducia

L'API della libreria include `generate_bindings`,
`generate_bindings_from_source`, `generate_bindings_from_file`,
`generate_binding_project`, `validate_catalog`, `bind_module` e `bind_modules`.
I due helper di binding richiedono moduli che l'applicazione ha importato
esplicitamente; BindGen non importa mai gli input analizzati. Usa `bind_module`
per un singolo modulo sorgente e `bind_modules` per un catalogo di progetto
unificato. Il binding di progetto verifica che ogni proprietario nel catalogo
abbia un modulo fornito, quindi registra tutti i tipi host prima delle firme
dei membri tra moduli. Usa la diagnostica restituita prima di pubblicare gli
artefatti. Un catalogo può esporre nomi sintatticamente validi ma comunque
fallire a runtime se il modulo fornito non fornisce l'implementazione
corrispondente. `bind_module` e `bind_modules` non importano moduli al posto
tuo: importa i moduli esatti nell'applicazione, quindi collegali esplicitamente.
`bind_modules` verifica la copertura completa del progetto prima di modificare
la sessione.

Quando più moduli di progetto dichiarano lo stesso nome di tipo, usa annotazioni
qualificate come `models.Item`. I nomi nudi ambigui vengono rifiutati, inclusi i
nomi di alias scalari come `Int8`. I tipi dichiarati nel modulo corrente hanno
la precedenza sugli alias foglia del progetto e sugli alias scalari.

<!-- docs-navigation -->

---

[Documentazione utente](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../en-US/bindgen.md) · [de-DE](../de-DE/bindgen.md) · [es-ES](../es-ES/bindgen.md) · [fr-FR](../fr-FR/bindgen.md) · [it-IT](bindgen.md) · [ja-JP](../ja-JP/bindgen.md) · [ko-KR](../ko-KR/bindgen.md) · [pt-BR](../pt-BR/bindgen.md) · [ru-RU](../ru-RU/bindgen.md) · [zh-CN](../zh-CN/bindgen.md) · [zh-TW](../zh-TW/bindgen.md)
