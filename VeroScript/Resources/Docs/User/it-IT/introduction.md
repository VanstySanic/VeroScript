# Introduzione a VeroScript

VeroScript è un linguaggio di scripting multipiattaforma progettato per l'uso embedded. Adotta una sintassi familiare in stile C++, ma dispone di un proprio sistema di tipi, di un proprio sistema di moduli e di un proprio runtime. I file sorgente utilizzano l'estensione `.vs`.

Il runtime nativo e gli SDK hanno come target Windows, Linux e macOS. Gli host browser e JavaScript usano l'[SDK WebAssembly](../../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/it-IT/index.md); Android e iOS usano gli [adattatori mobili sperimentali](../../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/User/it-IT/index.md). I componenti, i backend di esecuzione e i pacchetti disponibili dipendono dal target e dalla versione del prodotto; consulta [Installazione e distribuzione](../../../../../VeroScriptInstaller/Resources/Docs/User/it-IT/index.md) e la relativa guida SDK per i requisiti di distribuzione.

VeroScript è utile quando parte della logica di un'applicazione deve essere sviluppata, verificata, eseguita e ricaricata indipendentemente dal programma host. Esempi tipici includono logica di gioco, strumenti per editor, attività di automazione ed estensioni di applicazioni.

VeroScript non è un sottoinsieme del C++ né un interprete in grado di eseguire sorgenti C++ arbitrari. La sua sintassi e il suo modello a oggetti si ispirano al C++, ma il linguaggio definisce la propria semantica dei tipi, il proprio modello di memoria e le proprie funzionalità di runtime.

## Modello di esecuzione

Uno script segue generalmente questo percorso dal sorgente all'esecuzione:

```text
.vs source file
  -> preprocessing
  -> lexical and syntactic analysis
  -> semantic analysis and compilation
  -> bytecode
  -> execution by the VeroScript VM
```

Il preprocessore supporta compilazione condizionale, macro simili a oggetti e simili a funzioni, stringificazione, concatenazione di token e inclusione di file. Il compilatore esegue controllo dei tipi, risoluzione degli overload, istanziazione dei generici, controlli di ereditarietà e altre analisi semantiche. I moduli sono organizzati con `import` ed `export`; il caricatore di moduli risolve i percorsi dei moduli, le importazioni implicite, le dipendenze dei pacchetti e i cicli di importazione.

L'esecuzione regolare si basa sulla macchina virtuale e utilizza per impostazione predefinita il backend misto. Sulle piattaforme supportate è possibile usare un backend di esecuzione più veloce, mentre la VM rimane disponibile come fallback. VeroScript può inoltre generare cache di bytecode per ridurre il lavoro di compilazione agli avvii successivi.

Vedi [Strumento a riga di comando — Selezione del backend](../../../../../VeroScriptCli/Resources/Docs/User/it-IT/index.md#cli-backend-policy).

Le prestazioni dipendono dal carico di lavoro e dal backend. Misura un'esecuzione rappresentativa in stile release, mantieni fissi input e backend e consenti un normale warm-up prima di trarre conclusioni. Le cache di compilazione riducono il costo di compilazione all'avvio; non modificano il costo del lavoro effettivo dello script.

## Ambito del linguaggio

La tabella seguente offre una rapida panoramica del linguaggio. Sintassi e regole dettagliate si trovano nel corrispondente riferimento del linguaggio.

| Area | Funzionalità principali |
| --- | --- |
| Valori primitivi | Interi, valori in virgola mobile, booleani, stringhe, stringhe wide, enumerazioni e `nullptr` |
| Strutture dati | Array, mappe, insiemi, code, stack, deque, code di priorità e canali |
| Sistema di tipi | `struct`, `class`, `interface`, namespace, alias di tipo e controllo degli accessi |
| Programmazione a oggetti | Ereditarietà, interfacce, metodi virtuali, override, membri statici, costruttori e distruttori |
| Generici e overload | Tipi e funzioni generiche, vincoli `where`, `requires` e `concept`, parametri di tipo/valore predefiniti e overload di funzioni/metodi/operatori |
| Funzioni | Argomenti predefiniti, argomenti variadici, parametri per riferimento, valori di ritorno per riferimento, alias di riferimento, valori funzione, lambda e catture per riferimento |
| Flusso di controllo | Condizioni, cicli, `foreach`, `switch`, salti, etichette e istruzioni `return` |
| Libreria standard | Stringhe, percorsi, matematica, formattazione, file, input/output e concorrenza |

Usa `struct` per dati con semantica a valore e `class` per dati con identità e ciclo di vita condivisi. Interfacce, ereditarietà, dispatch virtuale e generici sono i meccanismi principali per costruire astrazioni riutilizzabili negli script.

## Esecuzione di uno script

Usa lo strumento a riga di comando per eseguire direttamente uno script:

```powershell
veroscript hello.vs
```

I comandi comuni includono:

```powershell
# Verifica senza eseguire
veroscript --check hello.vs

# Avvia in modalità debug
veroscript --debug hello.vs

# Impacchetta come applicazione eseguibile
veroscript --emit-package app.vsapp hello.vs
```

Uno script deve fornire un punto di ingresso `main`. Il punto di ingresso può restituire `int` o `void`. `int main` è consigliato perché il suo valore di ritorno diventa il codice di uscita del processo; `void main` rimane supportato ed è trattato come un'uscita riuscita. Le due forme comuni sono:

```VeroScript
int main()
{
	print("Hello, World!");
	return 0;
}
```

```VeroScript
int main(string[] args)
{
	print(len(args));
	return 0;
}
```

Gli argomenti della riga di comando sono disponibili tramite `args`; il percorso dello script stesso non è incluso in `args`.

VeroScript utilizza tre formati di file comuni: `.vsapp` è un pacchetto applicazione eseguibile, `.vslib` è un pacchetto libreria importato da altri script e `.vsbc` è un file di cache bytecode. Un pacchetto libreria non può essere eseguito direttamente come applicazione.

## Integrazione in un host C++

Uno dei casi d'uso principali di VeroScript è l'integrazione in un'applicazione C++. L'host può caricare o compilare script, chiamare funzioni, metodi e costruttori di script ed esporre funzionalità dell'host agli script. I binding disponibili includono funzioni native, tipi host, campi, metodi, operatori, tipi generici e alias di tipo.

`VeroScriptEngine` fornisce punti di ingresso di alto livello per verificare ed eseguire script. `VeroScriptSession` è destinato alle integrazioni che richiedono un controllo più fine su moduli, binding e stato di runtime. L'host può inoltre ricevere callback di diagnostica, output e debug, nonché ispezionare o modificare tipi, campi e variabili globali degli script.

Gli host non C++ possono utilizzare l'ABI C11/C++17 `VeroScriptInterop`. Questa fornisce chiamate cross-language, binding host, pacchetti, JSON di reflection, serializzazione e callback tramite handle opachi di sessione e valore senza richiedere layout di oggetti C++. Le integrazioni browser e WebAssembly utilizzano l'SDK separato `VeroScriptWebAssembly`, che offre un wrapper TypeScript, la scoperta del catalogo lingue, il controllo/esecuzione di sorgenti in memoria e file importati virtuali.

L'hot reload è opt-in e disabilitato per impostazione predefinita. Variabili globali, oggetti, contenitori e closure compatibili possono migrare, incluso `this` catturato, quando l'identità della funzione e i nomi e tipi delle catture rimangono compatibili. Canali attivi, modifiche di tipo incompatibili e layout di cattura cambiati vengono rifiutati. Gli effetti collaterali dell'host nativo rimangono al di fuori della transazione di stato dello script.

## Strumenti e AOT

Gli strumenti del linguaggio condividono le basi di preprocessamento e analisi semantica del compilatore. Possono fornire diagnostiche, struttura del documento, token semantici, navigazione, informazioni al passaggio del mouse, completamento, guida alla firma, ricerca riferimenti, rinomina e formattazione. Il debugger utilizza DAP ed esegue tramite il percorso VM.

Per le distribuzioni che non necessitano di caricamento dinamico, il backend AOT può generare sorgente C++17 e passare il risultato a un compilatore nativo. L'esecuzione AOT e quella VM sono scelte di distribuzione diverse; quella più adatta dipende dai requisiti di build, distribuzione e debug dell'applicazione host.

## Note sulla versione

Questo documento descrive le funzionalità pubbliche attuali di VeroScript. Script, cache bytecode, pacchetti e binding host devono utilizzare versioni compatibili.

VeroScript mantiene deliberatamente un proprio confine di runtime. La release attuale non fornisce la semantica dei puntatori negli script; le clausole `requires (...)` in coda, le dichiarazioni `concept`, le abbreviazioni `template<Concept T>` (nell'ambito v1 documentato), `__VA_OPT__` per le macro variadiche, le catture per riferimento, i valori di ritorno per riferimento e la reflection a runtime sono funzionalità pubbliche soggette alle regole di tipo e ciclo di vita proprie di VeroScript. Le interfacce grafiche utente sono esterne al runtime principale.

Inizia dalla [pagina iniziale della documentazione](../../../../../Resources/Docs/User/it-IT/index.md). Consulta [Basi del linguaggio](language-basics/index.md) per sintassi e semantica, [Riferimento della libreria standard](standard-library/index.md) per le API di libreria e [Toolchain](../../../../../Resources/Docs/User/it-IT/toolchain/index.md) per riga di comando, debug, AOT, integrazione host, WebAssembly/WASM e SDK Interop.

<a id="backend-selection"></a>

## Selezione del backend di servizio

Quando un host o la CLI fornisce un ambiente di moduli installato o distribuito, un backend omesso eredita il valore `services.<service>.backend` di tale ambiente. Senza una scelta configurata, `auto` prova i candidati abilitati in ordine crescente di ID backend e sceglie la prima factory compatibile che può essere creata. ID espliciti, factory e richieste di file/directory hanno la precedenza; un errore non seleziona un altro ID. Gli ID identificano i backend di servizio, come `asmjit`; i nomi di installazione identificano i pacchetti, come `vs-asmjit`.

`auto` sovrascrive esplicitamente un valore predefinito dell'ambiente. `none` disabilita un servizio; anche un valore backend vuoto memorizzato esplicitamente indica disabilitato. Un valore omesso è diverso da un valore vuoto memorizzato. La VM assemblata di un prodotto funge da fallback solo quando la selezione automatica dei pacchetti non trova alcun interprete utilizzabile. Un JIT opzionale mancante lascia la modalità Mixed sulla VM; il JIT forzato richiede un backend compatibile disponibile. Un servizio obbligatorio segnala un errore se nessun candidato funziona.

La selezione viene eseguita durante la creazione e la preparazione della factory, mai durante l'esecuzione della logica applicativa. Non riesegue operazioni dopo un errore a runtime. I domini dell'interprete rimangono fissi dopo l'avvio dell'esecuzione. Quote, cancellazione, pulizia limitata, debug e hot reload mantengono le proprie regole di esecuzione esistenti. Factory e istanze mantengono i propri proprietari di modulo/ambiente.

<!-- docs-navigation -->

---

[Documentazione utente](index.md) · [VeroScript](../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../en-US/introduction.md) · [de-DE](../de-DE/introduction.md) · [es-ES](../es-ES/introduction.md) · [fr-FR](../fr-FR/introduction.md) · [it-IT](introduction.md) · [ja-JP](../ja-JP/introduction.md) · [ko-KR](../ko-KR/introduction.md) · [pt-BR](../pt-BR/introduction.md) · [ru-RU](../ru-RU/introduction.md) · [zh-CN](../zh-CN/introduction.md) · [zh-TW](../zh-TW/introduction.md)
