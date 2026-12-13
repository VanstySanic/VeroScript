# Membri statici

Un membro dichiarato con `static` appartiene al tipo stesso anziché a una singola istanza di oggetto. Un campo statico ha un'unica posizione di archiviazione a livello di tipo e un metodo statico non richiede un oggetto ricevitore.

## Tipi di utilità statici

`static class` e `static struct` dichiarano contenitori di utilità non istanziabili. Ogni campo e metodo dichiarato al loro interno è trattato come statico ed è accessibile tramite il nome del tipo e `::`:

```VeroScript
public static class Math
{
	public double Square(double value)
	{
		return value * value;
	}
}

static struct Limits
{
	int MaxRetries = 3;
}

void main()
{
	print(Math::Square(4.0));
	print(Limits::MaxRetries);
}
```

Una `static class` o una `static struct` non può essere costruita né usata come tipo base. Non può essere generica, dichiarare costruttori o distruttori, dichiarare membri `using` o contenere un blocco di inizializzazione predefinita. I suoi campi non possono essere `mutable` e i suoi metodi non possono usare modificatori di istanza come `virtual`, `override`, `final`, virtuale puro o `const`. Le sezioni di accesso si applicano comunque: una `static class` segue l'accesso predefinito delle classi, mentre una `static struct` segue l'accesso predefinito delle struct. Usa una normale `class` o `struct` quando il tipo necessita di istanze, ereditarietà o stato di istanza.

## Campi statici

Accedi a un campo statico tramite il nome del tipo e `::`. Il campo `Total` seguente è condiviso da tutte le istanze di `Counter`:

```VeroScript
class Counter
{
public:
	static int Total = 0;
	int id;

	Counter()
	{
		Counter::Total = Counter::Total + 1;
		id = Counter::Total;
	}
};

Counter first = Counter();
Counter second = Counter();
print("{} {}", first.id, Counter::Total);
```

I campi statici restano soggetti al controllo degli accessi. Dichiara un campo in una sezione `public` quando codice esterno al tipo deve accedervi.

## Metodi statici

Chiama un metodo statico tramite il nome del tipo senza creare un oggetto per la chiamata:

```VeroScript
class Counter
{
public:
	static int Total = 0;

	static int Peek()
	{
		return Counter::Total;
	}
};

int current = Counter::Peek();
```

Un metodo statico non ha alcun oggetto istanza implicito, quindi non può accedere direttamente ai campi non statici né chiamare membri dipendenti dall'istanza. Passa esplicitamente un oggetto quando occorre un membro di istanza:

```VeroScript
class Formatter
{
public:
	string prefix;

	static string with_prefix(Formatter formatter, string value)
	{
		return formatter.prefix + value;
	}
};
```

## Membri statici nei tipi generici

Ogni istanza di tipo concreto di un tipo generico dispone di un'archiviazione statica indipendente. Ad esempio, `Box<int>::Count` e `Box<string>::Count` sono valori separati:

```VeroScript
class Box<T>
{
public:
	static int Count = 0;
	T value;
};

Box<int>::Count = Box<int>::Count + 1;
Box<string>::Count = Box<string>::Count + 1;
```

Quando usi un membro statico, preferisci qualificarlo con il nome completo del tipo. Questo chiarisce che il membro appartiene al tipo piuttosto che a un'istanza di oggetto.

## Valori predefiniti dei membri e inizializzazione

Il valore predefinito di un campo di istanza viene valutato durante la normale costruzione di quell'istanza. Può chiamare un metodo statico dichiarato successivamente nel suo tipo proprietario, incluso un proprietario generico, e legge il valore statico corrente anziché uno snapshot catturato alla compilazione. Costruire un'altra istanza non reimposta i campi statici del tipo. Continuano ad applicarsi le regole di controllo degli accessi, constness e inizializzazione dei costruttori.

```VeroScript
class Sample<T>
{
public:
	static int Seed = 7;
	T snapshot = Sample<T>::Read();

	static T Read()
	{
		return cast<T>(Sample<T>::Seed);
	}
};

int main()
{
	Sample<int> first = Sample<int>();
	Sample<int>::Seed = 11;
	Sample<int> second = Sample<int>();
	print(first.snapshot);
	print(second.snapshot);
	print(first.snapshot);
	return 0;
}
```

L'output è `7`, `11`, `7`, su righe separate.

All'interno di un tipo generico o annidato, il proprio nome lessicale si riferisce alla specializzazione corrente e mantiene gli argomenti di tipo/valore esterni. Gli argomenti esterni espliciti, come `Outer<int>::Inner`, rimangono espliciti. Un alias dello stesso tipo concreto condivide la sua archiviazione statica. Un valore locale con lo stesso nome rimane un valore nelle espressioni, e un `::` iniziale continua a selezionare lo scope radice; vedi [Scope](scope.md).

I campi statici di tipo vengono inizializzati come parte dell'avvio del modulo in ciascuno stato di esecuzione; ciò differisce dall'inizializzazione al primo raggiungimento di una variabile statica locale a una funzione. Le dipendenze statiche generiche identificabili vengono preparate prima dell'inizializzatore che le consuma. Memorizzare semplicemente una lambda non ne invoca il corpo, e un campo nullable o un contenitore vuoto non costruisce i valori dei propri elementi. Non trattare questo comportamento come inizializzazione lazy arbitraria né come un ordinamento totale tra tipi non correlati: mantieni semplici le dipendenze ed esegui esplicitamente in `main` gli effetti collaterali dipendenti dall'ordine.

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/language-basics/static-members.md) · [de-DE](../../de-DE/language-basics/static-members.md) · [es-ES](../../es-ES/language-basics/static-members.md) · [fr-FR](../../fr-FR/language-basics/static-members.md) · [it-IT](static-members.md) · [ja-JP](../../ja-JP/language-basics/static-members.md) · [ko-KR](../../ko-KR/language-basics/static-members.md) · [pt-BR](../../pt-BR/language-basics/static-members.md) · [ru-RU](../../ru-RU/language-basics/static-members.md) · [zh-CN](../../zh-CN/language-basics/static-members.md) · [zh-TW](../../zh-TW/language-basics/static-members.md)
