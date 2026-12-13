# Transpiler C#

`VeroScriptCSharpTranspiler` converte un sottoinsieme C# 12 rigoroso e
analizzabile staticamente in codice sorgente VeroScript. Utilizza informazioni
semantiche di Roslyn insieme a `VeroScriptCSharpFrontend`; non esegue
sostituzioni testuali di token. Il transpiler è uno strumento di conversione di
sorgenti, separato dall'SDK runtime C#, da BindGen e dal backend AOT da
VeroScript a C#.

## Conversione di file singolo

```powershell
veroscript-csharp-transpiler Program.cs -o Program.vs `
	--source-map Program.vs.map.json `
	--veroscript veroscript
```

`--veroscript` seleziona l'eseguibile VeroScript o la radice dell'SDK utilizzata
per validare il sorgente generato. La validazione è abilitata per impostazione
predefinita. Il comando scrive il file VeroScript e la source map solo dopo che
analisi, lowering, validazione e staging dell'output hanno avuto successo; una
conversione non riuscita non sostituisce un output esistente.

L'API pubblica della libreria fornisce `CSharpTranspiler.TranspileSource` e
`CSharpTranspiler.TranspileFile`. I risultati contengono il sorgente generato,
il JSON della source map e valori `CSharpDiagnostic`. `CSharpTranspileOptions`
controlla validazione, validatore, percorso generato, timeout e opzioni di
parsing C#.

## Conversione di progetto

```powershell
veroscript-csharp-transpiler Models/User.cs Services/UserService.cs `
	--project-root . `
	--output-dir generated/veroscript `
	--veroscript veroscript
```

La modalità progetto analizza tutti gli input come un'unica compilazione C#.
Risolve i simboli tra file, ricava importazioni esplicite, preserva i percorsi
relativi a `--project-root` e scrive un file sorgente generato e una source map
`.map.json` per ogni input. Il manifest predefinito è `transpile.manifest.json`;
usa `--manifest` per selezionare un altro percorso. I file generati e il
manifest vengono confermati come un unico set di output e vengono annullati se
lo staging fallisce.

L'API di progetto è `CSharpTranspiler.TranspileProject` con
`CSharpTranspileProjectOptions`. Il risultato contiene i record dei file
generati, il JSON deterministico del manifest e la diagnostica. Ogni input deve
trovarsi all'interno della radice del progetto e comparire una sola volta.

Se due input producessero lo stesso nome di output relativo, il nome successivo
riceve un suffisso deterministico basato sull'hash del percorso.

## Opzioni da riga di comando

| Opzione | Ambito e significato |
| --- | --- |
| `-o`, `--output` | Percorso di output per file singolo. Obbligatorio in modalità file singolo e non consentito in modalità progetto. |
| `-h`, `--help` | Stampa le informazioni d'uso ed esce. |
| `--version` | Stampa la versione del transpiler ed esce. |
| `--source-map` | Percorso della source map per file singolo. Valore predefinito `<output>.map.json`; non consentito in modalità progetto. |
| `--output-dir` | Abilita la modalità progetto e seleziona la directory di output generata. |
| `--manifest` | Percorso del manifest di progetto. Valore predefinito `transpile.manifest.json` dentro la directory di output. |
| `--project-root` | Radice usata per calcolare i nomi di output relativi al progetto. Ogni input deve trovarsi al suo interno. |
| `--reference` | Aggiunge un assembly di metadati; ripeti l'opzione per più assembly. |
| `--language-version` | Seleziona la versione del linguaggio C# utilizzata per il parsing. |
| `--veroscript` | Seleziona l'eseguibile validatore VeroScript o la radice dell'SDK. |
| `--timeout` | Imposta il timeout di validazione del sorgente generato in secondi; il valore predefinito è 120. |
| `--no-validate` | Salta la validazione del compilatore; usa solo quando un'altra fase esplicita valida il sorgente generato. |

La modalità progetto viene selezionata quando viene fornito più di un input,
oppure quando è presente `--output-dir` o `--manifest`. Richiede sempre
`--output-dir`.

## Metadati di output

Una source map registra i percorsi sorgente e generato e un array di mappature.
Ogni mappatura identifica una riga generata e il corrispondente percorso
sorgente, riga e colonna:

```json
{
	"version": 1,
	"source": "Program.cs",
	"generated": "Program.vs",
	"mappings": [
		{
			"generatedLine": 1,
			"sourcePath": "Program.cs",
			"sourceLine": 1,
			"sourceColumn": 1
		}
	]
}
```

Il manifest di progetto utilizza i seguenti campi stabili:

```json
{
	"version": 1,
	"kind": "veroscript.csharp-transpiled-project",
	"projectWideAccess": true,
	"files": [
		{
			"input": "Models/User.cs",
			"output": "Models/User.vs",
			"sourceMap": "Models/User.vs.map.json"
		}
	]
}
```

I percorsi nel manifest sono relativi al progetto e utilizzano `/` come
separatore. Mantieni insieme il manifest, i sorgenti generati e le source map
della stessa esecuzione di transpilazione.

## Superficie C# supportata

Il sottoinsieme supportato include:

- namespace, enum, classi, struct e classi statiche usate come dichiarazioni a
  livello di namespace;
- campi pubblici, protetti e privati, proprietà automatiche simmetriche,
  costruttori, membri statici, membri di istanza e metodi;
- tipi generici non vincolati e funzioni libere, tipi primitivi e i tipi
  contenitore standard di VeroScript;
- inferenza di tipo locale, chiamate, creazione di oggetti e collezioni,
  indicizzazione, cast, aritmetica, assegnazioni, condizioni, cicli inclusi
  `do`/`while` e cicli `for` classici con più dichiarazioni o espressioni di
  iterazione, `foreach` e `switch`;
- flusso di controllo ordinario `throw`, `try`, `catch` e `finally`;
- alias di tipo, variabili locali costanti, `params`, tipi delegato/funzione e
  lambda a espressione o a blocco;
- metodi che restituiscono riferimenti, variabili locali per riferimento,
  etichette e `goto`, sottoposti a lowering nelle corrispondenti forme di
  aliasing e flusso di controllo di VeroScript.

Le invocazioni esplicite di membri generici vengono preservate con i loro
argomenti di tipo concreti quando la chiamata è rappresentabile; ad esempio
`Helpers.Pick<long>(1)` diventa `Helpers::Pick<int64>(1)`. Le dichiarazioni di
tipi annidati vengono rifiutate con una diagnostica anziché essere emesse come
codice VeroScript non valido o ambiguo; sposta la dichiarazione nell'ambito del
namespace quando deve essere transpilata.

`Console.Write` e `Console.WriteLine` mantengono il loro comportamento distinto
rispetto ai ritorni a capo. Viene preservato anche il comportamento delle
chiusure per riferimento di C# laddove le forme lambda supportate lo richiedono.
I letterali stringa preservano NUL e altri caratteri di controllo supportati. I
surrogati UTF-16 spaiati falliscono in modo sicuro (fail closed) perché
VeroScript non dispone di una rappresentazione UTF-8 senza perdita per essi.

Il codice VeroScript generato segue la normale sintassi e le regole di
indentazione di VeroScript. Ad esempio, un metodo C# supportato viene emesso
come funzione VeroScript con tipi espliciti:

```VeroScript
int Add(int left, int right)
{
	return left + right;
}
```

## Confini espliciti

Le funzionalità la cui semantica non può essere rappresentata fedelmente vengono
rifiutate con una diagnostica `VSCT2001` anziché essere approssimate
silenziosamente. Il confine attuale di rifiuto include:

- `async`/`await`, task, iteratori e sintassi delle query LINQ;
- dichiarazioni di delegati ed eventi;
- semantica dei riferimenti nullable, codice unsafe o con puntatori, reflection e
  `dynamic`;
- vincoli generici e interfacce;
- filtri catch;
- proprietà asimmetriche o calcolate;
- concatenamento dei costruttori; e
- tipi parziali suddivisi tra più file.

`--reference` può essere ripetuto per assembly di metadati e `--language-version` seleziona la versione della sintassi C#. Queste opzioni non ampliano la semantica VeroScript supportata. `--timeout` limita la validazione del sorgente generato. Usa `--no-validate` solo quando un'altra fase esplicita esegue la validazione del compilatore; la sola generazione riuscita del sorgente non garantisce che l'output sia eseguibile.

## Lowering degli interi e confini numerici

Il transpiler preserva addizione, sottrazione, moltiplicazione, negazione, incrementi, assegnazioni composte e cast integrali senza controllo (unchecked) predefiniti eseguendo il wrap alla larghezza risolta. I conteggi di shift vengono mascherati a 31 o 63. Le assegnazioni composte valutano una sola volta il target e il suo vecchio valore prima dell'operando destro; le proprietà automatiche vengono emesse come campi. Divisione e resto tra interi generano eccezioni script catturabili per divisori zero e overflow minimo-con-segno/-1. Le costanti `double` con valore intero mantengono il tipo in virgola mobile.

<a id="numeric-and-console-boundaries"></a>

Contesti espliciti `checked`/`unchecked`, divisione/resto in virgola mobile o conversioni da virgola mobile a intero non costanti e costanti in virgola mobile non finite falliscono con `VSCT2001`, anche quando la validazione è disabilitata. Le costanti numeriche finite a tempo di compilazione vengono ripiegate da Roslyn. L'analisi utilizza l'impostazione di compilazione unchecked predefinita e non importa l'opzione di controllo dell'overflow di un progetto consumer.

I cast integrali su enum eseguono il wrap attraverso la larghezza sottostante dichiarata. Enum a 64 bit senza segno, mutazioni aritmetiche/bitwise su enum, restringimento non costante da `double` a `float` e conversione non costante da intero a 64 bit a `float` falliscono con `VSCT2001`. Console accetta un solo argomento stringa, intero o booleano e `Console.WriteLine()` vuoto. `Console.Write` usa `std::console::write` senza ritorno a capo; `Console.WriteLine` usa `std::print` con ritorno a capo. Il testo booleano è `True`/`False`, anche nella concatenazione di stringhe e in `+=`. La qualificazione delle funzioni standard impedisce a funzioni sorgente con lo stesso nome di intercettare l'output o la conversione di interi in testo. Gli overload formattati/multi-argomento di Console e la formattazione di valori in virgola mobile, enum, oggetti o array falliscono in modo sicuro anziché modificare la semantica testuale del CLR.

Il transpiler C# applica le promozioni degli operandi di Roslyn prima dei confronti misti tra interi e virgola mobile, preservando l'arrotondamento float di C# prima del confronto nel core.

I rami condizionali numerici applicano le conversioni implicite selezionate da Roslyn, preservando le larghezze intere e l'arrotondamento float; viene valutato solo il ramo selezionato. Anche le conversioni non costanti da intero a 64 bit a float vengono rifiutate all'interno dei rami condizionali.

## Percorsi di output collegati

Su Windows, gli alias di percorso `\\?\`, `\\.\` e volume GUID vengono confrontati in base alla loro posizione finale nel filesystem. Questi alias non possono aggirare gli stessi controlli; i percorsi di output distinti rimangono supportati.

Le CLI di BindGen e Transpiler risolvono i collegamenti di directory e file esistenti prima di preparare l'output. I percorsi attraverso symlink o junction di Windows non possono sovrascrivere un sorgente di input o nominare due volte lo stesso output. Gli output distinti all'interno di directory collegate rimangono supportati.

`--timeout` e `ValidationTimeout` coprono l'uscita del validatore e la lettura di entrambi gli stream di output per ogni invocazione. Se un launcher esce mentre un processo figlio mantiene aperta una pipe reindirizzata, la validazione fallisce comunque con `VSCT2004` allo scadere del termine. Una validazione fallita non sostituisce i file di output della CLI.

I campi statici e le proprietà automatiche accettano inizializzatori omessi o costanti a tempo di compilazione. Gli inizializzatori statici non costanti e i costruttori statici falliscono con `VSCT2001`, anche quando la validazione è disabilitata, perché l'inizializzazione globale di VeroScript non può preservare tempistiche, effetti collaterali o ordine delle dipendenze dell'inizializzazione dei tipi CLR. Inizializza lo stato statico dinamico esplicitamente da `Main` o da un altro metodo controllato dall'applicazione.

I campi e le proprietà automatiche di tipo stringa, array e collezioni mappate richiedono un inizializzatore esplicito non null. Le collezioni mappate includono `List<T>`, `Dictionary<TKey, TValue>`, `SortedDictionary<TKey, TValue>`, `HashSet<T>`, `Queue<T>` e `Stack<T>`. L'inizializzazione omessa e l'assegnazione di null a questi tipi falliscono con `VSCT2001`, anche senza validazione, perché sostituire i riferimenti null del CLR con stringhe o contenitori vuoti modifica il comportamento di uguaglianza e delle eccezioni. I confronti di uguaglianza e disuguaglianza con null per array supportati non null e collezioni mappate rimangono supportati; i confronti di stringhe con null sono fuori dal sottoinsieme.

## Collisioni dei nomi di output

I nomi di output di progetto del transpiler vengono confrontati senza distinzione tra maiuscole e minuscole e dopo la normalizzazione Unicode NFC su ogni host. Gli input vengono allocati in ordine di percorso. Una collisione riceve un suffisso deterministico basato sull'hash del percorso; se quel nome è già occupato, viene utilizzato un suffisso numerico aggiuntivo. Leggi i record restituiti o il manifest per conoscere i nomi file effettivi anziché ricostruirli.

<!-- docs-navigation -->

---

[Documentazione utente](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../en-US/transpiler.md) · [de-DE](../de-DE/transpiler.md) · [es-ES](../es-ES/transpiler.md) · [fr-FR](../fr-FR/transpiler.md) · [it-IT](transpiler.md) · [ja-JP](../ja-JP/transpiler.md) · [ko-KR](../ko-KR/transpiler.md) · [pt-BR](../pt-BR/transpiler.md) · [ru-RU](../ru-RU/transpiler.md) · [zh-CN](../zh-CN/transpiler.md) · [zh-TW](../zh-TW/transpiler.md)
