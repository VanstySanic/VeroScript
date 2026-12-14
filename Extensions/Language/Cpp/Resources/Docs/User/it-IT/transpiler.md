# Transpiler C++

`VeroScriptCppTranspiler` converte un rigoroso sottoinsieme C++17 che preserva la semantica in codice sorgente VeroScript. Condivide l'AST e la mappatura dei tipi del [frontend C++](frontend.md), ma è indipendente da BindGen e dall'ABI Interop indipendente dal linguaggio.

## Conversione di un singolo file

```powershell
VeroScriptCppTranspiler Resources/Examples/Basic.cpp `
  -o build/Basic.vs `
  --source-map build/Basic.vs.map.json
```

Il risultato contiene il sorgente VeroScript e una source map opzionale a livello di dichiarazione. Il sorgente generato viene validato per default dal compilatore VeroScript e l'output viene scritto solo dopo il successo di parsing, lowering e validazione.

`FTranspileOptions` controlla la validazione del sorgente generato, il percorso del sorgente generato usato per source map e diagnostiche, eventuali tipi host ed enum noti aggiuntivi, gli alias di tipo noti e le mappature esplicite degli attributi. Le corrispondenti opzioni di progetto gestiscono la validazione e le mappature degli attributi per l'output di progetto. Un risultato riuscito contiene `Source`, `SourceMapJson` e le diagnostiche; la modalità progetto restituisce i file generati più il relativo manifest.

La CLI accetta anche mappature ripetibili `--attribute-map cpp=vero`. Gli attributi nei namespace `veroscript::` e `vero::` vengono abbassati direttamente; altri namespace di attributi richiedono una mappatura esplicita. La mappatura è ripetibile in modo da poter tradurre più namespace C++ di fornitori in nomi di annotazioni VeroScript. Il sorgente generato viene validato per default; usare `--no-validate` solo quando una fase di validazione separata è incaricata di controllare i file generati.

Le opzioni CLI sono:

| Opzione | Significato |
| --- | --- |
| `-o`, `--output` | Output VeroScript su singolo file; richiede esattamente un input. |
| `--source-map` | Source map opzionale a livello di dichiarazione per singolo file. |
| `--output-dir` | Abilita la modalità progetto ed emette un sorgente e una mappa per ciascun input. |
| `--manifest` | Percorso del manifest di progetto; predefinito `transpile.manifest.json` nella directory di output. |
| `--attribute-map` | Mappatura esatta e ripetibile da attributo C++ ad annotazione VeroScript. |
| `--no-validate` | Salta la compilazione del sorgente generato; riservato ai test controllati degli strumenti. |
| `--version`, `--help` | Stampa le informazioni di versione o di utilizzo. |

## Conversione di progetto

```powershell
VeroScriptCppTranspiler Source/Types.cpp Source/Game.cpp `
  --output-dir build/generated `
  --manifest build/generated/transpile.manifest.json
```

La modalità progetto analizza e fonde tutti gli input prima di emettere qualsiasi file. Emette un file `.vs` e una source map per ogni input più un manifest deterministico. Il manifest elenca i moduli generati come import impliciti e abilita l'accesso a livello di progetto; passare le stesse politiche al compilatore, al runtime e all'area di lavoro IDE. Le collisioni nei nomi base ricevono hash deterministici del percorso. Dichiarazioni e definizioni corrispondenti di funzioni e variabili globali `extern` vengono fuse prima dell'emissione.

Il manifest di progetto utilizza questi campi stabili:

```json
{
	"version": 1,
	"kind": "veroscript.transpiled-project",
	"allowProjectWideAccess": true,
	"modulePaths": ["Types.vs"],
	"implicitImportPaths": ["Types.vs"],
	"files": [
		{
			"input": "Source/Types.cpp",
			"source": "Types.vs",
			"sourceMap": "Types.vs.map.json"
		}
	]
}
```

Il manifest, i sorgenti generati e le source map devono provenire dalla stessa esecuzione di transpilazione. I percorsi nei campi dei file generati sono relativi al progetto.

## Sottoinsieme supportato

Il sottoinsieme supportato include codice basato su valori, namespace, enum, classi e struct, costruttori, metodi, globali, contenitori, `this->member`, `static_cast` scalari, alias `typedef`/`using`, stringhe raw ordinarie e `u8`, nonché `throw` tipizzato, `try`/`catch`, gestori catch-all e rilancio (rethrow). I template di alias vengono espansi nei tipi di dichiarazione strutturati. I template di classe, struct e funzione libera con soli parametri `typename`/`class`, inclusi gli argomenti di tipo predefiniti finali, vengono abbassati in generici aperti VeroScript. Gli inizializzatori degli enum C++ utilizzano lo stesso valutatore controllato del frontend. Sono supportati i membri dati `inline static` e i membri dati `static` non inline con una definizione corrispondente.

Gli attributi sulle dichiarazioni vengono abbassati in annotazioni VeroScript. Gli attributi espliciti usano `@Name`; gli attributi C++ sui parametri vengono rifiutati dal transpiler C++ perché attualmente non supporta la loro mappatura sulle annotazioni dei parametri di VeroScript, sebbene BindGen li conservi nel catalogo. Distruttori e dichiarazioni `friend` supportate vengono abbassati ove la loro semantica sia rappresentabile; le definizioni `friend` inline non sono accettate. La modalità progetto risolve le dichiarazioni corrispondenti tra gli input. I corpi dei metodi ordinari restano nel rispettivo modulo di definizione; i membri speciali e i dati statici mantengono i requisiti di collocazione nello stesso file previsti dal core.

## Semantica rifiutata

Operazioni di proprietà, accesso arbitrario tramite puntatori, RTTI, coroutine, funzionalità avanzate dei template C++, funzionalità della libreria standard non supportate, proprietà condivisa, globali `extern` non risolte, costrutti di allocazione e storage, campi o globali riferimento, `constexpr`/`consteval`/`constinit`/`noexcept` non supportati, `goto` e forme non supportate di attributi o `friend` vengono rifiutati. Il transpiler non elimina mai silenziosamente una funzionalità semantica che non può rappresentare.

Liste di parametri template locali ai metodi, chiamate con argomenti espliciti a template di funzione C++, parametri non di tipo, pack, specializzazioni, SFINAE, concept ed espressioni dipendenti a tempo di compilazione restano fuori dal sottoinsieme che preserva la semantica. Un alias generico referenziato all'interno di un corpo di funzione opaco, una sequenza di token `friend` o un inizializzatore viene rifiutato perché la sostituzione testuale non può preservare le regole di ricerca del C++.

La fusione di progetto non è un linker. Le definizioni qualificate di namespace restano dichiarazioni di namespace. Funzioni o variabili duplicate con linkage interno producono `cpp.merge.internal_linkage_collision`; lo strumento non le rinomina né seleziona una definizione in base all'ordine degli input. Gli output multipli vengono consolidati insieme affinché una source map non possa rimanere disallineata rispetto al sorgente generato.

La validazione di progetto compila il grafo finale dei moduli generati con le politiche di visibilità del manifest. Gli errori vengono mappati nuovamente ai file C++ originali. Una fusione che non può preservare l'ambito di ricerca di un costruttore/distruttore viene rifiutata. Le definizioni fuori classe per i template di classe rimangono non supportate e producono una diagnostica esplicita.

## Tipi numerici e letterali interi

Le variabili locali e i target di `static_cast` utilizzano la stessa mappatura di piattaforma delle firme delle dichiarazioni. I letterali interi selezionano il proprio tipo usando il modello dati C++17 della piattaforma di compilazione dello strumento, quindi usano i suffissi dello script; ottali, binari e separatori di cifre mantengono i propri valori. I letterali in virgola mobile esadecimali e i letterali `long double` vengono rifiutati esplicitamente. Le conversioni numeriche richiedono valori compresi nell'intervallo di destinazione e segnalano altrimenti errori di intervallo dello script; il codice che fa affidamento sul troncamento per narrowing del C++ o sulla promozione con segno misto richiede una riscrittura esplicita.

`std::pair<T,U>` viene mappato al builtin soft `pair<T,U>` del core. Se un template utente visibile con lo stesso nome e la stessa arità catturasse quel tipo, la transpilazione fallisce con `cpp.transpile.standard_pair_shadowed`, anche in modalità progetto e con la validazione del sorgente generato disabilitata. Rinominare il template utente oppure fornire un adattatore esplicito. Template di arità diversa o in namespace non correlati possono coesistere.

I parametri template di VeroScript non possono oscurare (shadow) un tipo globale o un alias ordinario. Tali dichiarazioni C++ vengono rifiutate con `cpp.transpile.template_parameter_shadow_unsupported` prima dell'output, inclusa la modalità progetto e la validazione del sorgente generato disabilitata. Rinominare il parametro template C++ prima di transpilare. I template di alias sono risolti strutturalmente e mantengono i propri binding dei parametri.

I tipi di dichiarazione strutturati utilizzano nomi di tipi utente assoluti, inclusi gli argomenti template annidati, in modo che spostare dichiarazioni tra namespace di output non possa riassociarli. I tipi base mantengono i rispettivi ambiti di ricerca originali. La grammatica di ereditarietà di destinazione non può esprimere una base globale nascosta da un omonimo lessicale; questo caso fallisce prima dell'output con `cpp.transpile.global_base_shadowed`, anche quando la validazione del sorgente generato è disabilitata. Le basi costituite da contenitori builtin e le basi da parametro di tipo dipendente vengono rifiutate con `cpp.transpile.base_type_unsupported`; l'ereditarietà richiede un tipo record noto.

<!-- docs-navigation -->

---

[Documentazione utente](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../en-US/transpiler.md) · [de-DE](../de-DE/transpiler.md) · [es-ES](../es-ES/transpiler.md) · [fr-FR](../fr-FR/transpiler.md) · [it-IT](transpiler.md) · [ja-JP](../ja-JP/transpiler.md) · [ko-KR](../ko-KR/transpiler.md) · [pt-BR](../pt-BR/transpiler.md) · [ru-RU](../ru-RU/transpiler.md) · [zh-CN](../zh-CN/transpiler.md) · [zh-TW](../zh-TW/transpiler.md)
