# Binding host e cataloghi di binding

I binding host espongono funzioni, tipi, membri e metadati da un host C++ a VeroScript. Un catalogo di binding è una descrizione JSON di tale interfaccia pubblica. La CLI può validarlo e formattarlo e può caricare uno o più cataloghi durante la verifica o l'esecuzione di uno script.

Un catalogo è un contratto di interfaccia. Non sostituisce il codice di registrazione C++ e non fornisce da solo alcuna implementazione runtime. Una voce nel catalogo significa che il compilatore può vedere quella voce; l'host deve comunque registrare l'implementazione corrispondente prima che lo script venga eseguito.

## File di catalogo e versione

L'oggetto di primo livello contiene i campi seguenti. I campi array possono essere omessi quando si importa un catalogo; l'esportazione dall'host li scrive tutti. Il campo obbligatorio `version` deve essere l'intero `1`.

| Campo | Tipo | Descrizione |
| --- | --- | --- |
| `version` | Intero | Versione del formato del catalogo di binding; attualmente `1`. |
| `functions` | Array | Descrizioni delle funzioni host chiamabili dagli script. |
| `genericTypeTemplates` | Array | Descrizioni dei template di tipi host generici. |
| `types` | Array | Classi, struct, enum host e relativi membri. |
| `typeAliases` | Array | Descrizioni degli alias di tipo dell'host. |
| `annotations` | Array | Vocabolario delle annotazioni per reflection, strumenti e documentazione. |

Un catalogo vuoto completo può essere scritto come:

```json
{
	"version": 1,
	"functions": [],
	"genericTypeTemplates": [],
	"types": [],
	"typeAliases": [],
	"annotations": []
}
```

Salvare il file come `.json`. L'etichetta `json` sul blocco di codice è solo l'etichetta per l'evidenziazione della sintassi nella documentazione; non rende il JSON uno script `.vs`.

## Descrizioni delle funzioni

Ogni oggetto in `functions` richiede almeno `name`, `returnType` e `paramTypes`:

| Campo | Tipo | Obbligatorio | Descrizione |
| --- | --- | --- | --- |
| `name` | Stringa | Sì | Nome visibile agli script. |
| `returnType` | Stringa | Sì | Nome del tipo nello script, ad esempio `int`, `string` o `object`. |
| `paramTypes` | Array di stringhe | Sì | Tipi dei parametri nello stesso ordine della registrazione C++. |
| `documentation` | Stringa | No | Documentazione della funzione. |
| `paramNames` | Array di stringhe | No | Nomi dei parametri in ordine di parametro. |
| `paramDocumentation` | Array di stringhe | No | Documentazione dei parametri in ordine di parametro. |
| `returnDocumentation` | Stringa | No | Documentazione del valore di ritorno. |
| `annotations` | Array di oggetti | No | Istanze di annotazione sulla funzione. |
| `paramAnnotations` | Array di array di oggetti | No | Annotazioni sui parametri; le posizioni esterne corrispondono a `paramTypes`. |
| `returnHostTypeName` | Stringa | No | Nome del tipo host o firma per un ritorno `object`, `enum` o `function`. |
| `paramHostTypeNames` | Array di stringhe | No | Nomi dei tipi host paralleli a `paramTypes`. |
| `returnElementTypeName` | Stringa | No | Tipo degli elementi per un contenitore unario in ritorno. |
| `paramElementTypeNames` | Array di stringhe | No | Tipi degli elementi per parametri contenitore unari. |
| `returnKeyTypeName` | Stringa | No | Tipo della chiave per una mappa in ritorno. |
| `returnValueTypeName` | Stringa | No | Tipo del valore per una mappa in ritorno. |
| `paramKeyTypeNames` | Array di stringhe | No | Tipi delle chiavi per parametri mappa. |
| `paramValueTypeNames` | Array di stringhe | No | Tipi dei valori per parametri mappa. |
| `paramFlags` | Array di interi | No | Modalità di passaggio dei parametri; se omesso, tutti i parametri sono passati per valore. |
| `typeParams` | Array di stringhe | No | Parametri di tipo di una funzione host generica. |
| `scriptReturnTypeName` | Stringa | No | Tipo di ritorno utilizzato sul lato script di una chiamata generica. |
| `genericHostObjectCast` | Booleano | No | Abilita la conversione generica di oggetti host per la corrispondente registrazione generica. |

Ogni array parallelo utilizza le stesse posizioni dei parametri: `paramHostTypeNames[1]` e `paramFlags[1]` descrivono `paramTypes[1]`. Lunghezze o posizioni incoerenti devono essere corrette secondo la diagnostica del validatore CLI.

### Nomi di tipo e metadati dei contenitori

`returnType` e `paramTypes` utilizzano i nomi di tipo supportati dai binding host:

| Categoria di tipo | Nomi accettati |
| --- | --- |
| Tipi primitivi e callable | `void`, `bool`, `char`, `short`, `int`, `long`, `float`, `double`, `string`, `wstring`, `unsigned`, `unsigned int`, `unsigned char`, `unsigned short`, `unsigned long`, `int8`, `uint8`, `int16`, `uint16`, `int32`, `uint32`, `int64`, `uint64`, `enum`, `function`, `fn` |
| Oggetto host | `object`, `HostObject` |
| Contenitori unari | `array`, `DynamicArray`, `set`, `DynamicSet`, `multiset`, `MultiSet`, `ordered_multiset`, `OrderedMultiSet`, `queue`, `stack`, `deque`, `channel`, `priority_queue`, `PriorityQueue` |
| Mappe | `map`, `DynamicMap`, `ordered_map`, `OrderedMap`, `multimap`, `MultiMap`, `ordered_multimap`, `OrderedMultiMap` |

I tipi di elemento, chiave e valore dei contenitori sono memorizzati in campi di metadati separati:

| Tipo | Campi di ritorno | Campi di parametro |
| --- | --- | --- |
| `array`, set, code, stack, deque, `channel` e code di priorità | `returnElementTypeName` | `paramElementTypeNames` |
| `map`, `ordered_map`, `multimap` e `ordered_multimap` | `returnKeyTypeName`, `returnValueTypeName` | `paramKeyTypeNames`, `paramValueTypeNames` |
| `object`, `enum` e `function` | `returnHostTypeName` | `paramHostTypeNames` |

Ad esempio, una funzione che restituisce un oggetto host `Widget` e accetta `array<int>` e `map<string,double>` può descrivere i propri tipi come segue:

```json
{
	"name": "inspect_widget",
	"returnType": "object",
	"paramTypes": ["array", "map"],
	"returnHostTypeName": "Widget",
	"paramElementTypeNames": ["int", ""],
	"paramKeyTypeNames": ["", "string"],
	"paramValueTypeNames": ["", "double"]
}
```

### Flag dei parametri

Ogni elemento di `paramFlags` è una maschera di bit:

| Valore | Significato |
| --- | --- |
| `0` | Passato per valore. |
| `1` (`0x01`) | Riferimento non-`const`. |
| `3` (`0x01 | 0x02`) | Riferimento `const`. |

Altre combinazioni di bit non sono valide; il bit `const` è valido solo insieme al bit di riferimento. I flag devono corrispondere alla firma C++ registrata. Un catalogo non può trasformare una funzione C++ per valore in una funzione per riferimento.

## Tipi host e membri

Ogni oggetto in `types` richiede `name` e `kind`. `kind` deve essere `enum`, `struct` o `class`:

| Campo | Tipo | Descrizione |
| --- | --- | --- |
| `name` | Stringa | Nome visibile agli script. |
| `kind` | Stringa | `enum`, `struct` o `class`. |
| `documentation` | Stringa | Documentazione del tipo. |
| `annotations` | Array di oggetti | Istanze di annotazione sul tipo. |
| `inheritable` | Booleano | Indica se il tipo consente la derivazione. |
| `scopedEnum` | Booleano | Indica se un enum utilizza semantica di accesso con ambito (scoped). |
| `hasClone` | Booleano | Indica se è fornito un comportamento di copia. |
| `hasEquals` | Booleano | Indica se è fornito il confronto di uguaglianza. |
| `hasHash` | Booleano | Indica se è fornito l'hashing. |
| `hasSubclass` | Booleano | Indica se è supportata la costruzione di sottoclassi host. |
| `genericTemplateName` | Stringa | Template host generico da cui questo tipo è stato istanziato. |
| `genericTypeArguments` | Array di stringhe | Argomenti di tipo effettivi per il template generico. |
| `members` | Array di oggetti | Costruttori, metodi, proprietà, campi o membri enum. |

Ogni membro richiede `kind`; i membri ordinari richiedono anche `name`. I valori supportati per `kind` sono:

| `kind` | Significato |
| --- | --- |
| `constructor` | Costruttore; il suo nome può essere una stringa vuota. |
| `method` | Metodo di istanza. |
| `staticMethod` | Metodo statico. |
| `propertyGetter` | Getter di proprietà. |
| `propertySetter` | Setter di proprietà. |
| `enumMember` | Membro enum. |
| `field` | Campo di istanza. |
| `staticConstant` | Costante statica. |

I membri accettano i campi di documentazione, annotazione, parametro, ritorno e metadati di tipo delle funzioni. Supportano inoltre:

| Campo | Tipo | Descrizione |
| --- | --- | --- |
| `enumValue` | Intero | Valore enum; deve essere un intero JSON esatto nell'intervallo sicuro dei numeri JSON. |
| `enumValueInt64` | Stringa | Valore enum completo a 64 bit con segno; usarlo al di fuori dell'intervallo esatto dei numeri JSON. |
| `operator` | Booleano | Indica se il membro è un operatore. |
| `constMethod` | Booleano | Indica se il metodo è `const`. |
| `mutableThis` | Booleano | Indica se il metodo può mutare l'oggetto corrente. |
| `nativeName` | Stringa | Nome nativo dell'host; il nome visibile allo script è `name`. |

I membri usano gli stessi significati per `returnType`, `paramTypes` e `paramFlags` delle funzioni. Usare `enumMember` per le voci di enum. Per un valore al di fuori dell'intervallo esatto degli interi JSON, non scrivere un numero JSON approssimato in `enumValue`; scrivere invece la sua rappresentazione decimale in `enumValueInt64`.

I membri non enum richiedono `returnType`. Costruttori, metodi, metodi statici e setter di proprietà richiedono `paramTypes`, usando `[]` per una firma senza argomenti. I membri enum richiedono `enumValue` o `enumValueInt64`.

## Template generici e alias di tipo

### `genericTypeTemplates`

Ogni template generico contiene:

| Campo | Tipo | Obbligatorio | Descrizione |
| --- | --- | --- | --- |
| `name` | Stringa | Sì | Nome del template. |
| `arity` | Intero da `1` a `255` | Sì | Numero di parametri di tipo. |
| `documentation` | Stringa | No | Documentazione del template. |

### `typeAliases`

Ogni alias contiene:

| Campo | Tipo | Obbligatorio | Descrizione |
| --- | --- | --- | --- |
| `name` | Stringa | Sì | Nome dell'alias. |
| `typeParams` | Array di stringhe | Sì | Parametri di tipo dell'alias; può essere vuoto. |
| `targetTypeName` | Stringa | Sì | Nome del tipo di destinazione. |
| `documentation` | Stringa | No | Documentazione dell'alias. |

Ad esempio:

```json
{
	"version": 1,
	"genericTypeTemplates": [
		{ "name": "Box", "arity": 1, "documentation": "A generic host box." }
	],
	"typeAliases": [
		{
			"name": "WidgetId",
			"typeParams": [],
			"targetTypeName": "int",
			"documentation": "The identifier used by the host."
		}
	]
}
```

## Vocabolario e istanze di annotazioni

L'array di primo livello `annotations` è un vocabolario di annotazioni. Ogni voce supporta:

| Campo | Tipo | Descrizione |
| --- | --- | --- |
| `name` | Stringa | Nome dell'annotazione. |
| `detail` | Stringa | Breve descrizione di categoria o firma. |
| `documentation` | Stringa | Documentazione dell'annotazione. |
| `arguments` | Array di oggetti | Descrizioni degli argomenti dell'annotazione. |
| `caseSensitive` | Booleano | Predefinito `true`; `false` ignora maiuscole/minuscole ASCII per questa definizione. |
| `targets` | Intero | Maschera di bit dei target, predefinita `131071` (tutti i target supportati); i valori validi sono compresi tra `1` e `131071`. |

I nomi mantengono la grafia del sorgente. Le registrazioni sovrapposte vengono rifiutate quando le rispettive grafie accettate si intersecano. I nomi degli argomenti e le chiavi dei metadati rimangono sensibili alle maiuscole/minuscole. Ogni descrizione di argomento può anche contenere un array ricorsivo `children` della stessa forma; descrive argomenti annidati, non valori eseguibili. Usare `FHostBindingRegistry::RegisterAnnotation(..., Targets, CaseSensitive)` per la registrazione nativa. I metadati del catalogo non installano callback di processori.

Ogni argomento del vocabolario supporta `name`, `detail` e `documentation`. Un vocabolario documenta i nomi di annotazione disponibili; non applica automaticamente un'annotazione a una funzione o a un tipo.

Il campo `annotations` su una funzione, un tipo o un membro contiene istanze di annotazione:

```json
{
	"name": "HOST_FUNCTION",
	"arguments": [
		{ "name": "Category", "value": "Examples|Math" },
		{ "name": "ReadOnly" }
	]
}
```

Il campo `value` può essere omesso. L'omissione indica un argomento flag senza valore; `"value": ""` indica che l'argomento ha esplicitamente come valore la stringa vuota. Questi due significati sono distinti. `paramAnnotations` è un array bidimensionale di istanze di annotazione sui parametri e le sue posizioni esterne devono corrispondere a `paramTypes`.

Ottenere l'[esempio di catalogo di binding](../../../../../../../VeroScript/Resources/Scripts/examples/bindings.sample.json) dalla documentazione integrata di Resources e salvarne una copia come `bindings.sample.json` in una directory di lavoro scrivibile. Esso illustra metadati di annotazioni personalizzati e tipi host; non presumere che un archivio SDK funzionale lo contenga. Eseguire i comandi seguenti da tale directory e sostituire `app.vs` con il proprio script.

## Validazione, formattazione e caricamento

La CLI fornisce comandi per la manutenzione dei cataloghi:

```powershell
veroscript bindings validate bindings.sample.json
veroscript bindings format bindings.sample.json
veroscript bindings format bindings.sample.json -o formatted-bindings.json
```

Senza `-o` o `--output`, `bindings format` riscrive il catalogo di input. Con un percorso di output scrive invece quel file. Lo standard output contiene una conferma di scrittura, non il JSON formattato; leggere il risultato dal file di output.

`validate` controlla i tipi JSON, i campi obbligatori, i valori enum supportati, gli array paralleli e gli intervalli numerici. `format` emette il JSON nel formato stabile della toolchain. Quando si formatta verso un nuovo file, utilizzare un percorso temporaneo e verificare il risultato prima di sostituire l'originale.

Caricare uno o più cataloghi durante la verifica o l'esecuzione di uno script tramite l'opzione ripetibile `--binding-catalog`:

```powershell
veroscript --binding-catalog bindings.sample.json app.vs
```

Un catalogo importato fornisce visibilità e metadati in fase di compilazione. Le descrizioni importate di funzioni e membri non sostituiscono i callback runtime; se l'host non ha registrato l'implementazione corrispondente, lo script può comunque fallire a runtime.

L'importatore applica inoltre limiti sulle risorse: dimensione massima del file `128 MiB`, `4,194,304` valori JSON e profondità di annidamento `256`. Questi limiti impediscono che un catalogo consumi risorse eccessive durante la validazione.

## Registrazione dei binding in C++

Un host embedded utilizza normalmente `VeroScriptSession` per registrare i binding. Il confine pubblico di registrazione comprende:

- `RegisterNative` per funzioni native semplici o funzioni strutturate con metadati dei parametri.
- `RegisterHostType` per classi, struct ed enum host.
- `RegisterHostMember` per costruttori, metodi, membri statici, proprietà e campi.
- `RegisterHostOperator` per gli operatori sui tipi host.
- `RegisterHostTypeClone` per il comportamento di copia dei tipi host.
- `SetHostTypeInheritable` e `SetHostEnumScoped` per la semantica di tipi ed enum.
- `RegisterHostTypeSubclassFactory` per la costruzione di istanze di tipi host derivabili.
- `RegisterGenericHostTypeTemplate` e `InstantiateGenericHostType` per i template di tipi host generici.
- `GetBindingCatalog` per leggere il catalogo esportato dalla sessione corrente.

Dopo la registrazione lato host, esportare il catalogo ed eseguire il validatore CLI affinché documentazione, controllo statico e registrazione runtime restino allineati. I membri host statici sono normalmente accessibili come `Type.staticMethod(...)`; le costanti host usano `Type::Constant`. Per il ciclo di vita generale dell'engine e l'utilizzo di `CheckSource`/`RunSource` o `CheckFile`/`RunFile`, vedere [Integrazione host](embedding.md).

## Argomenti oggetto host nullable

Un membro host statico il cui parametro esplicito è un `HostObject` può ricevere `nullptr` dallo script. Il callback riceve un handle di oggetto host vuoto e deve controllarlo prima di dereferenziare il payload. Un ricevitore di istanza null rimane comunque non valido; questa regola si applica all'argomento esplicito di una chiamata host statica nullable.

## Principi di compatibilità

Un catalogo di binding fa parte dell'interfaccia pubblica. Aggiungere una funzione o un membro è normalmente un'estensione compatibile; rimuovere una voce, modificare il tipo o il flag di riferimento di un parametro, cambiare un valore enum, cambiare il nome di un tipo host o modificare la visibilità di un membro può compromettere gli script. Quando si aggiorna un catalogo o i binding host, eseguire insieme la validazione del catalogo, i controlli sugli script e i test di integrazione del progetto di destinazione.

## Overload host

<a id="host-overload-resolution"></a>

I metodi host ordinari di istanza/statici e le funzioni libere native supportano gli overload in base ai tipi canonici dei parametri e ai qualificatori di riferimento. La registrazione rifiuta firme di parametri duplicate e differenze limitate al solo tipo di ritorno. Le chiamate usano i tipi degli argomenti, le conversioni numeriche e le regole di fallback dei variant; i candidati con pari punteggio vengono diagnosticati come ambigui. I membri host con nome mantengono identità native stabili derivate dalla firma. Costruttori e operatori mantengono i propri protocolli esistenti. `FindFunction` per solo nome restituisce null per un insieme di overload; enumerare `GetFunctions()` per ispezionare ciascuna dichiarazione e la relativa documentazione. L'esportazione/importazione del catalogo di binding preserva ogni overload. Le registrazioni esistenti a firma singola utilizzano le stesse API pubbliche.

Omettere `ref` preserva il comportamento nativo di input per valore/handle; sostituire lo storage del chiamante richiede comunque `ref` esplicito. Un overload per valore prevale su un input implicito per riferimento compatibile. I riferimenti espliciti preservano tipo di storage e mutabilità; `const ref` accetta variabili `const`. Le estensioni di compilazione conservano ogni overload. VM, Mixed, JIT e Core AOT condividono la selezione del core. L'esportazione sorgente C++ autonoma mantiene il proprio contratto bridge separato con linkage C e segnala gli overload host con nome non supportati con un suggerimento verso Core AOT.

## Metadati nei callback nativi

`IScriptCallInvoker::GetActiveModule()` espone metadati semantici presi in prestito e di sola lettura durante il callback nativo corrente. Un host di esecuzione può restituire `nullptr` quando non sono disponibili. Non conservare tale puntatore, l'invoker preso in prestito o riferimenti ai metadati dopo il ritorno dal callback; un valore trattenuto o un proprietario di programma non estende questo contratto di prestito del callback.

<!-- docs-navigation -->

---

[Documentazione utente](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../en-US/bindings.md) · [de-DE](../de-DE/bindings.md) · [es-ES](../es-ES/bindings.md) · [fr-FR](../fr-FR/bindings.md) · [it-IT](bindings.md) · [ja-JP](../ja-JP/bindings.md) · [ko-KR](../ko-KR/bindings.md) · [pt-BR](../pt-BR/bindings.md) · [ru-RU](../ru-RU/bindings.md) · [zh-CN](../zh-CN/bindings.md) · [zh-TW](../zh-TW/bindings.md)
