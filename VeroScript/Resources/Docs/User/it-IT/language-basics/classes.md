# Classi

`class` definisce un tipo utente con identità condivisa. I valori di classe sono handle, possono essere nulli e supportano campi, metodi, costruttori, distruttori, ereditarietà e metodi virtuali. A differenza di una struct, assegnare una variabile di classe copia normalmente l'handle dell'oggetto anziché l'oggetto stesso.

## Dichiarazione e controllo degli accessi

Una classe può contenere campi e funzioni membro. I membri di una classe sono `private` per impostazione predefinita, quindi usa una sezione `public` esplicita per l'interfaccia esposta ai chiamanti:

```VeroScript
class Counter
{
	int value = 0;

public:
	void add(int amount)
	{
		value += amount;
	}

	int get() const
	{
		return value;
	}
};
```

I membri possono essere anche `protected` o `private`. Uno specificatore di accesso controlla quali membri sono visibili alla classe, alle classi derivate e al codice esterno. `friend` può concedere accesso aggiuntivo a una funzione o classe specificata.

## Costruzione e oggetti nulli

Una classe può dichiarare uno o più costruttori. Un'espressione di costruzione crea un nuovo oggetto classe:

```VeroScript
class Counter
{
public:
	int value = 0;

	Counter(int initial)
	{
		value = initial;
	}
};

Counter counter = Counter(10);
```

Una lista di inizializzazione del costruttore può chiamare i costruttori delle basi dirette e inizializzare campi di istanza diretti prima del corpo del costruttore. Le voci dei campi nella lista vengono inizializzate nell'ordine di dichiarazione dei campi. Una lista di inizializzazione del costruttore può sovrascrivere l'inizializzatore predefinito nella dichiarazione di un campo (inclusi i campi `const`), saltando la valutazione del valore predefinito sovrascritto; i campi omessi continuano a usare i propri valori predefiniti. Vedi [Costanti](constants.md) per le regole sui campi `const`.

Le classi non sono aggregati (a differenza dei tipi `struct` idonei), quindi vengono inizializzate tramite i propri costruttori. Le classi generiche supportano la deduzione degli argomenti template di classe (CTAD) quando gli argomenti del costruttore determinano i parametri di tipo (ad esempio `Box b(42);` o `Box{42}` che deduce `Box<int>`), e i costruttori di classe possono dichiarare un parametro variadico tipizzato finale (ad esempio `Counter(int... values)`).

Durante la costruzione o la distruzione, le chiamate virtuali sull'oggetto utilizzano l'implementazione appartenente al tipo il cui costruttore o distruttore è attualmente in esecuzione, incluse le chiamate tramite helper o metodi associati. Un costruttore base non chiama un override sulla parte derivata ancora non inizializzata. Chiamare un metodo virtuale puro privo di implementazione in questa fase produce un errore di runtime. Una volta completata la costruzione, il normale dispatch dinamico utilizza il tipo derivato effettivo.

Se la costruzione fallisce, il distruttore del tipo fallito non viene eseguito. I membri inizializzati e le basi completate vengono rilasciati nell'ordine inverso di costruzione.

Un handle di classe può contenere `nullptr`:

```VeroScript
Counter empty = nullptr;
if (empty == nullptr)
{
	print("empty");
}
```

Chiamare un membro di istanza tramite un handle nullo produce un errore di runtime. Assicurati che un handle faccia riferimento a un oggetto valido prima di usarlo.

## Identità condivisa

Assegnare una variabile di classe a un'altra fa sì che entrambe facciano riferimento allo stesso oggetto:

```VeroScript
class Box
{
public:
	int value = 0;

	void set(int next)
	{
		value = next;
	}
};

Box first = Box();
Box second = first;
second.set(10);

print(first.value);  // 10
```

Costruisci un altro oggetto quando è richiesta un'identità indipendente; non copiare l'handle. Campi di classe, valori di classe nei contenitori e parametri di classe seguono la stessa semantica di identità condivisa.

## Oggetti `const` e metodi di interrogazione

Una funzione membro può essere qualificata con `const`, indicando che non può modificare i membri attraverso l'oggetto corrente. Un oggetto `const` può chiamare solo metodi validi per oggetti `const`:

```VeroScript
class Counter
{
public:
	int value = 0;

	int get() const
	{
		return value;
	}
};

const Counter counter = Counter();
print(counter.get());
```

Preferisci funzioni membro `const` per le operazioni che si limitano a ispezionare lo stato dell'oggetto. Una funzione membro non `const` non può essere chiamata tramite un oggetto `const`.

### Campi implementativi `mutable`

`mutable` è uno specificatore di campo contestuale per un campo di istanza non statico di una `struct` o `class`. Consente di aggiornare quel singolo campo da una funzione membro `const`:

```VeroScript
class Label
{
	string source;
	mutable string cached;

public:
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

`mutable` non rende scrivibile l'intero oggetto, non fornisce sicurezza tra thread e non può essere combinato con `const`, `static` o un campo riferimento. È contestuale anziché riservato globalmente: al di fuori di una dichiarazione di campo, `mutable` può ancora essere usato come identificatore ordinario dove la grammatica lo consente.

## Ereditarietà e metodi virtuali

Una classe può ereditare da una o più classi base e implementare interfacce. Usa `virtual` per i metodi con dispatch dinamico e `override` per rendere esplicita la ridefinizione di un metodo base:

```VeroScript
class Base
{
public:
	virtual int value() const
	{
		return 1;
	}
};

class Derived : public Base
{
public:
	int value() const override
	{
		return 2;
	}
};

int main()
{
	Base object = Derived();
	print(object.value());
}
```

Una classe astratta può dichiarare un metodo virtuale puro come `virtual int value() const = 0;`. Una classe con uno slot virtuale puro non implementato non può essere istanziata. Un distruttore virtuale garantisce il corretto percorso di distruzione quando un oggetto derivato viene distrutto attraverso l'identità della classe base.

### Chiamate esplicite ai metodi degli antenati

Per aggirare il dispatch dinamico per una singola chiamata e invocare l'implementazione di uno specifico antenato, qualifica il nome del metodo con il tipo antenato desiderato usando `::`:

```VeroScript
class A
{
public:
	virtual int value() const
	{
		return 1;
	}
};

class B : public A
{
public:
	int value() const override
	{
		return A::value() + 10;
	}
};

class C : public B
{
public:
	int fromA() const
	{
		return A::value(); // 1 (skips B)
	}

	int fromSuper() const
	{
		return Super::value(); // 11 (immediate base B)
	}
};

int main()
{
	C item = C();
	print(item.A::value()); // 1
	print(item.B::value()); // 11
	return 0;
}
```

- All'interno di un metodo di istanza, `A::f()` e `this.A::f()` invocano l'implementazione di `A` sull'oggetto corrente. All'esterno, usa `obj.A::f()` (o nomi antenati qualificati/generici come `obj.N::Base<int>::f()`).
- A differenza di `Super::f()`, che si rivolge sempre alla classe base immediata, la qualificazione esplicita dell'antenato può indirizzare qualsiasi classe base diretta o indiretta raggiungibile, oppure disambiguare l'ereditarietà multipla (`Left::f()` vs `Right::f()`).
- Solo la chiamata qualificata stessa è legata staticamente; le normali chiamate virtuali effettuate all'interno del metodo base scelto continuano a usare il dispatch dinamico sull'oggetto effettivo.
- Se un tipo derivato dichiara anche un campo con lo stesso nome di un tipo antenato `A`, `obj.A.f()` accede al campo mentre `obj.A::f()` viene diagnosticato come conflitto; introduci un alias di tipo (`using ParentA = A;`) e scrivi `obj.ParentA::f()` per selezionare l'implementazione dell'antenato.

Le regole complete su interfacce, accesso nell'ereditarietà ed ereditarietà multipla sono trattate nella documentazione delle [Interfacce](interfaces.md).

## Distruttori

Una classe può dichiarare un distruttore come `~TypeName()`, che viene eseguito al termine del ciclo di vita dell'oggetto. Un distruttore può essere anche virtuale o virtuale puro. Quando è coinvolta l'ereditarietà, scegli la progettazione del distruttore virtuale in base al modo in cui l'oggetto verrà distrutto.


## Definizioni fuori dalla classe

Dichiara i membri nella classe e definiscili successivamente nello stesso modulo sorgente usando `Type::member`. La definizione deve corrispondere ai tipi di parametri e di ritorno dichiarati, ai qualificatori di riferimento e a `const`. I costruttori non hanno tipo di ritorno. Si tratta di definizioni sorgente; non suddividere dichiarazioni e implementazioni in moduli script collegati indipendentemente.

```VeroScript
class Counter
{
public:
	Counter(int seed);
	int Add(int delta) const;
	int value;
};

Counter::Counter(int seed)
{
	this.value = seed;
}

int Counter::Add(int delta) const
{
	return this.value + delta;
}

void main()
{
	Counter counter = Counter(6);
	print(counter.Add(1));
}
```

I tipi annidati, le dichiarazioni locali, le regole di accesso e gli argomenti generici segmentati sono descritti in [Scope dei tipi](scope.md).

## Campi autoreferenziali

Una classe generica può memorizzare un handle alla propria specializzazione. Il campo può iniziare come `nullptr`; assegnare un altro oggetto ne preserva l'identità.

```VeroScript
class Node<T>
{
public:
	T value;
	Node<T> next = nullptr;
};
```

I campi di struct ricorsivi diretti o mutui memorizzati per valore rimangono non validi. Anche l'ereditarietà ciclica e l'espansione illimitata di template vengono rifiutate; continuano ad applicarsi i limiti di profondità del compilatore.

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/language-basics/classes.md) · [de-DE](../../de-DE/language-basics/classes.md) · [es-ES](../../es-ES/language-basics/classes.md) · [fr-FR](../../fr-FR/language-basics/classes.md) · [it-IT](classes.md) · [ja-JP](../../ja-JP/language-basics/classes.md) · [ko-KR](../../ko-KR/language-basics/classes.md) · [pt-BR](../../pt-BR/language-basics/classes.md) · [ru-RU](../../ru-RU/language-basics/classes.md) · [zh-CN](../../zh-CN/language-basics/classes.md) · [zh-TW](../../zh-TW/language-basics/classes.md)
