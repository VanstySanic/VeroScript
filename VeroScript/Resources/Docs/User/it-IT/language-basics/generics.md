# Generics

I generics permettono a un tipo o a una funzione di utilizzare parametri di tipo e di valore nella propria dichiarazione e di sostituire argomenti concreti nei punti di utilizzo. VeroScript supporta struct, classi, interfacce e funzioni generiche, insieme ai vincoli di interfaccia `where`, ai vincoli a tempo di compilazione `requires (...)` finali e alle dichiarazioni riutilizzabili `concept`.

## Tipi generici

Dichiara i parametri di tipo tra parentesi angolari dopo il nome del tipo:

```VeroScript
class Duo<T, U = int>
{
public:
	T first;
	U second;

	Duo(T first_value, U second_value)
	{
		first = first_value;
		second = second_value;
	}
};

Duo<string> text_pair = Duo<string>("score", 10);
Duo<int, string> number_pair = Duo<int, string>(10, "points");
```

I parametri di tipo finali possono avere tipi predefiniti, e un tipo predefinito può riferirsi a un parametro di tipo precedente. Gli argomenti di tipo espliciti formano un prefisso; gli argomenti successivi possono essere dedotti dal contesto o dagli argomenti della chiamata. Anche classi generiche, struct e il tipo integrato `pair` supportano la **deduzione degli argomenti template di classe (CTAD)** dagli argomenti del costruttore o di aggregato (ad esempio `Duo("score", 10)` deduce `Duo<string, int>`, e `pair(1, "x")` / `pair{1, "x"}` deduce `pair<int, string>`).

## Funzioni generiche

Dichiara i parametri di tipo della funzione dopo il nome della funzione:

```VeroScript
T identity<T>(T value)
{
	return value;
}

string text = identity<string>("VeroScript");
int number = identity(42);
```

Quando gli argomenti forniscono informazioni sufficienti, gli argomenti di tipo possono essere omessi. Forniscili esplicitamente quando occorre selezionare un tipo particolare.

`template<T>` è un'altra grafia leggibile per una dichiarazione generica. Segue le stesse regole generiche di un nome di tipo o funzione seguito da `<T>`:

```VeroScript
template<T>
T identity_again(T value)
{
	return value;
}
```

## Vincoli di tipo

Usa `where` per richiedere un contratto di interfaccia a un parametro di tipo:

```VeroScript
interface IReadable
{
	virtual int read() const = 0;
};

T read_once<T>(T value) where T : IReadable
{
	return value;
}
```

Un parametro di tipo può avere più vincoli di interfaccia:

```VeroScript
T describe<T>(T value) where T : IReadable, IName
{
	return value;
}
```

I vincoli vengono verificati a tempo di compilazione. Un tipo concreto usato per chiamare una funzione generica o istanziare un tipo generico deve soddisfare ogni vincolo dichiarato.

Un alias di tipo interfaccia o una catena di alias può essere usato come vincolo: dopo `using Readable = IReadable;`, scrivi `where T : Readable`. Sono supportati anche gli alias verso interfacce generiche concrete come `IBox<int>`. L'alias viene risolto nel modulo della dichiarazione e l'argomento concreto deve comunque implementare l'interfaccia risultante.

## Vincoli a tempo di compilazione (`requires`), `concept` e `if constexpr`

VeroScript separa i vincoli di interfaccia, i vincoli booleani a tempo di compilazione, i concept strutturali riutilizzabili e la diramazione a tempo di compilazione all'interno del corpo:

| Costrutto | Ruolo | Esempio |
| --- | --- | --- |
| `template<...>` o `<...>` dopo il nome | Dichiara parametri template di tipo e di valore | `template<T, int N>` oppure `readBlock<T, int N>` |
| `template<Concept T>` | Vincolo concept abbreviato a singolo parametro | `template<Addable T>` oppure `combine<Addable T>` |
| `where` | Richiede la conformità a un'interfaccia | `where T : IReader` |
| `requires (...)` | Filtra un candidato tramite un'espressione `bool` a tempo di compilazione | `requires (N > 0 && N <= 64)` |
| `concept` | Nomina un vincolo a tempo di compilazione riutilizzabile o un controllo di espressione | `concept Readable<T> = requires(T x) { x.read(); };` |
| `if constexpr (...)` | Seleziona un ramo a tempo di compilazione dentro un corpo già scelto | `if constexpr (std::Hashable<T>) { ... }` |

### Clausole `requires (...)` finali

Funzioni libere generiche, template di metodi, classi, struct e interfacce generiche accettano una clausola `requires` finale facoltativa dopo `where` (e dopo eventuali qualificatori di metodo o liste di ereditarietà):

```VeroScript
interface IReader
{
	virtual int read(int size) = 0;
};

class Reader : public IReader
{
public:
	int read(int size) override
	{
		return size;
	}
};

template<T, int N>
int readBlock(T input)
	where T : IReader
	requires (N > 0 && N <= 64)
{
	return input.read(N);
}

int main()
{
	print(readBlock<Reader, 16>(Reader())); // 16
	return 0;
}
```

- La condizione deve valutarsi in un `bool` a tempo di compilazione (gli interi non vengono convertiti implicitamente). Si applica il normale cortocircuito (`&&`, `||`, `!`), quindi `requires (N != 0 && 64 / N > 0)` si valuta in sicurezza come `false` quando `N == 0`.
- Quando l'intera condizione è un singolo riferimento a un concept, le parentesi esterne possono essere omesse (`requires Readable<T>`).
- I vincoli vengono verificati in ordine: prima `where`, poi le abbreviazioni di concept nella lista dei parametri da sinistra a destra, infine `requires` finale. Un vincolo `false` elimina il candidato senza istanziarne il corpo, consentendo la selezione di altri overload utilizzabili.
- **Limiti dell'ambito v1**: clausole `requires` prefisse autonome, vincoli sugli alias template, vincoli su dichiarazioni non template e la dichiarazione di due overload con firma altrimenti identica distinti unicamente da clausole `requires` diverse non sono attualmente supportati.

### Dichiarazioni `concept` e controlli `requires(T x) { ... }`

Usa `concept` per dare un nome a vincoli riutilizzabili su parametri di tipo o di valore. Un'espressione `requires(params) { ... }` verifica se le espressioni sono valide e, facoltativamente, controlla il loro tipo di risultato esatto con `{ expr } -> ExpectedType;`:

```VeroScript
template<T>
concept Addable = requires(T a, T b)
{
	a + b;
};

template<T>
concept ClosedAddable = requires(T a, T b)
{
	{ a + b } -> T;
};

template<Addable T>
T sum_two(T a, T b)
{
	return a + b;
}

int main()
{
	print(sum_two(20, 22)); // 42
	if constexpr (ClosedAddable<int>)
	{
		print("closed");
	}
	return 0;
}
```

- Sono supportate entrambe le forme `template<T> concept Name = ...;` e `concept Name<T> = ...;`.
- `concept` e `requires` sono parole chiave contestuali: funzioni ordinarie, variabili o tipi chiamati `concept` o `requires` restano validi al di fuori delle posizioni di vincolo.
- Le verifiche di concept controllano la validità delle espressioni e gli accessi senza eseguire costruttori, metodi o callback dell'host.
- Per i concept incorporati relativi alle chiavi dei contenitori (`std::Equatable<T>` e `std::Hashable<K>`), vedi [Contenitori](containers.md). Per le query e le trasformazioni di tipo a tempo di compilazione (`std::traits`), vedi [Type traits a tempo di compilazione](../standard-library/traits.md).

## Parameter pack variadici e fold expression

Le dichiarazioni template supportano **parameter pack** finali per i tipi (`typename... Ts`, `class... Ts`, `Concept... Ts` o dopo il nome `<Ts...>`), per i valori a tempo di compilazione (`int... Ns`) e per i parametri di funzione (`Ts... args`, `Ts&... refs`):

- **Dimensione ed espansione del pack**: `sizeof...(Ts)` e `sizeof...(args)` restituiscono il numero di elementi a tempo di compilazione. I pattern seguiti da `...` si espandono elemento per elemento (ad esempio `forward(args...)`, `array<int>{args...}` o `Point{xs, ys}...`).
- **Quattro forme di fold expression** (sempre tra parentesi):
  - Fold unario sinistro: `(... op pack)` — ad es. `(... - xs)` per `10, 3, 2` produce `((10 - 3) - 2) == 5`.
  - Fold unario destro: `(pack op ...)` — ad es. `(xs - ...)` per `10, 3, 2` produce `(10 - (3 - 2)) == 9`.
  - Fold binario sinistro: `(init op ... op pack)` — ad es. `(20 - ... - xs)` produce `(((20 - 10) - 3) - 2) == 5`.
  - Fold binario destro: `(pack op ... op init)` — ad es. `(xs - ... - 20)` produce `(10 - (3 - (2 - 20))) == -11`.
- **Pack vuoti**: `&&` unario si riduce a `true`, `||` unario si riduce a `false`, i fold binari valutano `init` una volta e i fold aritmetici unari vuoti vengono rifiutati.
- **Distinzione dai parametri variadici tipizzati**: un parametro variadico tipizzato omogeneo `int... xs` raccoglie gli argomenti in un `array<int>` (e non supporta `xs...` né `sizeof...(xs)`), mentre un template parameter pack `Ts... xs` espande ciascun argomento eterogeneo in modo indipendente.

```VeroScript
template<typename... Ts>
auto left_sub(Ts... xs)
{
	return (... - xs);
}

template<typename... Ts>
auto right_sub(Ts... xs)
{
	return (xs - ...);
}

template<typename... Ts>
int count_args(Ts... xs)
{
	return sizeof...(xs);
}

int main()
{
	assert(left_sub(10, 3, 2) == 5);
	assert(right_sub(10, 3, 2) == 9);
	assert(count_args(1, "a", true) == 3);
	assert(count_args() == 0);
	return 0;
}
```

## Membri generici e interfacce

Un tipo generico può ereditare da un'interfaccia o da un tipo base generico, e un'interfaccia stessa può avere parametri di tipo:

```VeroScript
interface IBox<T>
{
	virtual T get() const = 0;
};

class Box<T> : public IBox<T>
{
public:
	T value;

	T get() const override
	{
		return value;
	}
};
```

I membri di una dichiarazione generica continuano a seguire le normali regole per controllo degli accessi, metodi virtuali, overload e membri statici. I membri statici generici hanno archiviazione indipendente per ogni tipo concreto; vedi [Membri statici](static-members.md).

## Limiti dei parametri di tipo

Un parametro di tipo può essere usato solo con operazioni che il compilatore può stabilire dalla sua dichiarazione. Aggiungi un vincolo `where` prima di chiamare un metodo di interfaccia o accedere a un membro vincolato; non fare affidamento su membri impliciti non dichiarati.

L'accesso statico qualificato come `T::member` viene verificato dopo la sostituzione del tipo concreto: quel tipo deve fornire il campo statico o il metodo statico accessibile corrispondente. Continuano ad applicarsi le regole di accesso, overload e `const`/riferimento. Vedi [Membri statici](static-members.md) per esempi su self types, alias e valori predefiniti dei campi.

I tipi annidati, le dichiarazioni locali, le regole di accesso e gli argomenti generici segmentati sono descritti in [Scope dei tipi](scope.md).

## Template di metodi e parametri di valore

`T`, `typename T` e `class T` dichiarano parametri di tipo. Metodi di istanza, metodi statici e helper di interfaccia non virtuali dotati di corpo possono possedere parametri template propri. I parametri interni non possono nascondere i parametri esterni. I template di metodi non possono essere `virtual`, `override` o `final`.

```VeroScript
template<typename T>
class Box
{
public:
	template<class U = T>
	U echo(U value)
	{
		return value;
	}
};

template<typename T, int Count = 4>
struct Buffer
{
	T values[Count];
	int capacity() const { return Count; }
};
```

I parametri di valore accettano `bool`, interi a larghezza fissa ed enum di script o dell'host registrati. Il loro tipo può dipendere da un parametro di tipo precedente: `template<typename T, T Value>`. I valori sono costanti immutabili a tempo di compilazione. Sono supportati espressioni scalari pure, cast controllati, membri di enum e inizializzatori `const` valutabili; le [funzioni `constexpr` qualificate](../language-reference/constexpr.md) possono essere valutate; altre funzioni e callback dell'host non vengono eseguiti. Overflow, divisione per zero, valori fuori intervallo e identità di enum non corrispondenti sono errori. Le dimensioni degli array fissi vengono verificate dopo la sostituzione.

Dopo il primo valore predefinito, tutti i restanti parametri propri devono avere valori predefiniti. I valori predefiniti si legano nel contesto di dichiarazione e possono riferirsi a parametri esterni o precedenti. Le chiamate applicano gli argomenti prefissi espliciti, deducono dalla struttura dei tipi degli argomenti e poi riempiono i valori predefiniti. I valori degli argomenti a runtime non deducono i parametri di valore.

`box.echo<string>("x")` seleziona esplicitamente i template; `box.echo("x")` consente l'inferenza. `f<>()` considera solo i template. Viene confrontata per prima la qualità delle conversioni; i candidati ordinari prevalgono a parità di conversioni. Un ulteriore ordinamento usa la specializzazione strutturale dimostrabile, altrimenti la chiamata è ambigua. La ricerca dei tipi preferisce l'arità totale propria esatta prima del completamento con valori predefiniti; più dichiarazioni completabili con valori predefiniti sono ambigue.

`identity<int>`, `box.echo<string>` e i riferimenti a metodi statici formano entità chiamabili; una firma di destinazione esplicita `fn(...) -> ...` può assistere l'inferenza. I nomi stringa dinamici non istanziano mai template di metodi aperti. Le definizioni fuori classe utilizzano un'intestazione template per ciascun proprietario generico e per il metodo, associando i parametri per posizione senza ripetere i valori predefiniti.

Vedi [method_templates.vs](../../../../Scripts/examples/method_templates.vs), [value_template_parameters.vs](../../../../Scripts/examples/value_template_parameters.vs) e [template_methods_main.vs](../../../../Scripts/examples/template_methods_main.vs). Queste funzionalità utilizzano Core VM/Mixed/JIT o Core AOT; gli esportatori sorgente indipendenti diagnosticano i template non supportati prima dell'output. Le librerie compilate conservano le dichiarazioni aperte per nuovi argomenti del consumatore senza i sorgenti originali. La riflessione su dichiarazioni aperte non istanzia corpi eseguibili.

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/language-basics/generics.md) · [de-DE](../../de-DE/language-basics/generics.md) · [es-ES](../../es-ES/language-basics/generics.md) · [fr-FR](../../fr-FR/language-basics/generics.md) · [it-IT](generics.md) · [ja-JP](../../ja-JP/language-basics/generics.md) · [ko-KR](../../ko-KR/language-basics/generics.md) · [pt-BR](../../pt-BR/language-basics/generics.md) · [ru-RU](../../ru-RU/language-basics/generics.md) · [zh-CN](../../zh-CN/language-basics/generics.md) · [zh-TW](../../zh-TW/language-basics/generics.md)
