# Transpiler Python

`VeroScriptPythonTranspiler` converte un sottoinsieme Python 3.11 rigoroso e
tipizzato staticamente in codice sorgente VeroScript. Condivide l'analisi delle
dichiarazioni con `VeroScriptPythonFrontend` ed è indipendente dal binding
runtime Python e dal backend AOT da VeroScript a Python.

## Sottoinsieme supportato

Il sottoinsieme attuale include funzioni tipizzate, classi ordinarie, enum
interi, campi e variabili locali annotati, costruttori e metodi, letterali
scalari e contenitore, chiamate, assegnazioni, istruzioni condizionali, cicli
while ed espressioni ordinarie. Le classi Python ordinarie diventano
dichiarazioni `class` di VeroScript affinché il comportamento di riferimento e
aliasing rimanga esplicito.

`@dataclass` viene rifiutato perché costruttori generati, uguaglianza e altri
comportamenti runtime non sono implementati. Anche gli argomenti con parola
chiave delle classi, incluso `metaclass`, vengono rifiutati perché il loro
comportamento runtime non è implementato. Usa classi ordinarie con costruttori
e metodi espliciti all'interno del sottoinsieme supportato. La conversione
built-in `str(...)` viene rifiutata perché la semantica di formattazione di
Python non è implementata. Classi e funzioni utente chiamate `str` rimangono
invocabili quando dichiarate o importate esplicitamente nel modulo corrente.

Le annotazioni numeriche selezionano i tipi a larghezza fissa di VeroScript;
gli interi a precisione arbitraria e la semantica della divisione intera di
Python non vengono emulati silenziosamente. Importazioni dinamiche, codice
async, comprehension, generatori, descrittori, proprietà, ereditarietà multipla,
reflection e dichiarazioni locali non annotate vengono rifiutati con
diagnostica. I confronti che coinvolgono contenitori staticamente noti e viste
di dizionari segnalano una diagnostica sul sorgente. Ciò vale anche per i
confronti che possono indirizzarsi a un metodo di confronto ricco di Python o
che mescolano un intero a 64 bit con un valore in virgola mobile.

<a id="print-and-right-shift"></a>

Usa il built-in `print()` come istruzione con argomenti posizionali. I valori supportati sono stringhe, interi a larghezza fissa noti e booleani, più `None` e letterali in virgola mobile (incluso il segno). La chiamata valuta i propri argomenti da sinistra a destra, li separa con uno spazio singolo e termina con un ritorno a capo. `print()` da solo scrive un ritorno a capo. `print("{}", 42)` stampa `{} 42`. Argomenti con parola chiave come `sep` ed `end`, unpacking, utilizzo del risultato come valore e tipi di argomento non supportati segnalano diagnostica sul sorgente.

Per `>>` e `>>=`, il valore e il conteggio devono essere tipi interi a larghezza fissa staticamente noti o booleani. Lo shift utilizza 32 bit per valori ristretti e 64 bit per valori a 64 bit. Un conteggio non negativo pari o superiore a tale larghezza produce `-1` per un valore con segno negativo e `0` altrimenti. Un conteggio negativo fallisce a runtime. Per l'assegnazione composta, il ricevitore o il target indicizzato e il conteggio vengono valutati ciascuno una sola volta. Queste regole si applicano al Python transpilato. Le regole di shift del VeroScript nativo rimangono invariate.

## Comando per file singolo

I valori predefiniti dei campi nel corpo di classe accettano letterali scalari
immutabili, espressioni costanti letterali pure supportate e membri noti di
enum interi. Contenitori condivisi, oggetti, riferimenti a nomi arbitrari e
chiamate a funzioni vengono rifiutati. Inizializza i valori di istanza in un
`__init__` esplicito; per i contenitori, crea prima una variabile locale
tipizzata, poi assegnala al campo di istanza.

```powershell
python -m veroscript_python_transpiler input.py `
  -o input.vs `
  --source-map input.vs.map.json `
  --veroscript veroscript
```

Il sorgente generato viene validato per impostazione predefinita con il vero
compilatore VeroScript. Usa `--no-validate` solo quando una fase di validazione
esterna è deliberatamente responsabile del sorgente generato. Nessun output
viene sostituito finché parsing, lowering e validazione finale non hanno
successo. `--timeout <seconds>` ha valore predefinito `120.0`, limita ciascuna
validazione esterna anziché la durata totale del progetto e deve essere finito
e positivo; la libreria espone la stessa impostazione come `timeout_seconds` su
entrambi i tipi di opzioni del transpiler.

## Comando per progetto

```powershell
python -m veroscript_python_transpiler package/models.py package/service.py `
  --project-root . `
  --output-dir generated/veroscript `
  --veroscript veroscript
```

La modalità progetto risolve le importazioni relative fornite, preserva il
layout dei pacchetti, emette importazioni VeroScript esplicite e dichiarazioni
esportate, valida l'intero grafo dei moduli generati e scrive source map più
`transpile.manifest.json` usando scritture in staging con rollback best-effort.
Importazioni non risolte e dichiarazioni ambigue tra moduli falliscono prima
dell'output.

Le importazioni di progetto che rinominano un modulo o una dichiarazione con
`as` vengono rifiutate; usa i nomi originali. Le importazioni di metadati come
`import typing as t` rimangono supportate.

## Confine della libreria

La libreria espone `transpile`, `transpile_source`, `transpile_file` e
`transpile_files`, con record di risultato per file generati, source map e
diagnostica. Lo strumento è un convertitore di sorgenti, non un runtime Python:
il codice VeroScript generato deve comunque essere verificato ed eseguito con
la toolchain VeroScript.

`len(str)` conta i code point Unicode, inclusi caratteri supplementari e segni
combinanti, anziché i byte UTF-8. Le lunghezze dei letterali stringa non
richiedono dipendenze runtime. Altri valori stringa dichiarati utilizzano un
helper lineare di buffer UTF-8 del Core e importano `string.vs` dalla libreria
standard. Ciò richiede tempo O(n) e memoria temporanea O(n) anziché la ricerca
O(1) della lunghezza stringa di Python; richiede il runtime Core ed è
attualmente rifiutato da Python AOT standalone. I file `string.vs` generati o
esistenti non devono oscurare tale dipendenza. Le lunghezze dei contenitori
mantengono le operazioni dirette del Core. Usa una variabile locale annotata se
non è possibile determinare il tipo stringa o contenitore di un'espressione.

I binding Python chiamati `print`, `len`, `abs`, `min` o `max` vengono
rifiutati nelle chiamate in cui il Core li intercetterebbe come built-in;
metodi ordinari e `str` dichiarato rimangono invocabili. I campi con sola
annotazione devono essere inizializzati esplicitamente prima della lettura. La
semantica Python degli attributi mancanti e dell'assegnazione definita completa
è fuori da questo sottoinsieme.

<!-- docs-navigation -->

---

[Documentazione utente](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../en-US/transpiler.md) · [de-DE](../de-DE/transpiler.md) · [es-ES](../es-ES/transpiler.md) · [fr-FR](../fr-FR/transpiler.md) · [it-IT](transpiler.md) · [ja-JP](../ja-JP/transpiler.md) · [ko-KR](../ko-KR/transpiler.md) · [pt-BR](../pt-BR/transpiler.md) · [ru-RU](../ru-RU/transpiler.md) · [zh-CN](../zh-CN/transpiler.md) · [zh-TW](../zh-TW/transpiler.md)
