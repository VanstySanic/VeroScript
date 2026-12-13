# Python AOT

`veroscript aot --target=python` converte un programma VeroScript verificato in
fase di compilazione in un programma Python leggibile. Il programma generato
contiene il proprio piccolo runtime di compatibilità e non carica la VM
VeroScript, `VeroScriptInterop` né l'estensione `veroscript`.

## Confine di runtime

Il programma generato richiede un interprete CPython 3.11–3.15 fornito
dall'utente. Viene eseguito con l'interprete dell'utente e non include alcun
SDK Python, binding host o libreria nativa VeroScript. Questo backend è quindi
adatto alla distribuzione di sorgenti quando l'ambiente di destinazione può
eseguire Python, non all'embedding del runtime VeroScript in un processo Python
esistente.

Il programma generato preserva l'aritmetica verificata di VeroScript, le
conversioni, il flusso di controllo, le importazioni, i moduli sorgente della
libreria standard, le eccezioni e il modello di concorrenza supportato. I
worker generati utilizzano thread del sistema operativo; le variabili globali e
i campi statici dello script vengono inizializzati da istantanee per worker,
mentre i canali rappresentano la capacità esplicita sincronizzata condivisa tra
worker. Gli identificatori dei task appartengono a un singolo worker e non
possono essere uniti o annullati da un altro worker.

## Output a file singolo

```powershell
veroscript aot --target=python app.vs -o app.py
python app.py
```

`-I`/`--import-path` può essere ripetuto quando le importazioni
dell'applicazione si trovano fuori dalla directory del file di ingresso:

```powershell
veroscript aot --target=python -I modules app.vs -o app.py
```

Il comando sostituisce il file di output solo dopo una generazione riuscita. Una
conversione fallita non lascia un programma Python parziale.

## Bundle sorgente

Usa `--output-dir` quando il sorgente generato deve rimanere suddiviso in un
piccolo modulo runtime e un modulo di programma:

```powershell
veroscript aot --target=python app.vs --output-dir app_python --bundle-name app
python app_python
python -m app_python
```

Il bundle contiene `__main__.py`, `__init__.py`, `_veroscript_runtime.py`,
`_veroscript_program.py` e `python-aot.manifest.json`. L'intero grafo delle
importazioni viene verificato prima della scrittura del bundle. I file del
bundle vengono preparati in staging prima della sostituzione, consentita solo
per una directory regolare vuota o contenente un manifest Python AOT VeroScript
valido senza contenuti estranei.

I collegamenti simbolici finali e le junction di Windows vengono rifiutati.
Durante il commit la vecchia directory viene spostata da parte, quindi il
percorso di output può risultare brevemente assente. Un commit fallito tenta di
ripristinarla.

## Confine supportato ed esclusioni deliberate

Il backend supporta valori scalari e stringhe, array, mappe, mappe ordinate,
insiemi, code, stack, deque, funzioni, valori predefiniti, variadici,
namespace, importazioni, enum, classi, struct, interfacce, ereditarietà
supportata, cast verificati, valori opzionali, eccezioni, switch senza
fallthrough, i moduli sorgente algorithm, numeric e deterministic random e i
wrapper standard dei task concorrenti.

I seguenti costrutti vengono rifiutati perché la forma generata non può
preservarne il contratto runtime: parametri `ref`/`out`, tipi utente generici
aperti (oltre ai wrapper concorrenti standard), insiemi di overload, distruttori
utente, basi di classe concrete multiple, blocchi class-default, nomi di tipi
privati appiattiti duplicati, `goto`/etichette, fallthrough negli switch,
binding host, lambda sorgente e dichiarazioni `static` locali. Un costrutto non
supportato produce una diagnostica e nessun output parziale.

Dichiara i valori funzione con un tipo esplicito `fn(...) -> T`; l'inferenza
`auto` per i valori funzione non è supportata. Sono supportati i valori
funzione con namespace qualificato. I ricevitori `Super` e i valori funzione
variadici vengono rifiutati; le chiamate variadiche dirette rimangono supportate.

Anche i wrapper `shared<T>` / `handle<T>`, i punti di ingresso callable per
task e la reflection eseguibile vengono rifiutati. Queste funzionalità rimangono
disponibili tramite l'SDK Python.

La chiusura (shutdown) chiude i canali esistenti e attende i worker insieme a ogni generazione di task da essi avviati. I canali creati durante lo shutdown partono già chiusi.

Il programma generato utilizza `VERO_JOIN_TIMEOUT_MS` per l'attesa limitata
dello shutdown; il valore predefinito è 30000 millisecondi. Un worker che
chiama `exit(n)` fa fallire quel task anziché terminare il processo padre.

## Scelta tra Python AOT e SDK Python

Usa Python AOT quando l'artefatto di distribuzione è un sorgente Python
standalone e ispezionabile. Usa [SDK Python](index.md) quando l'host necessita
di esecuzione VM o JIT, caricamento dinamico, binding host, reflection, hot
reload, callable trattenuti o operazioni runtime sui pacchetti.

La catena di strumenti sorgente standalone è separata da questo backend: usa
[Frontend Python](frontend.md) per ispezionare dichiarazioni Python tipizzate,
[Python BindGen](bindgen.md) per descrivere API host Python e
[Transpiler Python](transpiler.md) per convertire Python tipizzato in VeroScript.

## Supporto alla memoria runtime

L'AOT standalone attualmente non supporta query, buffer, viste o i tipi di `std::memory`. Le chiamate effettive o l'uso di questi tipi producono un errore esplicito di generazione; l'importazione di `memory.vs` o `core.vs` non utilizzati rimane supportata.

[SDK runtime](index.md)

Python AOT standalone supporta l'output testuale `std::console`, le query sulle capacità e dimensioni del terminale, i controlli di colore, cursore e riga. L'output reindirizzato segnala nessuna capacità del terminale, dimensioni pari a zero e operazioni di controllo non riuscite; nomi, modalità o coordinate non validi continuano a segnalare errori. I built-in console sconosciuti vengono rifiutati con una diagnostica sul sorgente.

Su Windows i controlli di colore, ripristino stile, pulizia e cursore utilizzano le API native della console senza abilitare la modalità ANSI. Dimensioni e coordinate si riferiscono alla finestra visibile; la pulizia preserva lo scrollback al di fuori di quella finestra.

## Esportazione sorgente degli attributi

Il confronto della configurazione degli attributi è un'eccezione built-in di sola lettura supportata: `has_same_configuration(other)` non introduce aliasing scrivibile. `try_get()` è supportato; `try_get(output)` rimane non supportato. Consulta il riferimento sugli attributi per questi confini specifici delle operazioni.

[std::attribute](../../../../../../../VeroScript/Resources/Docs/User/it-IT/standard-library/attribute.md)

<a id="native-bundle-api"></a>

Gli utenti dell'SDK nativo includono `VeroScriptPythonAot.h`. `FPythonAotSourceBundle` trasporta `Files` e `ManifestJson`; usa `EmitPythonSourceBundleFromSource` / `EmitPythonSourceBundleFromFile`, quindi `WritePythonSourceBundle` per una sostituzione della directory in staging. `BuildPythonSourceBundle` impacchetta codice Python già generato. L'opzione `veroscript_executable` del wrapper di controllo Python seleziona un eseguibile CLI o una directory radice/bin dell'SDK; se omessa utilizza `VEROSCRIPT_EXECUTABLE`, `VEROSCRIPT_SDK`, poi PATH. Tale wrapper CLI esterno è separato dal programma standalone generato.

<!-- docs-navigation -->

---

[Documentazione utente](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../en-US/aot.md) · [de-DE](../de-DE/aot.md) · [es-ES](../es-ES/aot.md) · [fr-FR](../fr-FR/aot.md) · [it-IT](aot.md) · [ja-JP](../ja-JP/aot.md) · [ko-KR](../ko-KR/aot.md) · [pt-BR](../pt-BR/aot.md) · [ru-RU](../ru-RU/aot.md) · [zh-CN](../zh-CN/aot.md) · [zh-TW](../zh-TW/aot.md)
