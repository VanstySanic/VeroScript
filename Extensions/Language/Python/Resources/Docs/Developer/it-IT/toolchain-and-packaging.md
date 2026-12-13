# Toolchain e contratto dei pacchetti Python

## Contratto rigoroso degli strumenti statici

Il frontend segnala `PYF0003` quando una classe ripete una dichiarazione di campo, valore enum, proprietà o metodo; è consentito solo il singolo setter di proprietà corrispondente. Il transpiler accetta `None` solo come ritorno di un callable, richiede che ogni costruttore dichiari `-> None`, richiede che il ricevitore di istanza sia un `self` posizionale obbligatorio e accetta solo `@staticmethod` come decoratore di metodo.

Prima del binding a runtime, BindGen valida inoltre l'intero Binding Catalog e gli effettivi callable Python. Rifiuta costruttori duplicati o nomi di membri visibili duplicati, firme di campi/getter/setter non corrispondenti e costruttori, funzioni, metodi e accessor di proprietà la cui forma posizionale obbligatoria non corrisponde esattamente al catalogo. Questi errori non registrano parzialmente binding né sostituiscono artefatti generati.

## Estensione nativa

`VeroScriptPython` è un'estensione CPython, non una distribuzione Python
incorporata. CMake richiede un interprete CPython e `Development.Module` per
Python da 3.11 a 3.15. L'implementazione selezionata deve essere CPython;
un'altra implementazione Python viene rifiutata anziché produrre silenziosamente
un'estensione incompatibile.

L'estensione collega `VeroScriptInterop`, utilizza il suffisso ABI CPython della
piattaforma e colloca la libreria Interop accanto al pacchetto importabile. La
build distribuisce inoltre gli alberi corrispondenti `localization/` e `stdlib/`
accanto al pacchetto in modo che i test e le importazioni locali non richiedano
modifiche globali a PATH o al percorso delle librerie.

## Strumenti e componenti

I pacchetti Frontend, BindGen, Transpiler e Python AOT sono installati come
componenti di strumenti Python. I loro target CMake utilizzano l'interprete
selezionato per i test e installano percorsi site-packages relativi in modo che
un prefisso in staging rimanga rilocabile. Il wheel runtime trasporta
l'estensione nativa, la libreria Interop, i sorgenti Python, le informazioni di
tipo, la libreria standard e gli asset del Catalog.

## Verifica del rilascio

La validazione della distribuzione controlla importabilità, posizionamento della
libreria nativa, concordanza della versione, contenuto del pacchetto,
comportamento di wheel/distribuzione sorgente e matrice di
interpreti/piattaforme supportata. Un pacchetto che funziona solo dall'albero
dei sorgenti del repository non è un artefatto di rilascio valido.

## Pubblicazione della matrice wheel

La pubblicazione completa del pacchetto Python ricava la propria matrice di interpreti da `Extensions/Language/Python/pyproject.toml`: `requires-python` e la selezione `cibuildwheel` devono concordare, coprendo attualmente CPython 3.11–3.15. Prepara tutti e cinque gli interpreti nativi per il sistema operativo e l'architettura di destinazione; il rilevamento utilizza i comandi con versione e il launcher `py` su Windows. La pubblicazione completa su Windows accetta `-PythonExecutables`; su Unix accetta argomenti ripetuti `--python-executable`. `VEROSCRIPT_PYTHON_EXECUTABLES` è un elenco alternativo, separato da `;` su Windows o `:` su Unix. Versioni mancanti, build di debug, interpreti free-threaded e discrepanze di architettura fanno fallire il controllo preliminare; gli interpreti non vengono installati automaticamente.

Esegui quanto segue dalla radice del repository per verificare il set di interpreti Windows x64 senza compilare. Seleziona il target corrispondente all'host nativo; il punto di ingresso standalone accetta argomenti ripetuti `--python` per percorsi espliciti.

```text
python Resources/Tools/Packaging/build-veroscript-python-wheels.py --target win-x64 --check-interpreters
```

La pipeline crea un'unica distribuzione sorgente e compila ciascun wheel da essa in una directory sorgente/build separata. Ogni wheel viene installato in un ambiente pulito con l'interprete corrispondente, quindi verificato da tutte le suite sui pacchetti installati selezionate da `Extensions/Language/Python/Resources/Tools/Packaging/test-wheel.py` e da `pip check`. La pubblicazione completa richiede l'intero set di wheel ABI, la distribuzione sorgente, tag e identità native coerenti e le licenze incluse nel pacchetto. `pythonWheelVersions` nel manifest del pacchetto registra la matrice per gli audit senza checkout; una pubblicazione parziale di componenti rimane parziale. Selezionando Python viene comunque compilata e validata questa matrice con `-SkipBuild` o `--skip-build`.

L'sdist Python viene archiviato una sola volta in `Release/Extensions/Language/Python/any/<version>/packages/`; i wheel vengono selezionati in base ai loro effettivi tag di piattaforma/ABI e possono condividere un manifest solo quando tali tag lo giustificano. Gli indici di destinazione fanno riferimento insieme ai manifest di sdist e wheel. Verifica gli effettivi membri dell'sdist per escludere cache `.cxx`, `.gradle` e `.externalNativeBuild` anche quando il checkout è pulito; queste sono esplicitamente escluse in `pyproject.toml` e rifiutate dalla verifica della distribuzione sorgente. Conserva sorgenti, header, script di build, metadati e note legali necessari per compilare dopo l'estrazione isolata.

I moduli nativi di SDK/installer mantengono la singola ABI CPython della build principale. I wheel Linux mantengono i propri tag nativi effettivi; la matrice non stabilisce la compatibilità `manylinux` o `musllinux`.

## Manutenzione della localizzazione

Ogni strumento Python possiede i propri cataloghi `Resources/Localization/<culture>/`; solo i messaggi condivisi appartengono all'area Python. La distribuzione li combina senza ID `python_tools.*` duplicati. I file devono essere oggetti JSON UTF-8 con ID univoci e valori stringa non vuoti. Una cultura corrotta viene saltata e si tenta la cultura corrispondente successiva.

I cataloghi in inglese definiscono gli ID di messaggio accettati e il contratto degli argomenti posizionali. Le traduzioni possono riordinare `{0}`, `{1}` e altri argomenti numerati, ma devono preservare il loro insieme di indici; i campi con nome e l'accesso ad attributi/indici non sono supportati. Esegui l'escape delle parentesi graffe letterali come `{{` e `}}`. I template mancanti o non validi ricadono sul catalogo inglese effettivo, quindi sull'inglese integrato se la formattazione fallisce. Mantieni verdi i test di regressione sulla localizzazione del Frontend e i controlli di distribuzione localizzata prima della pubblicazione.

JSON malformato, ID di messaggio duplicati, valori non stringa o vuoti e UTF-8 non valido causano il rifiuto della cultura interessata. Gli ID presenti solo nelle traduzioni vengono ignorati.

<a id="python-package"></a>

Il gruppo Python possiede il progetto PEP 517 in `Extensions/Language/Python/pyproject.toml`. Dalla radice del repository, i comandi seguenti compilano e verificano un candidato wheel/distribuzione sorgente locale. L'installazione dal checkout usa `python -m pip install ./Extensions/Language/Python`. Gli input nativi della distribuzione sorgente sono autonomi; la compilazione necessita comunque dei file di sviluppo CPython selezionati e della toolchain nativa. `VEROSCRIPT_PYTHON_INSTALL_DIR` è una destinazione di installazione relativa in modo che lo staging CMake rimanga rilocabile. Esegui `cibuildwheel` dalla radice del repository quando produci la matrice wheel configurata; le sue build e il validatore non caricano alcun rilascio. I metadati di versione derivano da `VeroScriptVersion.h` e devono concordare con il runtime caricato.

```sh
python -m pip install build
python -m build Extensions/Language/Python --outdir .tmp/python-dist
python Extensions/Language/Python/VeroScriptPython/Resources/Tools/Packaging/validate_distribution.py .tmp/python-dist --expected-version 0.7.1
```

## Audit dei metadati di distribuzione

I limiti `Requires-Python` del wheel e della distribuzione sorgente devono corrispondere all'intera matrice dichiarata, attualmente `>=3.11,<3.16`. Ogni artefatto fornito viene verificato anche durante una pubblicazione parziale. I suffissi delle estensioni Windows devono corrispondere a `win32`, `win_amd64` o `win_arm64` e all'ABI CPython selezionata. Il tag di versione minima di un wheel macOS deve coprire il sistema operativo minimo richiesto sia dalla sua estensione sia dalla libreria Interop inclusa. La cross-compilazione preserva compilatore, toolchain, piattaforma del generatore e impostazioni di distribuzione configurate e controlla gli header CPython target prima di compilare l'estensione.

I wheel desktop e cross-compilati incorporano inoltre `veroscript/interop-identity.json` (o `.dist-info/veroscript-interop.json`, `REL-05`) registrando `schemaVersion`, `abiVersion`, `nativeVersion`, `target` e `interopSha256`. La verifica del rilascio controlla che l'ABI esportata, la versione nativa, il target e il digest SHA-256 del binario Interop incluso corrispondano esattamente a questi metadati.

<!-- docs-navigation -->

---

[Documentazione per sviluppatori](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/it-IT/index.md)

Lingua: [en-US](../en-US/toolchain-and-packaging.md) · [de-DE](../de-DE/toolchain-and-packaging.md) · [es-ES](../es-ES/toolchain-and-packaging.md) · [fr-FR](../fr-FR/toolchain-and-packaging.md) · [it-IT](toolchain-and-packaging.md) · [ja-JP](../ja-JP/toolchain-and-packaging.md) · [ko-KR](../ko-KR/toolchain-and-packaging.md) · [pt-BR](../pt-BR/toolchain-and-packaging.md) · [ru-RU](../ru-RU/toolchain-and-packaging.md) · [zh-CN](../zh-CN/toolchain-and-packaging.md) · [zh-TW](../zh-TW/toolchain-and-packaging.md)
