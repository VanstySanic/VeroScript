# Strumento a riga di comando

Il programma a riga di comando si chiama `veroscript`. Può eseguire script, verificare la compilazione senza eseguire, valutare testo sorgente, avviare un REPL, avviare un debugger DAP, compilare pacchetti, convalidare cataloghi di binding e generare sorgenti AOT.

## Inizializzare un progetto

```sh
veroscript project init
veroscript project init --path "./MyProject"
veroscript build --path "./MyProject"
```

L'inizializzazione crea i file mancanti `veroscript-project.json` e `veroscript-build.json`
con versione `0.1.1`, dipendenze vuote e un target applicativo portabile che
produce `app.vsapp`. Una nuova configurazione di build fornisce inoltre un `main.vs` minimale
se assente. I file regolari esistenti vengono segnalati come `Kept` e non vengono mai sovrascritti;
una configurazione di build esistente mantiene la propria policy di ingresso. I conflitti con directory
o collegamenti simbolici nelle destinazioni dei file restituiscono un errore. Rieseguire il comando
completa la configurazione mancante. `project --help` e `project init --help`
mostrano le istruzioni d'uso senza scrivere file.

Senza `--path`, il progetto corrisponde alla directory di lavoro corrente. I percorsi relativi
usano la directory di avvio del comando; sono supportati i percorsi assoluti e `--path=<directory>`,
e le directory mancanti vengono create. Il nome della directory viene normalizzato
in un nome di progetto ASCII minuscolo valido, ripiegando su `my-project` se necessario;
la directory stessa non viene rinominata. L'inizializzazione è locale e non esegue alcuna
installazione di dipendenze né esecuzione di script. `veroscript.lock` viene generato da
un'installazione riuscita e `.veroscript/` viene creata al bisogno dalla gestione dei pacchetti.
L'esecuzione della build richiede una CLI con i servizi di build. Vedere
l'[esempio di progetto minimale](../../../Examples/Project/README.md).

## Forme di comando

```powershell
# Run a source script or application package
veroscript [options] hello.vs [args...]
veroscript [options] DemoApp.vsapp [args...]

# Check without executing
veroscript --check hello.vs

# Execute source text
veroscript -e 'print(1 + 2);'

# Enter the REPL
veroscript -i

# Generate C++17 AOT source (the default target)
veroscript aot hello.vs -o generated.cpp

# Generate standalone Python source
veroscript aot --target=python hello.vs -o generated.py

# Generate a deterministic C# source bundle
veroscript aot --target=csharp hello.vs --output-dir generated --bundle-name App

# Validate or format a binding catalog
veroscript bindings validate catalog.json
veroscript bindings format catalog.json -o formatted.json

# Inspect a package
veroscript package inspect DemoApp.vsapp
```

Un `main` con `string[] args` riceve gli argomenti successivi al percorso dello script; il percorso stesso non è incluso in `args`. Un `main` senza parametri ignora gli argomenti extra. Il valore restituito da `int main` diventa il codice di uscita del processo; un `void main` completato normalmente restituisce successo.

Il codice di uscita del processo CLI è il risultato finale dello script: viene restituito il valore di `int main`, `exit(n)` ha la precedenza, e `void main` oppure un `int main` che raggiunge la parentesi graffa di chiusura produce `0`. Ciò differisce dalla semantica di `FRunResult` dell'API di integrazione; un host integrato dovrebbe usare `bSuccess` per stabilire se il motore ha terminato normalmente, quindi ispezionare `ExitCode` separatamente.

## Opzioni comuni

| Opzione | Scopo |
| --- | --- |
| `-e <source>` / `--eval <source>` | Esegue testo sorgente; non può essere combinata con `-i`, `--check` o modalità watch. |
| `-i` / `--interactive` | Avvia il REPL. |
| `--repl-strict` | Richiede `-i`; esce con codice diverso da zero se l'ultimo input del REPL è fallito. |
| `-I <path>` / `--import-path <path>` | Aggiunge un percorso di ricerca dei moduli; ripetibile. |
| `--stdlib-path <path>` | Aggiunge una radice di ricerca della libreria standard. |
| `--implicit-import <file>` | Importa un file in ogni sorgente compilato; ripetibile. Non modifica il sorgente e non riesporta automaticamente le dichiarazioni. |
| `--no-circular-imports` | Rifiuta le dipendenze cicliche tra moduli; i cicli sono consentiti per impostazione predefinita. |
| `--allow-circular-imports` | Ripristina esplicitamente il comportamento predefinito che consente dipendenze cicliche tra moduli. |
| `--allow-project-wide-access` | Consente l'accesso a livello di progetto alle dichiarazioni non esportate; usare con parsimonia. |
| `--binding-catalog <file>` | Carica cataloghi di binding host; ripetibile e unito. È disponibile nelle normali modalità check/run, ma non con `-e`, `-i` o modalità watch. |
| `-D name[=value]` / `--define name[=value]` | Definisce una macro di tipo oggetto o un simbolo di compilazione condizionale. |
| `--macro NAME(params)=body` | Definisce una macro di funzione strutturata in stile host; `--predefined-macro` è un alias di compatibilità. |
| `--check` | Compila e segnala la diagnostica senza eseguire; non può essere combinata con `-e`, `-i` o modalità watch. |
| `--lang <tag>` | Seleziona una lingua diagnostica risolvibile dalle directory di cultura caricate. Le risorse predefinite sono determinate dalle directory di cultura incluse nella distribuzione; radici di catalogo personalizzate possono fornire ulteriori lingue. |
| `-o <path>` / `--output <path>` | Percorso di output per AOT o formattazione di cataloghi di binding. |
| `--output-dir <path>` | Directory del bundle multi-file AOT per C# o Python. |
| `--bundle-name <name>` | Radice del nome del bundle sorgente portabile; se omessa viene usata la radice del file di input. |
| `--manifest <path>` | Percorso del manifest del bundle C#; se omesso viene usata la directory di output. |
| `--target <name>` | Target AOT: `cpp` (predefinito), `csharp` o `python`. |
| `-h` / `--help` / `-?` | Mostra la guida. |
| `--version` | Mostra versione, piattaforma e informazioni sulle capacità JIT. |

## Backend di esecuzione e cache

| Opzione | Scopo |
| --- | --- |
| `--backend=vm` o `--backend vm` | Utilizza solo la macchina virtuale a bytecode. |
| `--backend=mixed` o `--backend mixed` | Utilizza il JIT quando supportato e ripiega sulla VM; è l'impostazione predefinita. |
| `--backend=jit` o `--backend jit` | Richiede un modulo JIT compatibile, selezionato esplicitamente o automaticamente dall'ambiente dei moduli; il codice idoneo viene compilato in modo immediato, con fallback alla VM per i corpi non supportati prima dell'ingresso. |
| `--bc-cache=off` / `--bc-cache=on` | Disabilita o abilita la cache del bytecode `.vsbc`; abilitata per impostazione predefinita. |
| `--bc-cache-dir <path>` | Seleziona una directory condivisa per la cache del bytecode; se omessa viene usata la cache utente della piattaforma. |
| `--vm-backend <id\|file\|directory>` / `--vm-backend=<id\|file\|directory>` | Seleziona l'interprete: `vs-bytecode` fornito, un file/directory compatibile oppure un ID di backend installato quando è disponibile il supporto pacchetti. Indipendente dalla policy di esecuzione. |

Un Runtime completo fornisce il proprio interprete corrispondente in `Vm/`; conservare tale directory durante la distribuzione della CLI. `--vm-backend=vs-bytecode` seleziona tale backend fornito. Altri ID semplici vengono risolti solo nell'ambiente installato selezionato esplicitamente quando il supporto pacchetti è abilitato; la sola installazione non li seleziona. I percorsi di file/directory vengono risolti dalla directory di avvio e devono corrispondere al Runtime. `--vm-backend` seleziona l'interprete, mentre `--backend=vm|mixed|jit` seleziona la policy di esecuzione e `--jit-backend` seleziona un'implementazione JIT. La compilazione che esegue processori di script necessita anch'essa dell'interprete selezionato; il controllo ordinario senza tali processori non esegue lo script di ingresso.

Gli strumenti autonomi `veroscript-dap` e `veroscript-lsp` forniscono un backend corrispondente in `Vm/` accanto al proprio eseguibile. Usare `--vm-backend=<file-or-directory>` per un backend compatibile altrove, oppure `vs-bytecode` per selezionare il backend fornito. Con `auto`, un avvio locale autonomo di DAP può ereditare la selezione VM dell'ambiente installato. I percorsi relativi partono dalla directory di avvio dello strumento. DAP lo carica quando avvia un target di debug. LSP lo carica quando esegue un'estensione di compilazione degli script. Usare `--vm-backend=none` per disabilitare il backend. L'analisi LSP ordinaria rimane disponibile. Usare `./none` per un file o una directory con quel nome.

```sh
veroscript --vm-backend=vs-bytecode script.vs
veroscript --vm-backend=./custom-vm script.vs
```

Il debug utilizza la VM. `--watch` avvia una nuova esecuzione con la policy di esecuzione selezionata ogni volta che cambia un file osservato.

## Scelta di un backend per lavori sulle prestazioni

I backend VM, mixed e JIT-preferred implementano la stessa semantica del linguaggio. Il backend mixed consente al codice caldo idoneo di usare il livello ottimizzato mantenendo il fallback alla VM; il backend JIT-preferred richiede la compilazione in modo più immediato, ma non garantisce che ogni funzione venga compilata.

Usare una normale esecuzione non di debug quando si misurano le prestazioni. Il debug utilizza la VM. Una cache del bytecode incide sul tempo di compilazione anziché sul costo a regime dello script. Per un confronto utile, mantenere costanti carico di lavoro, ciclo di vita del processo, stato della cache e backend selezionato, e considerare il warm-up prima di registrare i risultati.

## Modalità watch

`--watch` riesegue lo script quando cambia un file sorgente o un modulo correlato. `--watch-once` abilita la modalità watch ed esce dopo il primo risultato di esecuzione diverso da zero. Modalità check, valutazione, REPL, debug e file di pacchetto non possono essere combinati con la modalità watch; un pacchetto compilato non supporta `--watch`.

## Debug

DAP su standard input e output:

```powershell
veroscript --debug hello.vs
```

DAP su TCP:

```powershell
veroscript --debug --dap-port=4711 hello.vs
veroscript --debug --dap-port=4711 --dap-bind=127.0.0.1 hello.vs
```

`--dap-port` accetta un valore compreso tra `1` e `65535`; `--dap-bind` seleziona l'indirizzo di ascolto, ha valore predefinito `127.0.0.1` e richiede `--debug --dap-port`. In modalità debug, `launch` o `attach` di DAP fornisce il programma e i relativi argomenti; un percorso di script da riga di comando preimposta il programma e gli eventuali argomenti finali da riga di comando diventano gli argomenti predefiniti dello script per quella richiesta. Usare lo strumento autonomo `veroscript-dap` su standard input e output per un avvio di file locale che carica le dipendenze installate del progetto. Vedere [Debug](../../../../../VeroScriptTooling/Resources/Docs/User/it-IT/debugging.md) per il confine completo del protocollo.

## Pacchetti, AOT e cataloghi

Compilare pacchetti applicativi e di libreria con `--emit-package`. `--package-file` può aggiungere moduli sorgente ripetutamente, `--package-version` imposta una versione di pacchetto senza segno e `--strip-package-debug` rimuove le informazioni su file sorgente e tabelle di riga. Queste opzioni non possono essere combinate con `-e`, `-i`, `--check`, modalità watch o debug. Vedere [Pacchetti e distribuzione](packages.md).

Il sottocomando `aot` richiede uno script sorgente. Il target predefinito è C++17 e
usa `-o`/`--output` per emettere un'unità di traduzione. Usare `--target=python` per emettere
sorgente Python 3.11-3.15 autonomo, oppure `--target=csharp` per emettere sorgente C# per
.NET 8/9. Python e C# supportano `--output-dir` e `--bundle-name` per i bundle
sorgente; `--manifest` è disponibile per l'output del bundle C#. Il risultato è codice sorgente,
non un eseguibile collegato. Vedere [C++ AOT](../../../../../Extensions/Language/Cpp/Resources/Docs/User/it-IT/aot.md), [Python AOT](../../../../../Extensions/Language/Python/Resources/Docs/User/it-IT/aot.md)
e [C# AOT](../../../../../Extensions/Language/CSharp/Resources/Docs/User/it-IT/aot.md).

`bindings validate` verifica un catalogo, mentre `bindings format` lo normalizza; quest'ultimo può usare `-o`/`--output` per scrivere un nuovo file. Vedere [Binding dell'host](../../../../../Extensions/Language/Cpp/Resources/Docs/User/it-IT/bindings.md).

## Diagnostica e variabili d'ambiente

```powershell
veroscript --lang en-US --check script.vs
veroscript --version
```

Le variabili d'ambiente comuni includono:

| Variabile | Scopo |
| --- | --- |
| `VERO_PATH` | Percorsi di ricerca dei moduli; `;` su Windows e `:` su Unix. |
| `VERO_STDLIB_PATH` | Radici di ricerca della libreria standard. |
| `VERO_CACHE_DIR` | Directory della cache del bytecode. |
| `VERO_LANG` | Lingua diagnostica, come qualsiasi tag BCP 47 canonico caricato dalla radice del catalogo corrente. |
| `VERO_LOCALIZATION_DIR` | Radice del catalogo di localizzazione. |
| `VERO_MAX_CALL_DEPTH` | Limite totale della profondità di chiamata ricorsiva. |

Le opzioni da riga di comando prevalgono sulle corrispondenti impostazioni d'ambiente. Un locale di sistema o `VERO_LANG` non supportato ripiega sull'inglese; un valore `--lang` esplicitamente non supportato viene rifiutato come errore di argomento. Usare `veroscript --version` per ispezionare la versione installata.

Le radici di localizzazione utilizzano la struttura `localization/<culture>/<component>.json`. Vedere [Localizzazione della diagnostica](../../../../../VeroScript/Resources/Docs/User/it-IT/localization.md) per convalida, ordine di ricerca e cataloghi a livello di modulo.

## Percorsi e argomenti Unicode

Su Windows, la CLI riceve gli argomenti di processo in Unicode e li converte in UTF-8 prima del dispatch. I percorsi di script non ASCII, i percorsi dei moduli importati e gli argomenti passati a `main(string[] args)` conservano quindi il proprio testo. I file sorgente e i JSON di localizzazione usano UTF-8; gli strumenti che leggono stdout o stderr reindirizzati dovrebbero decodificare tali flussi come UTF-8.

## Selezione del backend

<a id="cli-backend-policy"></a>

`vm`, `mixed` e `jit` selezionano la policy di esecuzione, indipendentemente dalla selezione del backend JIT. Il Runtime non include il JIT. Con un ambiente di moduli installato, omettere `--jit-backend` eredita `services.jit.backend`; una scelta non impostata usa `auto` come valore predefinito, che prova i candidati abilitati in ordine crescente di ID backend e seleziona il primo backend compatibile utilizzabile. `--jit-backend=auto` sovrascrive la configurazione; `--jit-backend=none` disabilita il JIT. È inoltre possibile selezionare esplicitamente un ID backend, un file di libreria o una directory; una selezione esplicita non valida segnala un errore. `auto` segnala anche ID candidati non validi o provider attivi in conflitto per lo stesso ID backend. La selezione automatica richiede un ambiente di moduli. Se il JIT è disabilitato o la selezione automatica non trova alcun backend utilizzabile, `mixed` usa la VM e `jit` forzato fallisce prima dell'esecuzione. Posizionare le opzioni CLI prima del percorso dello script. Il debug utilizza la VM. Il codice non supportato può ripiegare sulla VM prima dell'ingresso; un errore dopo l'ingresso non ripete mai gli effetti collaterali.

Le regole unificate di selezione automatica, esplicita e disabilitata sono documentate in [Selezione dei backend di servizio](../../../../../VeroScript/Resources/Docs/User/it-IT/introduction.md#backend-selection).

```sh
veroscript --vm-backend=auto --jit-backend=auto main.vs
veroscript --jit-backend=none --backend=mixed main.vs
```

```text
veroscript --jit-backend="/path/to/Jit" --backend=mixed main.vs
```

## Estensioni di compilazione degli script

Vedere [Estensioni di compilazione degli script](../../../../../VeroScript/Resources/Docs/User/it-IT/standard-library/compiler.md#source-extension-activation).

<a id="cli-compiler-options"></a>

`--compiler-config <key=value>` aggiunge una voce di configurazione stringa; ripeterla per chiavi diverse. I valori non vengono analizzati come JSON e le chiavi duplicate vengono rifiutate; `--compiler-instructions` e `--compiler-timeout` limitano il lavoro delle estensioni; `--no-compiler-imports` disabilita l'attivazione da sorgente mentre le estensioni configurate rimangono disponibili. Le estensioni utilizzano la VM di compilazione, con annullamento cooperativo e servizi ristretti; le normali importazioni runtime non conferiscono privilegi di compilazione. Il codice generato rispetta comunque le normali regole del linguaggio. Le esportazioni autonome eseguono il codice applicativo generato anziché mantenere una VM di estensione. Consultare la guida per sviluppatori per scrivere processori.

[Estensioni di compilazione degli script](../../../../../VeroScript/Resources/Docs/User/it-IT/standard-library/compiler.md)

Il budget totale predefinito per le estensioni è di 1.000.000 di istruzioni VM e 2.000 ms. Il valore zero disabilita il budget corrispondente; i limiti non interrompono una callback nativa bloccante.

`install -r <file>` / `install --requirement=<file>`: [File elenco delle dipendenze](../../../../../VeroScriptPackageManager/Resources/Docs/User/it-IT/index.md).

## Comandi dei moduli nativi

I comandi forniti da un pacchetto installato e abilitato con ruolo nativo `cli` sono disponibili direttamente nel progetto o nell'ambiente di componenti selezionato. Usare i nomi effettivi di comandi e opzioni forniti da quel pacchetto. Selezionare un altro progetto con `--path <directory>` prima delle opzioni del modulo.

Per una libreria locale, ripetere `--cli-module <file>` secondo necessità. I percorsi relativi delle librerie usano la directory di avvio; il caricatore accetta file di libreria, non ricerche in directory o in `PATH`. Usare `.dll` su Windows e il corrispondente `.so`/`.dylib` su Linux/macOS. Posizionare le opzioni di ambiente/backend e i selettori di libreria prima delle opzioni del modulo, poi il comando o lo script; gli argomenti successivi vengono inoltrati invariati.

I nomi dei comandi dei moduli hanno la precedenza sui file con lo stesso nome; usare `./name` per eseguire un file di questo tipo. I comandi/opzioni integrati e i nomi registrati duplicati non possono essere sostituiti. I comandi dei moduli non possono essere combinati con le modalità check, eval, REPL, watch, debug/DAP o output bytecode. `--help` elenca comandi e opzioni registrati; `<command> --help` ne mostra le istruzioni d'uso senza configurarlo né eseguirlo. La registrazione carica comunque il modulo nativo. L'output e le descrizioni dei comandi provengono dal modulo; `--lang` fornisce alle sue callback la lingua selezionata ma non ne traduce automaticamente il testo. La guida CLI di Core e alcuni messaggi di convalida rimangono in inglese.

```text
veroscript my-command arg
veroscript --path ./project --my-option=value my-command arg
veroscript --cli-module ./my-cli-module.dll --my-option=value my-command arg
veroscript --cli-module ./my-cli-module.dll my-command --help
```

## Compilazione parallela e cache incrementale su disco (`CORE-09`, `CORE-11`)

Questi flag si applicano a `--check` sui file sorgente non impacchettati:

- `--compile-threads <n>`: Controlla il parallelismo di compilazione multi-core (`0` seleziona il limite automatico `<= min(75% cores, 8)`, `1` forza la compilazione single-thread esplicita e WebAssembly è sempre single-thread). Le esecuzioni single-thread e multi-thread producono bytecode identico byte per byte e ordine diagnostico deterministico.
- `--incremental-cache <dir>`: Abilita la cache incrementale locale su disco `VSIC v3` (`mod_<sha256_24>.vsic`, quota predefinita di 64 MiB con espulsione basata su mtime, scritture atomiche tramite file temporaneo e rinomina) per il riutilizzo tra processi come `veroscript --check --incremental-cache <dir> main.vs`. Gli shard legacy `VSIC v1`/`v2` e qualsiasi disallineamento di contratto/versione, corruzione degli shard, processori con `Cacheable = false`, avvisi di compilazione o directory non scrivibili invalidano automaticamente la cache o ripiegano silenziosamente sulla compilazione in memoria senza alterare `VSBC`, `.vsapp`/`.vslib` o l'ABI C Interop `0x102`.

```sh
veroscript --check --compile-threads 4 --incremental-cache /absolute/vsic-cache main.vs
```

<!-- docs-navigation -->

---

[Documentazione utente](index.md) · [VeroScript](../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
