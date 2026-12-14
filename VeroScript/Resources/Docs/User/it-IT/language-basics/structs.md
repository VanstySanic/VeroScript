# Struct

`struct` definisce un tipo utente con semantica per valore. Una struct può contenere campi, metodi, costruttori e distruttori. Può inoltre ereditare da un singolo tipo base o implementare interfacce. L'oggetto struct stesso viene copiato per valore; ogni campo segue comunque la semantica del proprio tipo.

## Dichiarazione e membri

Una dichiarazione di struct è composta da un nome e da un elenco di membri. I membri di una struct sono `public` per impostazione predefinita:

```VeroScript
struct Point
{
	int x = 0;
	int y = 0;

	void translate(int dx, int dy)
	{
		this.x += dx;
		this.y += dy;
	}
};
```

All'interno di una funzione membro, `this` si riferisce all'oggetto struct corrente. Un membro accessibile tramite il suo nome semplice può essere acceduto anche come `this.member`.

Le struct supportano il controllo degli accessi `public`, `protected` e `private`. Sebbene i membri siano pubblici per impostazione predefinita, usa uno specificatore di accesso esplicito quando l'accesso deve essere limitato:

```VeroScript
struct Account
{
public:
	int id = 0;

private:
	int balance = 0;
};
```

## Costruzione e inizializzazione

I campi possono fornire espressioni di inizializzazione predefinite. Una struct può anche dichiarare costruttori; la costruzione seleziona un overload in base alla lista degli argomenti:

```VeroScript
struct Point
{
	int x = 0;
	int y = 0;

	Point()
	{
	}

	Point(int new_x, int new_y)
	{
		x = new_x;
		y = new_y;
	}
};

Point origin = Point();
Point point = Point(3, 4);
Point literal = Point{7, 8};
```

Una lista di inizializzazione del costruttore può inizializzare campi di istanza diretti prima del corpo del costruttore. Le voci dei campi nella lista vengono inizializzate nell'ordine di dichiarazione dei campi. Una lista di inizializzazione del costruttore può sovrascrivere l'inizializzatore predefinito nella dichiarazione di un campo (inclusi i campi `const`): l'espressione predefinita non viene valutata quando viene sovrascritta, e i campi omessi continuano a usare i propri valori predefiniti nella dichiarazione; vedi [Costanti](constants.md) per le regole sui campi `const`. Un campo non può comparire più di una volta nella stessa lista di inizializzazione.

### Costruzione aggregata, designata e variadica

Una `struct` con soli campi pubblici non statici, senza classi base, senza campi riferimento e senza costruttori o distruttori dichiarati dall'utente è un **aggregato** e supporta tre forme aggiuntive di inizializzazione (tutte valutate rigorosamente da sinistra a destra):

- **Inizializzazione aggregata con parentesi graffe**: `Point p{3, 4};`, `Point p = {3, 4};` o `Point{3}` (i campi finali omessi usano i propri valori predefiniti nella dichiarazione). Le liste con parentesi graffe rifiutano le conversioni restrittive (ad esempio `int{3.25}` viene rifiutato).
- **Inizializzazione aggregata con parentesi tonde**: `Point p(3, 4);` o `Point(3)`. L'inizializzazione aggregata con parentesi tonde segue le normali regole di conversione implicita anziché le regole sulle conversioni restrittive delle parentesi graffe.
- **Inizializzatori designati**: `Point p{.x = 3, .y = 4};` o `Point{.y = 4};` inizializza i campi per nome nell'ordine di dichiarazione. I campi omessi usano i propri valori predefiniti (i valori predefiniti sovrascritti non vengono valutati). Nomi duplicati, nomi fuori ordine, combinazione di voci posizionali e designate allo stesso livello e designatori tra parentesi tonde vengono rifiutati.

Le struct e le classi generiche supportano inoltre la **deduzione degli argomenti template di classe (CTAD)** (ad esempio `Duo p(3, 4)` o `Duo{3, 4}` per `template<typename T> struct Duo { T x; T y; };`, e il tipo integrato `pair(1, "x")` / `pair{1, "x"}`), e i costruttori possono dichiarare un **parametro variadico tipizzato** finale come `S(int... xs)` (raccolto in un `array<int>`).

```VeroScript
struct Config
{
	int width = 800;
	int height = 600;
	bool fullscreen = false;
};

int main()
{
	Config a{.height = 720};
	Config b(1280, 600, true);
	assert(a.width == 800 && a.height == 720 && !a.fullscreen);
	assert(b.width == 1280 && b.height == 600 && b.fullscreen);
	return 0;
}
```

## Semantica per valore

Assegnare una struct ne copia il valore. Modificare un campo diretto nella copia non altera la struct originale:

```VeroScript
struct Counter
{
	int value = 0;
};

Counter first = Counter();
Counter second = first;
second.value = 10;

print(first.value);  // 0
print(second.value); // 10
```

La semantica per valore descrive l'oggetto struct stesso. Se un campo è un `array<T>`, una `map<K, V>` o un altro tipo con handle condiviso, quel campo mantiene il proprio comportamento di handle condiviso quando la struct viene copiata. Copia esplicitamente il contenuto del contenitore quando occorre un contenitore indipendente.

## Metodi e riferimenti

Un metodo di struct può leggere o modificare l'oggetto corrente. Usa un parametro per riferimento quando una funzione deve modificare direttamente la struct del chiamante:

```VeroScript
struct Point
{
	int x = 0;
	int y = 0;

	Point(int new_x, int new_y)
	{
		x = new_x;
		y = new_y;
	}

	void translate(int dx, int dy)
	{
		x += dx;
		y += dy;
	}
};

void reset(Point& point)
{
	point.x = 0;
	point.y = 0;
}

int main()
{
	Point point = Point{3, 4};
	point.translate(1, 2);
	reset(point);
	print("{}, {}", point.x, point.y);
	return 0;
}
```

I parametri ordinari e l'iterazione su intervalli per valore creano copie per valore della struct. I parametri per riferimento e l'iterazione su intervalli per riferimento scrivono direttamente sull'oggetto originale. Vedi [Riferimenti](references.md) per le regole dettagliate.

## Campi implementativi `mutable`

Un campo non statico di una struct può essere contrassegnato con `mutable` quando una funzione membro `const` deve aggiornare uno stato implementativo, ad esempio una cache:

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

Solo il campo contrassegnato beneficia di questa eccezione. `mutable` non può essere combinato con `const`, `static` o un campo riferimento, e non costituisce un meccanismo di sincronizzazione.

## Ereditarietà e interfacce

Una struct può ereditare da una struct base e implementare una o più interfacce:

```VeroScript
interface IReadable
{
	virtual int read() const = 0;
};

struct Counter : IReadable
{
	int value = 0;

	int read() const
	{
		return value;
	}
};
```

Convertire una struct in un tipo interfaccia crea la rappresentazione per valore richiesta dall'interfaccia. Modificare quel valore interfaccia non si propaga alla struct originale. L'ereditarietà delle interfacce è trattata nella pagina [Interfacce](interfaces.md); i vincoli generici sono trattati nella pagina [Generics](generics.md).

## Membri speciali predefiniti

```VeroScript
struct Record
{
	int value = 0;
	Record() = default;
	Record(const Record& other) = default;
	Record& operator=(const Record& other) = default;
	bool operator==(const Record& other) const = default;
	bool operator!=(const Record& other) const = default;
};
```

Una struct può richiedere la costruzione di copia, l'assegnazione e l'uguaglianza membro per membro. La costruzione di copia non riesegue gli inizializzatori dei campi. L'assegnazione aggiorna i sotto-oggetti esistenti e restituisce l'oggetto originale per riferimento. Un campo `const` o riferimento può rendere non disponibile l'assegnazione predefinita; copia e uguaglianza rimangono capacità separate.

Le classi possono richiedere l'uguaglianza predefinita pur mantenendo la copia condivisa dell'handle. Le operazioni eliminate o inaccessibili non ripiegano mai su una copia grezza. La costruzione diretta può selezionare un costruttore di copia esplicito; l'inizializzazione implicita non può farlo. I risultati appena costruiti da un costruttore non richiedono una copia aggiuntiva. Le operazioni di spostamento (move) negli script non sono introdotte.

Queste dichiarazioni utilizzano l'esecuzione Core, incluso il fallback VM in modalità Mixed/JIT e Core AOT. L'esportazione sorgente standalone verso C++, C# e Python rifiuta i membri predefiniti non supportati. Esempio: `default_special_members.vs`.

I tipi annidati, le dichiarazioni locali, le regole di accesso e gli argomenti generici segmentati sono descritti in [Scope dei tipi](scope.md).

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/language-basics/structs.md) · [de-DE](../../de-DE/language-basics/structs.md) · [es-ES](../../es-ES/language-basics/structs.md) · [fr-FR](../../fr-FR/language-basics/structs.md) · [it-IT](structs.md) · [ja-JP](../../ja-JP/language-basics/structs.md) · [ko-KR](../../ko-KR/language-basics/structs.md) · [pt-BR](../../pt-BR/language-basics/structs.md) · [ru-RU](../../ru-RU/language-basics/structs.md) · [zh-CN](../../zh-CN/language-basics/structs.md) · [zh-TW](../../zh-TW/language-basics/structs.md)
