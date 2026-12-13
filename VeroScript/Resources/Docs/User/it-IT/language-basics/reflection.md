# Riflessione

VeroScript fornisce riflessione a runtime per interrogare moduli, tipi, ereditarietà, variabili globali, funzioni libere, campi, metodi, membri di enum e metadati di dichiarazione. Le operazioni tipizzate possono anche accedere ai campi pubblici di istanza di script e chiamare i metodi pubblici dichiarati su classi o interfacce di script. La riflessione non aggira il normale controllo degli accessi.

## Oggetti di riflessione

Il linguaggio fornisce questi tipi di informazione pubblici:

- `type<T>` descrive il tipo `T` stesso.
- `field_info<T>` descrive un campo di `T`.
- `method_info<T>` descrive un metodo di `T`.
- `enum_member_info<T>` descrive un enumeratore del tipo enum `T`.
- `module_info` descrive la vista del modulo corrente.
- `function_info` descrive una funzione libera visibile.
- `global_info` descrive una variabile globale di livello superiore visibile.

Questi tipi sono forniti dal compilatore e non richiedono importazione. Le interrogazioni usano un nome qualificato del proprietario e un indice a base zero. Un indice non valido viene segnalato come errore di runtime.

## Informazioni sul tipo

I membri pubblici di `type<T>` sono:

| Membro | Scopo |
| --- | --- |
| `name` | Nome breve del tipo. |
| `qualified_name` | Nome qualificato del tipo, adatto per costruire `field_info<T>` e `method_info<T>`. |
| `kind()` | Restituisce la categoria del tipo. |
| `is_abstract()` | Indica se il tipo è astratto. |
| `base_count()` / `base_name(i)` | Interroga il numero e i nomi dei tipi base diretti. |
| `field_count()` | Restituisce il numero di campi riflettibili. |
| `method_count()` | Restituisce il numero di metodi riflettibili. |
| `metadata_count()`, `metadata_key(i)`, `metadata_value(i)` | Interroga i metadati sulla dichiarazione del tipo. |
| `has_metadata(key)`, `metadata(key)` | Cerca metadati senza enumerarli manualmente. |
| `has_annotation(name)` | Verifica il nome di un'annotazione; sono accettati sia `name` sia `@name`. |
| `enum_member_count()`, `enum_member_name(i)`, `enum_member_value(i)` | Interroga i membri di un enum. |
| `enum_underlying_type()` | Restituisce il tipo sottostante dell'enum. |
| `is_scoped_enum()` | Indica se l'enum è con scope (`enum class`). |

Le interrogazioni specifiche per enum hanno senso solo per i tipi enum. Controlla `kind()` prima di usarle.

## Informazioni sui campi

Costruisci una query sui campi con `field_info<T>(owner, index)`:

```VeroScript
type<Record> info = type<Record>();
field_info<Record> field = field_info<Record>(info.qualified_name, 0);

print(field.name());
print(field.declared_type());
print(field.runtime_type());
print(field.is_static());
print(field.is_mutable());
```

Le informazioni sui campi forniscono:

| Membro | Scopo |
| --- | --- |
| `name()` | Nome del campo. |
| `declared_type()` | Tipo del campo come dichiarato nel sorgente. |
| `runtime_type()` | Tipo registrato dal runtime. |
| `is_static()` | Indica se il campo è statico. |
| `is_mutable()` | Indica se il campo usa il modificatore contestuale `mutable`. |
| `is_declared_on_type()` | Indica se il campo è dichiarato direttamente sul tipo interrogato. |
| `metadata_count()`, `metadata_key(i)`, `metadata_value(i)` | Interroga i metadati sulla dichiarazione del campo. |
| `has_metadata(key)`, `metadata(key)`, `has_annotation(name)` | Cerca metadati e annotazioni del campo per nome. |

## Informazioni sui metodi

Costruisci una query sui metodi con `method_info<T>(owner, index)`:

```VeroScript
method_info<Record> method = method_info<Record>(info.qualified_name, 0);

print(method.name());
print(method.return_type());
print(method.parameter_count());
print(method.parameter_type(0));
print(method.parameter_is_ref(0));
print(method.parameter_is_const(0));
```

Le informazioni sui metodi forniscono:

| Membro | Scopo |
| --- | --- |
| `name()` | Nome del metodo. |
| `return_type()` | Tipo di ritorno. |
| `parameter_count()` | Numero di parametri. |
| `parameter_type(i)` | Tipo base del parametro `i`. |
| `parameter_name(i)` | Nome del parametro `i`. |
| `parameter_is_ref(i)` | Indica se il parametro `i` è un riferimento. |
| `parameter_is_const(i)` | Indica se il parametro `i` è `const` o un riferimento di sola lettura. |
| `is_static()` | Indica se il metodo è statico. |
| `is_virtual()` | Indica se il metodo è virtuale. |
| `is_abstract()` | Indica se il metodo è astratto. |
| `is_const()` | Indica se il metodo membro è `const`. |
| `is_deleted()` | Indica se il metodo è eliminato con `= delete`. |
| `is_constructor()` / `is_destructor()` | Indica se il metodo è un costruttore o un distruttore. |
| `metadata_count()`, `metadata_key(i)`, `metadata_value(i)` | Interroga i metadati sulla dichiarazione del metodo. |
| `has_metadata(key)`, `metadata(key)`, `has_annotation(name)` | Cerca metadati e annotazioni del metodo per nome. |

`parameter_type(i)` restituisce il tipo destinazione dopo aver rimosso il `&` finale (ad esempio, `C&`, `C const&`, `const C&` e `const C const&` riportano `parameter_is_ref(i)` come `true`, `parameter_type(i)` come `C`, `C`, `const C`, `const C` e `parameter_is_const(i)` come `false`, `true`, `false`, `true`). Nota che `parameter_is_const(i)` riporta la constness dello slot; ispeziona anche `parameter_type(i)` per determinare se la destinazione di una classe è di sola lettura.

## Riflessione eseguibile

`set<V>` non può scrivere un campo dichiarato `const`, nemmeno tramite un ricevitore scrivibile. Per un ricevitore `const`, può essere scritto solo un campo `mutable`. `get<V>` può comunque leggere questi campi.

Dopo aver selezionato i descrittori per `Counter::value`, `Counter::add` e `Counter::twice` e aver creato un'istanza chiamata `counter`, usa un tipo di valore o di ritorno esplicito:

```VeroScript
field.set<int>(counter, 10);
int before = field.get<int>(counter);
int after = add.invoke<int>(counter, 5);
int doubled = twice.invoke_static<int>(21);
```

`get<V>` legge un campo pubblico di istanza; `set<V>` lo scrive e aggiorna l'oggetto struct o classe originale. `invoke<R>` chiama un metodo pubblico di istanza, inclusi i metodi dichiarati su interfacce, e `invoke_static<R>` chiama un metodo pubblico statico. Un metodo astratto di interfaccia viene risolto nell'implementazione concreta del ricevitore; anche i metodi pubblici di interfaccia con corpo sono eseguibili. `R` può essere `void`. `V` o `R` devono corrispondere esattamente al tipo di runtime del membro selezionato. Gli argomenti dei metodi sono posizionali, valutati una sola volta e controllati rispetto alla firma fissa del descrittore prima dell'invocazione. Usa `parameter_count()` e `parameter_type(i)` per distinguere gli overload. Descrittori non validi, falsificati, obsoleti, estranei o inaccessibili falliscono a runtime. Membri `private` o `protected`, membri host, campi statici, costruttori, distruttori e metodi eliminati restano interrogabili ma non possono essere eseguiti tramite queste API. C++, Python e C# AOT rifiutano attualmente la riflessione eseguibile a tempo di compilazione. I pacchetti bytecode provenienti da build di sviluppo precedenti non sono supportati: ricompilali dal sorgente con il compilatore corrente. Vedi l'[esempio eseguibile completo](../../../../Scripts/examples/reflection_executable.vs).

`invoke` e `invoke_static` supportano parametri per riferimento e ritorni per riferimento. Passa esplicitamente gli argomenti per riferimento come `&value`; i loro tipi devono corrispondere esattamente, e i riferimenti scrivibili non possono legarsi ad archiviazione di sola lettura. Usa `invoke<int&>(receiver, ...)` oppure `invoke<const int&>(receiver, ...)` per i ritorni per riferimento, e gli stessi argomenti di tipo con `invoke_static`. I riferimenti restituiti preservano l'aliasing e la constness; le letture ordinarie per valore li dereferenziano. L'archiviazione utilizza le stesse celle di riferimento gestite delle chiamate ordinarie, senza copiare gli argomenti per simulare la riscrittura. Tutti gli argomenti vengono convalidati prima di entrare nel metodo. Le modifiche effettuate prima che un metodo lanci un'eccezione seguono la normale semantica delle chiamate.

Per passare un riferimento restituito come ulteriore argomento per riferimento, legalo prima a un riferimento locale, quindi passa `&alias`.

Anche gli argomenti oggetto vengono convalidati usando i loro tipi statici nel punto di chiamata: gli upcast validi e gli handle nulli sono accettati, mentre i downcast impliciti vengono rifiutati prima di entrare nel corpo del metodo. Usa un `cast<T>` esplicito prima di passare un valore sottoposto a downcast. `set<V>` controlla l'assegnabilità del tipo sorgente a `V` a tempo di compilazione. Le espressioni `void` non possono essere argomenti.

`set<V>` applica la normale conversione controllata di assegnazione al proprio valore, quindi un valore `int` può essere scritto in un campo `int64` con `set<int64>`. L'overflow numerico viene rifiutato prima che il campo venga modificato; `V` deve comunque corrispondere esattamente al tipo dichiarato del campo.

Gli argomenti struct e array fissi passati per valore vengono copiati alla valutazione di ciascun argomento, prima che argomenti successivi possano modificare la sorgente. Anche usare un ritorno per riferimento per inizializzare una variabile valore, passare un argomento per valore o produrre un ritorno per valore copia il valore. Gli handle di classe e interfaccia mantengono la loro normale semantica. Ricompila dal sorgente i pacchetti bytecode più vecchi per ottenere queste correzioni del compilatore.

## Informazioni su moduli, funzioni libere, globali e membri di enum

`module_info()` espone le dichiarazioni visibili dal modulo di ingresso. Usa `function_count()`, `global_count()` e `type_count()` come limiti, quindi costruisci `function_info(i)` o `global_info(i)`. `type_name(i)` restituisce ciascun nome di tipo di script visibile. Le dichiarazioni private importate non vengono esposte; le dichiarazioni private del modulo di ingresso e le dichiarazioni importate esportate restano visibili secondo le normali regole di import/export.

`function_info` riporta il nome, il nome di linkage stabile, il percorso del modulo, la firma di ritorno e dei parametri, i flag di riferimento/`const`, i flag di eliminazione/esportazione e i metadati di dichiarazione. `global_info` riporta il nome, il nome di linkage, il percorso del modulo, i tipi dichiarati/di runtime, i flag `const`/esportato e i metadati di dichiarazione. I membri dati statici restano campi e non vengono duplicati in `global_info`.

Per un enum `E`, costruisci `enum_member_info<E>(type<E>().qualified_name, i)` per ispezionare il nome di un enumeratore, il valore completo `int64` e i metadati di dichiarazione. Questo integra le query compatte sugli enum già disponibili su `type<E>`.

## Metadati di dichiarazione

Le dichiarazioni possono trasportare annotazioni. Il linguaggio memorizza nomi, chiavi e valori delle annotazioni ma non assegna loro alcun significato specifico per l'applicazione:

```VeroScript
@entity(sample)
struct BaseRecord
{
	int id;
};

struct Record : BaseRecord
{
	@data(display)
	mutable string label;

	@call(sample)
	virtual int add(const int& value) const
	{
		return id + value;
	}
};
```

Un host, un editor o un altro strumento può enumerare queste informazioni tramite `metadata_count()`, `metadata_key(i)` e `metadata_value(i)`, oppure usare `has_metadata(key)`, `metadata(key)` e `has_annotation(name)` per la ricerca diretta. Una chiave mancante restituisce una stringa vuota da `metadata(key)`; usa `has_metadata(key)` quando occorre distinguere un valore vuoto da una chiave mancante. In questo esempio `@entity`, `@data` e `@call` sono nomi di metadati interrogabili, non comportamenti applicativi incorporati; uno script o un'integrazione host può definire le proprie convenzioni.

Le annotazioni in un catalogo di binding dell'host e la riflessione a runtime degli script sono due livelli separati. Un catalogo di binding descrive le API dell'host, mentre i tipi di informazione di riflessione interrogano il modulo di script compilato corrente.

## Esempio completo

L'esempio seguente interroga ereditarietà, campi, metodi, metodi statici, variabili globali di livello superiore, membri di enum e metadati di dichiarazione:

```VeroScript
@setting(primary)
export const int ReflectionVersion = 1;

@utility(sample)
export int echo_value(const int& value)
{
	return value;
}

enum class RecordState
{
	@display(primary)
	Ready,
	Archived
};

struct BaseRecord
{
	int id;

	int read_id() const
	{
		return id;
	}
};

@entity(sample)
struct Record : BaseRecord
{
	@data(display)
	mutable string label;

	@call(sample)
	virtual int add(const int& value) const
	{
		return id + value;
	}

	static int identity(int value)
	{
		return value;
	}
};

int main()
{
	type<Record> info = type<Record>();
	print("{} ({})", info.name, info.kind());
	print("bases={}, fields={}, methods={}",
		info.base_count(), info.field_count(), info.method_count());

	for (int i = 0; i < info.field_count(); i++)
	{
		field_info<Record> field = field_info<Record>(info.qualified_name, i);
		print("field {}: declared={}, runtime={}, static={}",
			field.name(), field.declared_type(), field.runtime_type(), field.is_static());
	}

	for (int i = 0; i < info.method_count(); i++)
	{
		method_info<Record> method = method_info<Record>(info.qualified_name, i);
		print("method {}: returns={}, params={}, static={}, virtual={}",
			method.name(), method.return_type(), method.parameter_count(),
			method.is_static(), method.is_virtual());
	}

	module_info module = module_info();
	print("module={}, functions={}, globals={}, types={}",
		module.path(), module.function_count(), module.global_count(), module.type_count());

	for (int i = 0; i < module.function_count(); i++)
	{
		function_info function_meta = function_info(i);
		print("function {}: returns={}, exported={}",
			function_meta.name(), function_meta.return_type(), function_meta.is_exported());
	}

	for (int i = 0; i < module.global_count(); i++)
	{
		global_info global_meta = global_info(i);
		print("global {}: declared={}, runtime={}, const={}",
			global_meta.name(), global_meta.declared_type(),
			global_meta.runtime_type(), global_meta.is_const());
	}

	type<RecordState> state_type = type<RecordState>();
	enum_member_info<RecordState> state =
		enum_member_info<RecordState>(state_type.qualified_name, 0);
	print("enum member {}={} annotated={}",
		state.name(), state.value(), state.has_annotation("display"));
	return 0;
}
```

Vedi la voce sulla riflessione nell'[Indice degli esempi](../examples.md) per una versione eseguibile. L'API di riflessione è indipendente dal tipo di ritorno del punto di ingresso; l'esempio utilizza `int main` e restituisce un codice di stato esplicito del processo.

## Confini ed errori

- La riflessione supporta l'ispezione e le operazioni eseguibili tipizzate mostrate sopra; non fornisce accesso dinamico illimitato a membri arbitrari.
- `field_count()`, `method_count()` e i conteggi dei membri di enum descrivono le informazioni correnti sul tipo a runtime; controlla i limiti prima di indicizzare.
- Informazioni di tipo mancanti, indici non validi e interrogazioni non applicabili sono errori di runtime. Non trattare un indice non valido come un risultato vuoto.

Per le regole sottostanti sui tipi, vedi [Tipi di dato](data-types.md), [Struct](structs.md), [Classi](classes.md) ed [Enum](enums.md). Le descrizioni di interfaccia lato host sono trattate in [Cataloghi di binding](../../../../../../Extensions/Language/Cpp/Resources/Docs/User/it-IT/bindings.md).

## Riflessione strutturata

<a id="reflection-metadata-contract"></a>

`type<T>`, `field_info`, `method_info`, `module_info`, `function_info`, `global_info` ed `enum_member_info` espongono `annotation_count`/`annotation`/`annotations`, `comment_count`/`comment`/`comments`, `documentation`, `comments_available`, `comments_retention`, `declaration` e `source_metadata`. Controlla i conteggi prima di indicizzare. `annotation_info` e `annotation_argument_info` espongono `argument_count`/`argument`/`arguments`; l'accesso tipizzato al valore deve corrispondere al tipo scalare. `definition()` restituisce le informazioni descrittive registrate; usa `is_valid()` quando potrebbe non essere registrata alcuna definizione.

La disponibilità dei commenti è selezionata dall'host: `Full`, `Documentation` o `NoComments`; `Unavailable` indica che le informazioni sorgente sono assenti. `NoComments` non rimuove le annotazioni né la documentazione registrata separatamente. Gli oggetti metadati mantengono uno snapshot immutabile, quindi l'hot reload non ridirige silenziosamente un vecchio oggetto. Le query sui metadati non aggirano i controlli di accesso né rendono chiamabile un membro privato.

[Annotazioni e metadati sorgente](annotations.md)

## Riflessione sui tipi annidati

Usa `display_name()`, `is_nested()`, `is_local()`, `declaring_type_name()`, `declaring_function_name()` e `access()` per la proprietà. `access()` restituisce `none` per una dichiarazione esterna a un tipo. `qualified_name` rimane l'identità concreta di runtime; i nomi visualizzati non sono chiavi di ricerca.

`nested_type_count()`, `nested_type_name(i)`, `nested_type_parameter_count(i)` e `nested_type_declaration(i)` enumerano le dichiarazioni di tipo direttamente possedute e accessibili, inclusi i template non materializzati. I conteggi dei parametri escludono i parametri esterni catturati. Gli alias non sono tipi di runtime aggiuntivi. Il contesto di accesso è fissato alla creazione della query. I nomi locali/privati non vengono aggiunti alla scoperta globale.

## Metadati dei template

`module_info.template_declaration_count()` enumera le dichiarazioni aperte senza istanziarle. Le query indicizzate `template_declaration_id/name/kind/owner` identificano ciascun record. `template_parameter_count`, `template_own_parameter_count` e `template_enclosing_parameter_count` separano gli ambienti. Le query sui parametri accettano `(declaration_index, parameter_index)` ed espongono `template_parameter_id/name/kind/value_type/default/is_enclosing`; la lista combinata dei parametri colloca prima i parametri esterni.

`type<T>`, `method_info<T>` e `function_info` espongono `template_declaration_id()`, `template_argument_count()` e le query indicizzate `template_argument_encoding/name/kind/value_type`. Le query separate `template_enclosing_argument_count/encoding/name` descrivono gli argomenti esterni. Le dichiarazioni ordinarie hanno identità vuote e conteggi pari a zero. Le codifiche preservano la larghezza degli interi, la presenza del segno e l'identità degli enum; i nomi visualizzati non sono chiavi di identità. Le query aperte non creano metodi eseguibili. I conteggi esistenti dei soli parametri di tipo mantengono il proprio significato.

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/language-basics/reflection.md) · [de-DE](../../de-DE/language-basics/reflection.md) · [es-ES](../../es-ES/language-basics/reflection.md) · [fr-FR](../../fr-FR/language-basics/reflection.md) · [it-IT](reflection.md) · [ja-JP](../../ja-JP/language-basics/reflection.md) · [ko-KR](../../ko-KR/language-basics/reflection.md) · [pt-BR](../../pt-BR/language-basics/reflection.md) · [ru-RU](../../ru-RU/language-basics/reflection.md) · [zh-CN](../../zh-CN/language-basics/reflection.md) · [zh-TW](../../zh-TW/language-basics/reflection.md)
