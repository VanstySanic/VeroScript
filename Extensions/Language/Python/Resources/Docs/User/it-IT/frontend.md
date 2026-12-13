# Frontend Python

`VeroScriptPythonFrontend` è il frontend statico delle dichiarazioni condiviso
dal generatore di binding Python e dal transpiler da Python a VeroScript.
Analizza sorgenti Python tipizzati senza importare o eseguire il modulo di input
ed emette un modello di dichiarazioni stabile di proprietà di VeroScript.

## Confine e superficie supportata

Il frontend registra posizioni nel sorgente, informazioni su moduli e
importazioni, funzioni tipizzate, classi, dataclass, enum interi, campi
annotati, parametri, decoratori, documentazione e annotazioni di tipo
normalizzate. Preserva inoltre i nomi qualificati e il layout dei moduli
relativo al progetto.

L'input accettato è deliberatamente più ristretto rispetto a Python. Esecuzione
top-level, istruzioni eseguibili non supportate, istruzioni annidate nel corpo
delle classi, tipi dinamici o non risolti e costrutti la cui semantica non può
essere rappresentata dagli strumenti VeroScript downstream producono
diagnostica. L'input non viene mai importato, quindi il parsing non ha effetti
collaterali applicativi.

## Comando per file singolo

```powershell
python -m veroscript_python_frontend input.py -o input.python-ast.json
```

Usa `--module-name` quando il nome logico del modulo del file sorgente deve
essere esplicito. `--lang` seleziona la lingua della diagnostica e `--version`
stampa la versione dello strumento. L'output è UTF-8 e viene sostituito solo
dopo un parsing riuscito.

## Comando per progetto

```powershell
python -m veroscript_python_frontend package/models.py package/service.py `
  --project-root . --output-dir generated/frontend
```

La modalità progetto analizza tutti gli input come un unico set di
dichiarazioni, preserva il layout dei pacchetti, risolve le dichiarazioni tra
file e scrive un file `*.python-ast.json` per input più
`frontend.manifest.json`. Input duplicati, nomi di modulo duplicati e file al
di fuori di `--project-root` falliscono prima che qualsiasi output venga
sostituito. `--output-dir` non può essere combinato con `-o` o `--module-name`.

## Confine della libreria

L'API Python espone `parse_source`, `parse_file` e `parse_files` insieme ai
record di dichiarazione e diagnostica. Usa il frontend quando un altro strumento
necessita della struttura; usa BindGen quando il risultato deve diventare un
catalogo di binding host, oppure Transpiler quando il sorgente stesso deve
diventare VeroScript.

La diagnostica preserva le posizioni nel sorgente e i codici diagnostici
stabili. La localizzazione usa i cataloghi VeroScript quando disponibili e
ricade sul testo inglese autorevole.

## Fallback della diagnostica

Usa `--lang` per scegliere la lingua della diagnostica; sovrascrive `VERO_LANG` e la locale di sistema. I messaggi tradotti mancanti o non utilizzabili ricadono sull'inglese. I codici diagnostici e le posizioni nel sorgente rimangono identici in ogni lingua.

`--lang` si applica ai messaggi degli strumenti supportati dai cataloghi VeroScript. Non traduce la guida di `argparse` o gli errori del parser degli argomenti, né il testo inoltrato da Python, dal sistema operativo o da un compilatore esterno; questi mantengono il proprio comportamento linguistico.

<!-- docs-navigation -->

---

[Documentazione utente](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../en-US/frontend.md) · [de-DE](../de-DE/frontend.md) · [es-ES](../es-ES/frontend.md) · [fr-FR](../fr-FR/frontend.md) · [it-IT](frontend.md) · [ja-JP](../ja-JP/frontend.md) · [ko-KR](../ko-KR/frontend.md) · [pt-BR](../pt-BR/frontend.md) · [ru-RU](../ru-RU/frontend.md) · [zh-CN](../zh-CN/frontend.md) · [zh-TW](../zh-TW/frontend.md)
