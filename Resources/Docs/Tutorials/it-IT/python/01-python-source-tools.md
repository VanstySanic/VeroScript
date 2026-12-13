# 01: Costruire una pipeline di strumenti sorgente Python

Prerequisiti: installare pacchetti corrispondenti di Python Frontend, BindGen e Transpiler e rendere disponibile `veroscript`. Lavorare in una directory scrivibile contenente i file tipizzati supportati `host_api.py`, `app.py`, `package/models.py` e `package/service.py`. Sostituire coerentemente i propri percorsi. Il binding a runtime richiede inoltre una Session dell'SDK Python configurata; vedere la [guida dell'SDK Python](../../../../../Extensions/Language/Python/Resources/Docs/User/it-IT/index.md).

In questo tutorial farai passare un piccolo modulo Python tipizzato attraverso i tre strumenti a tempo di compilazione: frontend, BindGen e transpiler. Il risultato è un AST delle dichiarazioni per l'ispezione, un Catalog di binding host e codice sorgente VeroScript validato.

## Passaggio 1: analizzare le dichiarazioni

Partire da un modulo tipizzato come `host_api.py`. Analizzarlo senza importare né eseguire il modulo:

```powershell
python -m veroscript_python_frontend host_api.py -o generated/host.python-ast.json
```

Aprire il JSON e identificare nome del modulo, funzioni pubbliche, classi, campi e posizioni sorgente. Un errore di parsing è un problema del modello sorgente, non un errore a runtime.

## Passaggio 2: generare un contratto host

Creare un Catalog e un riferimento leggibile dallo stesso input:

```powershell
python -m veroscript_python_bindgen host_api.py `
  --catalog generated/bindings.json `
  --api-reference generated/host.vs.txt `
  --validate --veroscript veroscript
```

Leggere il riferimento generato, quindi confrontare una funzione del Catalog con il chiamabile Python che l'host registrerà. Il Catalog non esegue il chiamabile e non sostituisce il codice di registrazione dell'host.

## Passaggio 3: convertire il sorgente Python

Convertire un modulo applicativo tipizzato in VeroScript e conservare la source map:

```powershell
python -m veroscript_python_transpiler app.py `
  -o generated/app.vs `
  --source-map generated/app.vs.map.json `
  --veroscript veroscript
```

Eseguire `veroscript --check generated/app.vs` prima di integrare l'output. Il transpiler rifiuta intenzionalmente le funzionalità Python la cui semantica di interi, importazioni, proprietà, async o riflessione non può essere preservata.

## Passaggio 4: usare la modalità progetto

Quando i moduli si importano a vicenda, passare tutti gli input insieme:

```powershell
python -m veroscript_python_bindgen package/models.py package/service.py `
  --project-root . --output-dir generated/bindings `
  --validate --veroscript veroscript

python -m veroscript_python_transpiler package/models.py package/service.py `
  --project-root . --output-dir generated/veroscript `
  --veroscript veroscript
```

Conservare manifest e source map generati insieme agli output corrispondenti. Non mescolare artefatti provenienti da insiemi di input diversi.

A runtime, importare i moduli sotto il controllo dell'applicazione e associare il catalogo unificato in un'unica operazione:

Il frammento di binding presuppone che `session` sia una Session configurata esistente, che `models` e `service` siano oggetti modulo `package.models`/`package.service` importati esplicitamente e che `project_bindings` sia la mappatura analizzata da `generated/bindings/bindings.json` o il risultato di `generate_binding_project`. Gli strumenti sorgente non importano questi moduli al posto dell'utente.

```python
from veroscript_python_bindgen import bind_modules

bind_modules(session, (models, service), project_bindings)
```

L'helper verifica la copertura dei moduli prima di modificare la sessione e registra tutti i tipi del progetto prima di collegare i membri che si riferiscono oltre i confini di modulo.

## Passaggio 5: verificare binding e valori a runtime

Usare `IntEnum` o `IntFlag` per un enum che verrà registrato a runtime; `enum.Enum` semplice viene rifiutato. I nomi dei membri enum e i valori interi a runtime devono corrispondere esattamente al Catalog generato. Analogamente, un metodo di istanza del Catalog deve restare un metodo di istanza al momento del binding del modulo, e una voce `staticMethod` deve restare statica o basata su classe.

L'adattatore di valori rappresenta ora esplicitamente il null dello script:

```Python
from veroscript import Value

missing = Value(None)
urgent = Value.priority_queue("int", [3, 1, 2])
```

Assegnare `None` a un valore tipizzato non nullabile solleva `TypeError`. Mantenere questi controlli nella suite di test dell'host affinché un Catalog e il suo modulo runtime non possano divergere.

## Esercizi

1. Aggiungere un `IntEnum` a `host_api.py`. Ripetere il passaggio 2 e verificare nomi e valori dei membri nel Catalog.
2. Aggiungere una nuova assegnazione locale come `local_score = 1` dentro una funzione in `app.py`. Ripetere il passaggio 3 e confermare che il Transpiler segnali un'annotazione di tipo mancante. Cambiarla in `local_score: int = 1` e rieseguire lo stesso comando.
3. Creare un'importazione tra moduli, eseguire la modalità progetto e ispezionare entrambi i manifest.
4. Caricare il Catalog generato in un host Python e verificare che l'implementazione registrata corrisponda alla firma generata.

Successivamente, leggere [Python AOT](../../../../../Extensions/Language/Python/Resources/Docs/User/it-IT/aot.md) se l'artefatto finale deve essere Python autonomo anziché sorgente VeroScript.

<!-- docs-navigation -->

---

[Tutorial](../index.md)

Lingua: [en-US](../../en-US/python/01-python-source-tools.md) · [de-DE](../../de-DE/python/01-python-source-tools.md) · [es-ES](../../es-ES/python/01-python-source-tools.md) · [fr-FR](../../fr-FR/python/01-python-source-tools.md) · [it-IT](01-python-source-tools.md) · [ja-JP](../../ja-JP/python/01-python-source-tools.md) · [ko-KR](../../ko-KR/python/01-python-source-tools.md) · [pt-BR](../../pt-BR/python/01-python-source-tools.md) · [ru-RU](../../ru-RU/python/01-python-source-tools.md) · [zh-CN](../../zh-CN/python/01-python-source-tools.md) · [zh-TW](../../zh-TW/python/01-python-source-tools.md)
