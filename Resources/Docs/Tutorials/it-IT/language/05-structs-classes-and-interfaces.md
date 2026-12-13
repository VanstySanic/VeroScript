# 05: Struct, classi e interfacce

Questo tutorial usa un piccolo esempio di oggetto leggibile per confrontare tre tipi definiti dall'utente: struct per i valori, classi per l'identità condivisa e interfacce per comportamenti sostituibili.

## Passaggio 1: rappresentare un valore con una struct

```VeroScript
struct Point
{
	int x = 0;
	int y = 0;

	int distance_score() const
	{
		return x * x + y * y;
	}
};

int main()
{
	Point point = Point();
	point.x = 3;
	point.y = 4;
	print(point.distance_score());
	return 0;
}
```

Una struct rappresenta solitamente un gruppo di valori. L'assegnazione di una struct a un'altra variabile è intesa normalmente come copia per valore, ideale per coordinate, impostazioni e piccoli record.

## Passaggio 2: rappresentare un'identità condivisa con una classe

```VeroScript
class Counter
{
public:
	int value = 0;

	Counter(int initial)
	{
		value = initial;
	}

	void add(int amount)
	{
		value = value + amount;
	}
};

int main()
{
	Counter first = Counter(10);
	Counter second = first;
	second.add(5);
	print(first.value);
	return 0;
}
```

Questo stampa `15` perché `first` e `second` fanno riferimento allo stesso oggetto classe. Un'assegnazione di classe copia l'identità dell'oggetto, non un oggetto indipendente. Costruire un altro oggetto quando serve uno stato separato.

I membri di una classe sono privati per impostazione predefinita, quindi l'esempio usa `public:` per costruttore e membri. In un programma più grande, mantenere privati i campi quando i chiamanti dovrebbero usare operazioni controllate.

### Costruttori di conversione ed `explicit`

Un costruttore non `explicit` con un parametro per valore può partecipare a una conversione implicita. Contrassegnarlo come `explicit` quando la costruzione deve avvenire solo tramite costruzione diretta o `cast<T>`:

```VeroScript
struct UserId
{
	int value;
	explicit UserId(int input)
	{
		value = input;
	}
};

UserId direct(7);
UserId converted = cast<UserId>(8);
```

`UserId invalid = 9;` viene rifiutato. Questo mantiene prevedibile la risoluzione degli overload ed evita costruzioni accidentali di wrapper.

`(T)expression` è zucchero sintattico per `cast<T>(expression)` e segue esattamente le stesse regole di conversione:

```VeroScript
double b = 3.75;
int a = (int)b;
int same = cast<int>(b);
```

Preferire `cast<T>` quando un semplice nome di tipo utente potrebbe confondersi con un'espressione di valore che lo oscura. `(void)expression;` è uno scarto esplicito del risultato valido solo come istruzione: valuta l'espressione una volta, preserva effetti collaterali ed errori runtime e scarta il risultato; una normale `expression;` ha lo stesso comportamento a runtime. La forma è valida anche in un inizializzatore `for`, ma `(void)expression` non può essere usata come valore annidato o argomento di funzione.

```VeroScript
int calls = 0;
int touch(double value)
{
	calls += 1;
	return (int)value;
}

int main()
{
	(void)touch(2.75);
	print(calls);
	return 0;
}
```

### Campi cache `mutable`

Usare `mutable` contestuale solo su un campo non statico di `struct` o `class` quando un metodo `const` deve aggiornare uno stato implementativo come una cache. Non rende l'oggetto generalmente scrivibile, non rende il codice thread-safe e non può essere combinato con `const`, `static` o un campo riferimento.

```VeroScript
struct Label
{
	string source;
	mutable string cached;

	string text() const
	{
		if (cached == "")
		{
			cached = source;
		}
		return cached;
	}
};
```

### Payload di sola lettura portabili

Usare i qualificatori `const` a due livelli invece di un wrapper di sola lettura (`readonly<T>` è stato rimosso in 0.5.1): `const S` protegge uno slot di tipo valore, mentre per un handle di classe `const C` rende di sola lettura l'oggetto puntato, `C const` fissa lo slot e `const C const` fissa entrambi.

Usare `const_cast<T>(value)` solo per rimuovere il `const` dello slot esterno quando l'espressione sorgente ha lo stesso tipo canonico di `T`. Non rimuove mai il `const` a livello oggetto da `const C`, e il normale `cast<T>` preserva intenzionalmente `const`.

Mantenere la dichiarazione `Label` precedente e usare questo `main` per il passaggio successivo; il primo output è `source`.

```VeroScript
int main()
{
	Label label = Label();
	label.source = "source";
	const Label published = label;
	print(published.text());

	// Deliberate outer-slot escape on a const value slot:
	Label copy = const_cast<Label>(published);
	copy.cached = "recomputed";
	return 0;
}
```

### Scegliere tra `cast` e `try_cast`

Usare `cast<T>` quando una conversione è obbligatoria e una conversione di riferimento verificata fallita deve essere un errore. Usare `try_cast<T>` quando la relazione potrebbe non valere e il chiamante dovrebbe invece ispezionare un `optional<T>`:

```VeroScript
class Base
{
};

class Derived : public Base
{
};

class Other
{
};

int main()
{
	Base value = Derived();
	optional<Derived> found = try_cast<Derived>(value);
	optional<Other> missing = try_cast<Other>(value);

	if (found.has_value())
	{
		print("derived");
	}
	if (!missing.has_value())
	{
		print("not compatible");
	}
	return 0;
}
```

`try_cast<T>` gestisce conversioni primitive, di enum scoped e di riferimenti/interfacce; non invoca un costruttore `explicit`. Vedere [Conversioni di tipo](../../../../../VeroScript/Resources/Docs/User/it-IT/language-reference/type-conversions.md) per le regole complete di conversione.

`cast<T>` può anche richiedere un operatore di conversione definito dall'utente corrispondente. `try_cast<T>` non invoca costruttori né operatori di conversione definiti dall'utente.

## Passaggio 3: descrivere il comportamento con un'interfaccia

```VeroScript
interface IReadable
{
	virtual int read() const = 0;
};

class Sensor : public IReadable
{
public:
	int value = 42;

	int read() const override
	{
		return value;
	}
};

int read_twice(IReadable value)
{
	return value.read() + value.read();
}

int main()
{
	Sensor sensor = Sensor();
	print(read_twice(sensor));
	return 0;
}
```

Un'interfaccia non crea oggetti; stabilisce ciò che un'implementazione deve fornire. `read_twice` dipende dal contratto `IReadable` anziché da un singolo tipo concreto di sensore.

## Passaggio 4: definire un tipo utilità statico

Usare `static class` o `static struct` quando un tipo è solo un contenitore con nome per operazioni o costanti. Ogni membro dichiarato è trattato come statico, quindi i chiamanti usano il nome del tipo e `::` senza creare un oggetto:

```VeroScript
public static class Math
{
	public int Base = 40;
	public int Add(int value)
	{
		return Math::Base + value;
	}
}

static struct Limits
{
	int MaxRetries = 3;
}

void main()
{
	print(Math::Add(2));
	print(Limits::MaxRetries);
}
```

I tipi utilità statici non possono essere costruiti, ereditati o dichiarati come tipi generici. Non possono contenere costruttori, distruttori, membri `using`, blocchi di inizializzazione predefiniti, campi mutabili o modificatori di istanza come `virtual` e `const`. Usare una normale `class` o `struct` quando il tipo richiede stato per oggetto o ereditarietà.

## Una scelta pratica

- Usare `struct` quando copie per valore indipendenti sono utili.
- Usare `class` quando più parti di un programma devono condividere un'identità mutabile.
- Usare `interface` quando i chiamanti devono dipendere dal comportamento anziché da un'implementazione concreta.
- Usare un tipo utilità statico quando non servono identità d'oggetto né stato d'istanza.

## Esercizi

1. Aggiungere un metodo `move` a `Point`.
2. Aggiungere `reset` a `Counter`, poi rendere `value` privato.
3. Creare una seconda implementazione di `IReadable` chiamata `FixedSensor`.

Vedere [Struct](../../../../../VeroScript/Resources/Docs/User/it-IT/language-basics/structs.md), [Classi](../../../../../VeroScript/Resources/Docs/User/it-IT/language-basics/classes.md) e [Interfacce](../../../../../VeroScript/Resources/Docs/User/it-IT/language-basics/interfaces.md). Un esempio combinato è [`examples/object_basics.vs`](../../../../../VeroScript/Resources/Scripts/examples/object_basics.vs).

Successivo: [Riferimenti, ritorni per riferimento e catture lambda](06-references-and-captures.md).

<!-- docs-navigation -->

---

[Tutorial](../index.md)

Lingua: [en-US](../../en-US/language/05-structs-classes-and-interfaces.md) · [de-DE](../../de-DE/language/05-structs-classes-and-interfaces.md) · [es-ES](../../es-ES/language/05-structs-classes-and-interfaces.md) · [fr-FR](../../fr-FR/language/05-structs-classes-and-interfaces.md) · [it-IT](05-structs-classes-and-interfaces.md) · [ja-JP](../../ja-JP/language/05-structs-classes-and-interfaces.md) · [ko-KR](../../ko-KR/language/05-structs-classes-and-interfaces.md) · [pt-BR](../../pt-BR/language/05-structs-classes-and-interfaces.md) · [ru-RU](../../ru-RU/language/05-structs-classes-and-interfaces.md) · [zh-CN](../../zh-CN/language/05-structs-classes-and-interfaces.md) · [zh-TW](../../zh-TW/language/05-structs-classes-and-interfaces.md)
