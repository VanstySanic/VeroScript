# Mapping polimorfico chiuso

I mapping nativi e script utilizzano una tabella esplicitamente chiusa e un oggetto involucro esterno `{"kind":"cat","value":{"lives":9}}`. Entrambi i nomi delle chiavi sono configurabili. `kind` è una stringa, `value` è il risultato non nullo del convertitore derivato; la radice esterna può essere `null`. L'involucro evita collisioni tra membri e consente payload personalizzati di tipo stringa o array. Registra da 1 a 256 varianti concrete con tipi e tag univoci. Tipi effettivi o tag sconosciuti e payload mancanti o nulli causano un errore; non esiste alcun fallback verso una classe base registrata.

C++: registra ciascun convertitore derivato, quindi chiama `TPolymorphicMapping<Base>.Add<Derived>(tag).Register`. `Base` deve essere polimorfica e può essere astratta; la derivazione deve essere pubblica e non ambigua e i tipi derivati devono essere concreti. La decodifica usa la factory normale e verifica il tipo effettivo. Il quarto argomento del costruttore della tabella trattiene l'`Owner` del codice della tabella; il secondo argomento di `Add` trattiene l'`Owner` del tipo derivato, coprendo RTTI, conversione e distruzione. Gli `shared_ptr` risultanti mantengono tali `Owner` secondo le normali regole di mapping. Una registrazione fallita preserva la tabella precedente; le chiamate usano snapshot immutabili; i callback di dispatch vengono distrutti prima degli `Owner`.

`TryDecode<T>` restituisce un `shared_ptr<T>` proprietario di un `T` appena costruito. Decodificare direttamente un `Animal` non nullo corrisponde a `TryDecode<Animal>`; un target nullable `shared_ptr<Animal>` produce un `shared_ptr<shared_ptr<Animal>>` esterno. I campi oggetto di tipo `shared_ptr<Animal>` sono direttamente nullable. Genera lo Schema per il tipo target effettivo.

Script: `JsonPolymorphic(base, discriminator, payload, variants)` contrassegna una classe tabella non template e genera i metodi statici tipizzati `create`, `encode`, `decode` e `schema`. Registra le varianti con `cat="Cat"` oppure `dog=(type="Dog",tag="good-dog")`; i tag espansi ammettono Unicode. Le tabelle possono essere classi di modulo, namespace, locali o annidate, purché non dichiarino parametri di tipo o valore template e non catturino parametri template racchiudenti. Basi e varianti possono essere generici chiusi e seguono i normali controlli di accesso. Risolvi i nomi di tipo nello scope della tabella, gli alias nel rispettivo modulo dichiarante e la visibilità importata o riesportata. Usa `custom_converter<Base,Table>` se `Base` non può essere modificata; `JsonConverter`/`JsonFactory` su `Base` fa sì che il normale `converter<Base>` utilizzi la tabella. Tabelle e tipi esportati possono attraversare moduli e librerie `.vslib` compilate con il processore; le librerie ordinarie non acquisiscono metodi automaticamente.

Lo Schema di input/output utilizza `oneOf` e lo Schema derivato, con `$defs` per la ricorsione. Solo `ignore_unknown` in input può consentire chiavi extra nell'involucro; l'output le rifiuta sempre. Gli errori preservano i JSON Pointer con escaping per discriminatore, payload e campi derivati. Il fallimento preserva l'output; budget, annullamento e rilevamento dei cicli condividono il contesto. Gli effetti esterni di factory e convertitori non subiscono rollback. I grafi condivisi vengono serializzati ripetendo i valori; i cicli segnalano `Cycle`.

```json
{"kind":"cat","value":{"lives":9}}
```

```cpp
TObjectMapping<Cat> cat("cat");
cat.Field("lives", &Cat::Lives);
cat.Register(registry, error);
TObjectMapping<Dog> dog("dog");
dog.Field("name", &Dog::Name);
dog.Register(registry, error);
TPolymorphicMapping<Animal> animals("animal");
animals.Add<Cat>("cat").Add<Dog>("dog");
animals.Register(registry, error);
std::shared_ptr<Animal> source = std::make_shared<Cat>();
TryEncode(source, value, error, registry);
std::shared_ptr<Animal> result;
TryDecode(value, result, error, registry);
```

```VeroScript
@JsonConverter(type="AnimalJson")
@JsonFactory(type="AnimalJson")
class Animal
{
public:
	virtual string voice() = 0;
};
class Cat : public Animal
{
public:
	string voice() override
	{
		return "cat";
	}

	int lives = 9;
};
class Dog : public Animal
{
public:
	string voice() override
	{
		return "dog";
	}
};
@JsonPolymorphic(base="Animal", discriminator="kind", payload="value",
	variants=(cat="Cat", dog=(type="Dog",tag="good-dog")))
class AnimalJson
{
};

Animal source=Cat();
VS::Json::value data=VS::Json::converter<Animal>::write(source);
Animal copy=VS::Json::converter<Animal>::read(data);
```

Consulta l'esempio completo eseguibile in [polymorphic.vs](../../../../Examples/polymorphic.vs).

<!-- docs-navigation -->

---

[JSON](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../../en-US/Reference/polymorphic-mapping.md) · [de-DE](../../de-DE/Reference/polymorphic-mapping.md) · [es-ES](../../es-ES/Reference/polymorphic-mapping.md) · [fr-FR](../../fr-FR/Reference/polymorphic-mapping.md) · [it-IT](polymorphic-mapping.md) · [ja-JP](../../ja-JP/Reference/polymorphic-mapping.md) · [ko-KR](../../ko-KR/Reference/polymorphic-mapping.md) · [pt-BR](../../pt-BR/Reference/polymorphic-mapping.md) · [ru-RU](../../ru-RU/Reference/polymorphic-mapping.md) · [zh-CN](../../zh-CN/Reference/polymorphic-mapping.md) · [zh-TW](../../zh-TW/Reference/polymorphic-mapping.md)
