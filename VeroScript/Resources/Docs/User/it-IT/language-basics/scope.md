# Scope

Lo scope determina dove un nome è valido nel codice sorgente. Gli scope comuni di VeroScript includono lo scope di modulo, namespace, funzione, blocco e membro.

## Scope di blocco

Le parentesi graffe all'interno di una funzione o di un'istruzione di controllo di flusso creano un blocco. Una variabile locale è valida dalla sua dichiarazione fino alla fine del blocco che la racchiude:

```VeroScript
int main()
{
	int outer = 1;

	if (outer > 0)
	{
		int inner = 2;
		print(outer);
		print(inner);
	}

	// inner is out of scope here.
	print(outer);
}
```

Un blocco interno può accedere ai nomi già dichiarati in un blocco esterno. Un blocco esterno non può accedere alle variabili locali dichiarate in un blocco interno.

## Scope di funzione

I parametri di funzione e le variabili locali appartengono allo scope della funzione. Funzioni diverse possono usare lo stesso nome locale; ciascuna dichiarazione è separata:

```VeroScript
void first()
{
	int value = 1;
	print(value);
}

void second()
{
	int value = 2;
	print(value);
}
```

## Scope di modulo

Variabili, funzioni e tipi dichiarati al livello superiore appartengono al modulo corrente. Le dichiarazioni non esportate sono normalmente disponibili solo all'interno del modulo; le dichiarazioni esportate possono essere utilizzate da altri moduli secondo le regole di importazione.

## Scope di namespace

Un namespace colloca le dichiarazioni in uno spazio di nomi separato:

```VeroScript
namespace math
{
	int add(int left, int right)
	{
		return left + right;
	}
}

int main()
{
	print(math::add(1, 2));
}
```

Ai membri di un namespace si può accedere con `.` o `::`. Un namespace non sostituisce un modulo: i moduli organizzano le importazioni di file e pacchetti, mentre i namespace organizzano i nomi delle dichiarazioni.

### Nomi qualificati dalla radice

Un `::` iniziale avvia la ricerca dallo scope globale/radice:

```VeroScript
int GlobalValue = 3;

namespace Feature
{
	int GlobalValue = 9;

	int read_root_value()
	{
		return ::GlobalValue;
	}
}
```

`::GlobalValue` non esegue il fallback sul namespace corrente, su un alias di tipo locale o su una direttiva `using namespace`. Usa questa forma quando intendi riferirti esplicitamente alla dichiarazione radice. La stessa qualificazione radice può essere usata per nominare un tipo o un namespace di livello radice, e `using namespace ::Name` è valido.

## Scope di membro

I campi e i metodi in una struct, classe o interfaccia appartengono allo scope dei membri del tipo. L'accesso è limitato tramite `public`, `protected` e `private`:

```VeroScript
class Counter
{
private:
	int value = 0;

public:
	int get()
	{
		return value;
	}
};
```

Le funzioni membro possono usare `this` per accedere all'oggetto corrente. I membri statici non dipendono da una particolare istanza di oggetto e hanno regole di accesso diverse.

## Occultamento dei nomi

Uno scope interno può dichiarare lo stesso nome di uno scope esterno. La dichiarazione interna nasconde quindi quella esterna. Evita lo shadowing non necessario perché rende più difficile leggere la risoluzione dei nomi.


## Tipi annidati e locali

I tipi possono dichiarare classi, struct, interfacce, enum e alias di tipo annidati. Usa `Outer::Inner`; ciascun segmento generico fornisce i propri argomenti, ad esempio `Outer<int>::Inner<string>`. Un tipo annidato pubblico è accessibile tramite un tipo esterno esportato. I percorsi `private`/`protected` e gli alias pubblici seguono i normali controlli di accesso.

I blocchi eseguibili possono dichiarare tipi locali. I loro nomi sono visibili dalla dichiarazione fino alla fine del blocco; un altro blocco può nasconderli. I tipi locali possono usare tipi visibili, alias, costanti enum e parametri generici. Non catturano variabili esterne né un `this` esterno. Passa esplicitamente un oggetto per accedere ai suoi membri di istanza. I membri statici mantengono un unico spazio di archiviazione per tipo concreto e istanza di esecuzione.

```VeroScript
class Outer<T>
{
public:
	struct Inner<U>
	{
		T key;
		U value;
	};
};

void main()
{
	Outer<int>::Inner<string> item = Outer<int>::Inner<string>();
	item.key = 7;
	item.value = "saved";
	struct Result
	{
		int count = 1;
	};
	Result result = Result();
	print("{} {} {}", item.key, item.value, result.count);
}
```

I metodi annidati non locali possono essere definiti tramite `T Outer<T>::Inner<U>::read() { ... }`, incluso un file sorgente importato che fornisce la definizione corrispondente. I tipi locali mantengono i corpi dei propri metodi all'interno della dichiarazione locale o del corpo generato da un processore. Le dichiarazioni anticipate indipendenti, la riapertura del corpo di un tipo e le definizioni di metodi locali da un altro file non sono supportate.

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/language-basics/scope.md) · [de-DE](../../de-DE/language-basics/scope.md) · [es-ES](../../es-ES/language-basics/scope.md) · [fr-FR](../../fr-FR/language-basics/scope.md) · [it-IT](scope.md) · [ja-JP](../../ja-JP/language-basics/scope.md) · [ko-KR](../../ko-KR/language-basics/scope.md) · [pt-BR](../../pt-BR/language-basics/scope.md) · [ru-RU](../../ru-RU/language-basics/scope.md) · [zh-CN](../../zh-CN/language-basics/scope.md) · [zh-TW](../../zh-TW/language-basics/scope.md)
