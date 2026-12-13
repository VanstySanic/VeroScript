# 13: Riflessione a runtime

Questo tutorial costruisce un piccolo ispettore di tipi per illustrare l'API di riflessione di VeroScript. La riflessione espone i metadati del sistema di tipi dello script corrente e operazioni tipizzate per campi e metodi pubblici dello script. È utile per strumenti, editor e adattatori di serializzazione; non trasforma membri arbitrari in un'interfaccia dinamica di chiamata per stringa né aggira il controllo degli accessi.

## Passaggio 1: aggiungere metadati alle dichiarazioni

Le annotazioni possono essere applicate a tipi, campi, metodi, funzioni libere, variabili globali e membri enum:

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

	int score;

	int add_score(int amount)
	{
		score += amount;
		return score;
	}
};
```

Il linguaggio archivia nomi, chiavi e valori delle annotazioni ma non ne interpreta il significato specifico dell'applicazione. Qui `entity`, `data` e `call` sono convenzioni di metadati definite dall'utente, non parole chiave che generano comportamento automaticamente.

I passaggi seguenti proseguono nello stesso file. Mantenere questa dichiarazione `Record` e sostituire o estendere `main` man mano che si procede.

## Passaggio 2: ottenere informazioni sul tipo

`type<Record>` descrive `Record` stesso:

```VeroScript
int main()
{
	type<Record> info = type<Record>();
	print("name={}, qualified={}", info.name, info.qualified_name);
	print("kind={}, abstract={}", info.kind(), info.is_abstract());
	print("fields={}, methods={}", info.field_count(), info.method_count());
	return 0;
}
```

`name` è il nome breve e `qualified_name` è il nome qualificato. Gli oggetti informativi di campi e metodi si costruiscono con quel nome qualificato e un indice a base zero, quindi è comune conservare prima un oggetto `type<T>`.

## Passaggio 3: enumerare i campi

Leggere ciascun campo con `field_info<Record>(info.qualified_name, i)`:

```VeroScript
int main()
{
	type<Record> info = type<Record>();

	for (int i = 0; i < info.field_count(); i++)
	{
		field_info<Record> field = field_info<Record>(info.qualified_name, i);
		print("field {}: declared={}, runtime={}, static={}, mutable={}",
			field.name(), field.declared_type(), field.runtime_type(),
			field.is_static(), field.is_mutable());

		for (int j = 0; j < field.metadata_count(); j++)
		{
			print("  metadata {}={}", field.metadata_key(j), field.metadata_value(j));
		}
	}

	return 0;
}
```

Le informazioni sul campo riportano anche se un campo è dichiarato direttamente sul tipo corrente e se usa il modificatore contestuale `mutable`. `declared_type()` è utile per mostrare la dichiarazione sorgente, mentre `runtime_type()` mostra il tipo registrato dal runtime.

## Passaggio 4: enumerare metodi e parametri

`method_info<T>` fornisce i modificatori del metodo e le informazioni sui parametri:

```VeroScript
int main()
{
	type<Record> info = type<Record>();

	for (int i = 0; i < info.method_count(); i++)
	{
		method_info<Record> method = method_info<Record>(info.qualified_name, i);
		print("method {}: returns={}, static={}, virtual={}, const={}",
			method.name(), method.return_type(), method.is_static(),
			method.is_virtual(), method.is_const());

		for (int j = 0; j < method.parameter_count(); j++)
		{
			print("  param {}: name={}, type={}, ref={}, const={}",
				j, method.parameter_name(j), method.parameter_type(j),
				method.parameter_is_ref(j), method.parameter_is_const(j));
		}
	}

	return 0;
}
```

`parameter_type(j)` restituisce il tipo sottostante dopo aver rimosso `ref` o `const ref`. Controllare separatamente `parameter_is_ref(j)` e `parameter_is_const(j)` quando uno strumento deve ricostruire la semantica completa del parametro.

## Passaggio 5: ispezionare la superficie del modulo

`module_info` enumera le funzioni libere, le variabili globali di livello superiore e i tipi script visibili dal modulo di ingresso. Costruire `function_info(i)` e `global_info(i)` con indici limitati dai suoi conteggi:

```VeroScript
module_info module = module_info();
print("module={}, globals={}, types={}",
	module.path(), module.global_count(), module.type_count());

for (int i = 0; i < module.function_count(); i++)
{
	function_info function_meta = function_info(i);
	print("{} -> {}", function_meta.name(), function_meta.return_type());
}

for (int i = 0; i < module.global_count(); i++)
{
	global_info global_meta = global_info(i);
	print("global {}: declared={}, const={}",
		global_meta.name(), global_meta.declared_type(), global_meta.is_const());
}
```

Tutti i descrittori di dichiarazione forniscono `has_metadata(key)`, `metadata(key)` e `has_annotation(name)`. Per le annotazioni dei membri enum, costruire `enum_member_info<E>(type<E>().qualified_name, i)`.

Ad esempio, leggere il primo membro di `RecordState`:

```VeroScript
type<RecordState> state_type = type<RecordState>();
enum_member_info<RecordState> state =
	enum_member_info<RecordState>(state_type.qualified_name, 0);

print("{}={}, annotated={}",
	state.name(), state.value(), state.has_annotation("display"));
```

## Passaggio 6: gestire conteggi ed errori

Le query di riflessione usano conteggi e indici anziché restituire un oggetto dinamico potenzialmente vuoto. Controllare i conteggi di campi, metodi, funzioni, globali, tipi o membri enum prima di indicizzare. Indici fuori intervallo, informazioni di tipo mancanti e query non applicabili sono errori runtime.

La riflessione eseguibile tipizzata è limitata ai campi di istanza pubblici dello script e ai metodi di istanza o statici pubblici dello script. Non aggira il controllo degli accessi né fornisce ricerca e invocazione basate su stringa senza restrizioni. I nomi nella forma `__reflection_*` sono simboli helper interni, non un'API script, e non vanno usati direttamente.

## Passaggio 7: leggere, scrivere e invocare i membri selezionati

Selezionare i descrittori tramite i loro metadati, quindi fornire il tipo esatto di campo o ritorno all'operazione tipizzata. Gli argomenti del metodo sono posizionali:

```VeroScript
int main()
{
	type<Record> info = type<Record>();
	int score_index = -1;
	int add_index = -1;
	int identity_index = -1;
	for (int i = 0; i < info.field_count(); i++)
	{
		field_info<Record> candidate = field_info<Record>(info.qualified_name, i);
		if (candidate.name() == "score")
		{
			score_index = i;
		}
	}
	for (int i = 0; i < info.method_count(); i++)
	{
		method_info<Record> candidate = method_info<Record>(info.qualified_name, i);
		if (candidate.name() == "add_score")
		{
			add_index = i;
		}
		if (candidate.name() == "identity")
		{
			identity_index = i;
		}
	}
	if (score_index < 0 || add_index < 0 || identity_index < 0) return 1;

	field_info<Record> score = field_info<Record>(info.qualified_name, score_index);
	method_info<Record> add = method_info<Record>(info.qualified_name, add_index);
	method_info<Record> identity = method_info<Record>(info.qualified_name, identity_index);
	Record record = Record();
	score.set<int>(record, 10);
	print("score={}", score.get<int>(record));
	print("add_score={}", add.invoke<int>(record, 5));
	print("identity={}", identity.invoke_static<int>(21));
	return 0;
}
```

`get<V>` e `set<V>` operano su un campo di istanza; `invoke<R>` chiama un metodo di istanza e `invoke_static<R>` chiama un metodo statico. Il tipo di valore o di ritorno del membro selezionato deve corrispondere esattamente a `V` o `R`. Il riferimento completo documenta firme non supportate e limiti specifici del backend.

## Esercizi

1. Aggiungere un metodo statico a `Record` e individuarlo con `is_static()`.
2. Visualizzare le basi dirette di `Record` con `base_count()` e `base_name(i)`.
3. Visualizzare i membri di `RecordState` con `enum_member_count()`, `enum_member_name(i)` ed `enum_member_value(i)`.
4. Scrivere uno strumento che stampi solo i campi dotati di metadati `@data`.

Vedere [Riflessione](../../../../../VeroScript/Resources/Docs/User/it-IT/language-basics/reflection.md) per le regole complete. L'esempio di ispezione è [`examples/reflection.vs`](../../../../../VeroScript/Resources/Scripts/examples/reflection.vs), mentre le operazioni eseguibili sono mostrate in [`examples/reflection_executable.vs`](../../../../../VeroScript/Resources/Scripts/examples/reflection_executable.vs). Le descrizioni di interfaccia host e la riflessione script sono livelli separati; i cataloghi host sono trattati in [Cataloghi di binding](../../../../../Extensions/Language/Cpp/Resources/Docs/User/it-IT/bindings.md).

Questo completa il percorso principale dei tutorial. Usare il [riferimento toolchain](../../../User/it-IT/toolchain/index.md) o il [riferimento libreria standard](../../../../../VeroScript/Resources/Docs/User/it-IT/standard-library/index.md) ogni volta che occorre.

<!-- docs-navigation -->

---

[Tutorial](../index.md)

Lingua: [en-US](../../en-US/advanced/13-reflection.md) · [de-DE](../../de-DE/advanced/13-reflection.md) · [es-ES](../../es-ES/advanced/13-reflection.md) · [fr-FR](../../fr-FR/advanced/13-reflection.md) · [it-IT](13-reflection.md) · [ja-JP](../../ja-JP/advanced/13-reflection.md) · [ko-KR](../../ko-KR/advanced/13-reflection.md) · [pt-BR](../../pt-BR/advanced/13-reflection.md) · [ru-RU](../../ru-RU/advanced/13-reflection.md) · [zh-CN](../../zh-CN/advanced/13-reflection.md) · [zh-TW](../../zh-TW/advanced/13-reflection.md)
