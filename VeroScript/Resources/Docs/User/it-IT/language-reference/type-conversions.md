# Conversioni di tipo

La conversione di tipo determina se un'espressione può essere utilizzata come valore di un altro tipo. La validità di una conversione dipende dal tipo sorgente, dal tipo di destinazione e dal contesto dell'espressione.

## Tipi numerici

Tipi interi e in virgola mobile compatibili possono partecipare ad assegnazioni, passaggio di argomenti e operazioni secondo le regole di conversione numerica del linguaggio. Gli interi a larghezza fissa sono utili ai confini espliciti di dimensione dei dati; quando converti verso un tipo più stretto o senza segno, verifica che l'intervallo di valori non venga troncato o alterato in modo imprevisto.

```VeroScript
int count = 10;
double total = count;
int rounded = to_int(total);
```

Usa una costruzione esplicita del tipo di destinazione o una forma di conversione esplicita quando l'intento è rilevante. Non usare la concatenazione di stringhe o la conversione implicita come sostituto della conversione numerica.

## Contesti di conversione

VeroScript distingue le conversioni consentite automaticamente da quelle che devono essere richieste esplicitamente:

| Contesto | Scopo | Regole importanti |
| --- | --- | --- |
| Assegnazione, passaggio di argomenti e valori di ritorno | Conversione implicita | Vengono considerate le conversioni numeriche compatibili e le conversioni compatibili di classe base/interfaccia. Può partecipare anche un costruttore a singolo valore non `explicit`. |
| `cast<T>(value)` | Conversione o costruzione esplicita | Supporta conversioni esplicite numeriche, di enum con scope, di riferimento, di interfaccia, tramite costruttore e tramite operatore di conversione definito dall'utente. Un cast di riferimento controllato fallito solleva un errore a runtime. |
| `try_cast<T>(value)` | Conversione fallibile | Restituisce `optional<T>`. Una conversione di riferimento a runtime fallita diventa un `optional` vuoto. Non chiama un costruttore `explicit`. |
| `const_cast<T>(value)` | Rimozione della capacità di accesso `const` | La sorgente deve essere `const` e avere lo stesso tipo canonico di `T`. Non è una conversione di valore e non esegue alcun controllo di tipo a runtime. |

Il compilatore non concatena conversioni definite dall'utente. Non converte silenziosamente `A` in `B` e poi `B` in `C` solo perché esistono entrambe le conversioni singole.

## Tipi di testo

`string` e `wstring` sono tipi distinti e non possono essere mescolati direttamente in assegnazioni, confronti o concatenazioni. Usa le funzioni di conversione esplicite della libreria standard:

```VeroScript
string text = "hello";
wstring wide = to_wstring(text);
string restored = to_string(wide);
```

Usa `to_string` quando converti valori numerici o booleani in testo anziché affidarti a concatenazioni implicite di tipi misti.

## Costruttori di conversione e operatori di conversione

Un costruttore che accetta un singolo parametro per valore può essere usato come costruttore di conversione quando non è marcato `explicit`:

```VeroScript
struct Meter
{
	int value;

	Meter(int input)
	{
		value = input;
	}
};

Meter assigned = 7;
```

Marca il costruttore come `explicit` quando deve essere chiamabile solo tramite costruzione diretta o un `cast<T>` esplicito:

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
// UserId invalid = 9; // Compile error.
```

Anche un operatore di conversione definito dall'utente come `operator bool()` può partecipare dove il linguaggio consente una conversione definita dall'utente. Usa tali operatori con parsimonia affinché la conversione implicita rimanga prevedibile.

`cast<T>` può richiedere esplicitamente un operatore di conversione definito dall'utente corrispondente. `try_cast<T>` è limitato ai casi primitivi, di enum con scope e di riferimento/interfaccia documentati; non invoca costruttori né operatori di conversione definiti dall'utente.

## `cast<T>`

`cast<T>(value)` richiede una conversione esplicita. Supporta conversioni numeriche compatibili, conversioni da e verso interi sottostanti di enum con scope, conversioni controllate di riferimenti a classi e interfacce e costruzione esplicita di una struct o classe di destinazione.

```VeroScript
double precise = cast<double>(7);
int narrowed = cast<int>(2.9);

enum class Mode
{
	Idle = 3
};

Mode mode = cast<Mode>(3);
int raw_mode = cast<int>(mode);
```

Per i riferimenti a classi e interfacce, `cast<T>` verifica la relazione a runtime quando è necessario un downcast o un cross-cast. Un cast di riferimento controllato fallito è un errore a runtime. Una conversione da struct a interfaccia utilizza la rappresentazione di interfaccia del valore struct; la conversione da classe a interfaccia preserva l'identità condivisa della classe. Un cast riuscito verso un valore struct segue la semantica a valore.

`cast<T>` non rimuove la capacità di accesso `const`. Se la sorgente è `const`, il risultato rimane accessibile come `const`. Usa `const_cast<T>` solo per la rimozione intenzionale di `const` descritta di seguito.

## Sintassi di cast tra parentesi

`(T)expression` è una scrittura alternativa di `cast<T>(expression)`. Utilizza le stesse regole di conversione esplicita, inclusi i casi numerici, di enum con scope, di riferimento/interfaccia, di costruzione esplicita e di operatore di conversione definito dall'utente corrispondente:

```VeroScript
double b = 3.75;
int a = (int)b;
int same = cast<int>(b);

int calls = 0;
int touch(double value)
{
	calls += 1;
	return (int)value;
}

int main()
{
	(void)touch(2.75);
	print("a={}, calls={}", a, calls);
	return 0;
}
```

Il parser riconosce questa forma in posizione di espressione unaria. Un semplice nome di tipo utente può risultare ambiguo rispetto a un'espressione di valore, quindi preferisci `cast<T>` quando il tipo di destinazione inteso non è ovvio.

`(void)expression;` è uno scarto esplicito del risultato valido solo come istruzione. Valuta l'espressione esattamente una volta, ne preserva gli effetti collaterali e gli errori a runtime e ne scarta il risultato. Lo stesso prefisso è accettato in un inizializzatore `for`. Non è un'espressione di valore: `(void)expr` non può essere usato come argomento, valore di assegnazione, operando aritmetico o espressione annidata. Una normale istruzione `expression;` ha lo stesso comportamento a runtime; il prefisso `(void)` documenta l'intenzione di scartare il risultato.

## `try_cast<T>`

`try_cast<T>(value)` è la controparte fallibile per conversioni primitive, di enum con scope e di riferimento/interfaccia. Il suo risultato è `optional<T>`:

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

Base base = Derived();
optional<Derived> found = try_cast<Derived>(base);
optional<Other> missing = try_cast<Other>(base);

if (found.has_value())
{
	print("derived");
}

if (!missing.has_value())
{
	print("not compatible");
}
```

`try_cast` restituisce un `optional` valorizzato per una conversione riuscita. Una conversione di riferimento controllata fallita restituisce un `optional` vuoto. Una conversione di riferimento nullo è comunque una conversione riuscita verso una destinazione nullable e può quindi produrre un `optional` valorizzato contenente `nullptr`. Le conversioni numeriche producono il valore convertito; ad esempio, `try_cast<int>(2.9)` contiene `2`.

`try_cast<T>` non seleziona un costruttore `explicit`. Usa `cast<T>` quando l'operazione prevista è la costruzione esplicita.

## `const_cast<T>`

`const_cast<T>(value)` è un meccanismo strettamente delimitato per rimuovere `const`. L'espressione sorgente deve essere `const` e il suo tipo canonico deve corrispondere esattamente a `T` dopo la risoluzione degli alias:

```VeroScript
class Counter
{
public:
	int value = 41;
};

int main()
{
	Counter const fixedSlot = Counter();
	const_cast<Counter>(fixedSlot).value = 42;
	print(fixedSlot.value);
	return 0;
}
```

Questo esempio modifica un campo dell'oggetto classe condiviso. `const_cast<int>(view)` produce un valore scalare, non un riferimento assegnabile, quindi `const_cast<int>(view) = 42` non è valido. Il cast non trasforma una copia scalare in un alias della sua memoria originale.

L'operazione rimuove solo la capacità di accesso `const` a tempo di compilazione. Non converte il valore, non ne cambia il tipo a runtime e non esegue un cast controllato. Rimuove solo il `const` dello slot esterno (mai il `const` a livello di oggetto su `const C`) ed è appropriata solo quando l'handle o il valore sottostante viene copiato intenzionalmente in uno slot mutabile.

Le forme seguenti vengono rifiutate:

```VeroScript
const int number = 1;
// const_cast<double>(number); // The target type must be exactly int.
// const_cast<int>(mutable_value); // The source must be const.
```

## Struct, classi, interfacce e contenitori

Le conversioni di struct seguono la semantica a valore e creano una copia del valore struct. Un campo struct che è esso stesso un handle condiviso mantiene comunque la semantica handle di quel campo. Le conversioni di classe preservano l'identità condivisa dell'oggetto:

```VeroScript
interface IReadable
{
	virtual int read() const = 0;
};

struct Point : IReadable
{
	int value;
	int read() const override
	{
		return value;
	}
};

Point point = Point();
IReadable readable = point;
```

Convertire una struct in un'interfaccia crea la rappresentazione di valore richiesta dall'interfaccia; convertire una classe in un'interfaccia preserva l'identità condivisa dell'oggetto classe. Il tipo concreto deve implementare tutti i metodi virtuali puri richiesti dall'interfaccia.

I tipi di elemento, chiave e valore dei contenitori devono soddisfare le regole delle rispettive dichiarazioni. Una funzione o un tipo generico può essere istanziato solo quando i suoi argomenti soddisfano i vincoli dichiarati; un vincolo `where` non allenta altrimenti le regole di conversione.

## Conversioni su cui non fare affidamento

`nullptr` si applica solo ai tipi handle nullable. I tipi di testo non possono essere scambiati tramite assegnazione ordinaria e un valore struct non può essere scambiato con un handle di classe solo perché i loro campi sembrano simili. Preferisci tipi di destinazione espliciti ai confini di binding host e interfacce.

## Confine di `const_cast<T>` in 0.5.1

Nella versione 0.5.1, `readonly<T>` è stato rimosso e `const_cast<T>` rimuove solo il `const` dello slot esterno (mai il `const` interno dell'oggetto puntato su `const C`).

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/language-reference/type-conversions.md) · [de-DE](../../de-DE/language-reference/type-conversions.md) · [es-ES](../../es-ES/language-reference/type-conversions.md) · [fr-FR](../../fr-FR/language-reference/type-conversions.md) · [it-IT](type-conversions.md) · [ja-JP](../../ja-JP/language-reference/type-conversions.md) · [ko-KR](../../ko-KR/language-reference/type-conversions.md) · [pt-BR](../../pt-BR/language-reference/type-conversions.md) · [ru-RU](../../ru-RU/language-reference/type-conversions.md) · [zh-CN](../../zh-CN/language-reference/type-conversions.md) · [zh-TW](../../zh-TW/language-reference/type-conversions.md)
