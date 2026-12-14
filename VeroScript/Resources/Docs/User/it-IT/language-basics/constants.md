# Costanti

Una costante è una variabile o un membro che non può essere modificato tramite il suo nome dichiarato. VeroScript utilizza `const` per le costanti.

`const` fornisce accesso in sola lettura; non richiede l'inizializzazione a tempo di compilazione. Usa [constexpr](../language-reference/constexpr.md) quando un valore scalare supportato deve essere noto durante la compilazione.

## Variabili costanti

`const` può essere usato per variabili locali e a livello di modulo. Una costante deve essere inizializzata al momento della dichiarazione:

```VeroScript
const int max_count = 100;

int main()
{
	const string product_name = "VeroScript";
	print(product_name);
}
```

Dopo l'inizializzazione, una costante non può essere assegnata tramite quel nome:

```VeroScript
const int limit = 10;
// limit = 20; // Compile error.
```

La costante mantiene comunque il tipo indicato nella dichiarazione. `const` non converte il valore né ne modifica lo scope.

## Membri costanti

Una struct o una classe può dichiarare un campo costante:

```VeroScript
class Settings
{
public:
	const int version = 1;
};
```

Un campo non statico (con o senza inizializzatore predefinito nella dichiarazione) può essere inizializzato o sovrascritto nella lista di inizializzazione del costruttore:

```VeroScript
struct Settings
{
	const int version = 1;

	Settings()
	{
	}

	Settings(int initial_version)
		: version(initial_version)
	{
	}
};

int main()
{
	Settings a = Settings();
	Settings b = Settings(7);
	assert(a.version == 1 && b.version == 7);
	return 0;
}
```

La lista può nominare solo campi di istanza diretti. Le voci relative alle basi dirette nella lista di inizializzazione del costruttore vengono eseguite per prime; le voci dei campi vengono poi eseguite nell'ordine di dichiarazione dei campi, prima del corpo del costruttore. Quando una lista di inizializzazione del costruttore inizializza esplicitamente un campo che dispone anche di un valore predefinito nella dichiarazione (usando `x(expr)`, `x{expr}`, `x()` o `x{}`), il valore predefinito nella dichiarazione viene saltato (valutato 0 volte); i campi omessi continuano a usare i propri valori predefiniti nella dichiarazione. Un campo non può comparire due volte nella stessa lista di inizializzazione. L'assegnazione nel corpo del costruttore rimane un'assegnazione ordinaria e pertanto non può modificare un campo `const`.

## `const` a due livelli e permessi dei wrapper

Per i tipi valore (scalari e struct), il prefisso `const T` e il suffisso `T const` sono equivalenti. Per gli handle di classe (`class C`) e i wrapper condivisi (`shared<T>` / `handle<T>`), `const` esterno e `const` interno controllano permessi distinti:

| Dichiarazione | Può riassociare slot/wrapper? | Può mutare oggetto/payload bersaglio? | Note |
| --- | --- | --- | --- |
| `C` | Sì | Sì | Slot handle mutabile e oggetto mutabile. |
| `const C` | Sì | No | Lo slot handle può essere riassociato; l'oggetto bersaglio è in sola lettura. |
| `C const` | No | Sì | Lo slot handle è fisso; l'oggetto bersaglio rimane mutabile. |
| `const C const` | No | No | Sia lo slot handle sia l'oggetto bersaglio sono in sola lettura. |
| `const shared<int>` | No | No | Lo slot wrapper è in sola lettura; il payload intero non può essere mutato attraverso questo percorso. |
| `const shared<C>` (o `const handle<C>`) | No | Sì | Lo slot wrapper non può essere riassociato a un altro payload, mentre l'oggetto `C` mutabile interno rimane scrivibile. |
| `shared<const C>` (o `handle<const C>`) | Sì | No | Lo slot wrapper può essere riassociato, mentre l'oggetto `C` referenziato è in sola lettura. |
| `const shared<const C>` | No | No | Sia lo slot wrapper sia l'oggetto `C` referenziato sono in sola lettura. |

I tipi wrapper non inoltrano implicitamente l'accesso ai campi; accedi ai campi tramite `.value.field` o `.get().field` (i metodi vengono inoltrati come documentato).

## Funzioni membro `const`

Una funzione membro può utilizzare `const` dopo la lista dei parametri per indicare che non può modificare lo stato mutabile dell'oggetto corrente:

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
```

Le funzioni membro `const` sono adatte per le interrogazioni. La possibilità di chiamare una funzione membro dipende dalla constness dell'oggetto e dal qualificatore `const` della funzione.

### L'eccezione `mutable`

Un campo di istanza non statico può essere contrassegnato con `mutable` quando rappresenta stato implementativo che un'interrogazione `const` è autorizzata ad aggiornare, più comunemente una cache:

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

Questa eccezione si applica solo al campo contrassegnato. Non rende un oggetto `const` generalmente scrivibile né rende sicuro l'accesso concorrente. Un campo `mutable` non può essere al contempo `const`, `static` o un campo riferimento.

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/language-basics/constants.md) · [de-DE](../../de-DE/language-basics/constants.md) · [es-ES](../../es-ES/language-basics/constants.md) · [fr-FR](../../fr-FR/language-basics/constants.md) · [it-IT](constants.md) · [ja-JP](../../ja-JP/language-basics/constants.md) · [ko-KR](../../ko-KR/language-basics/constants.md) · [pt-BR](../../pt-BR/language-basics/constants.md) · [ru-RU](../../ru-RU/language-basics/constants.md) · [zh-CN](../../zh-CN/language-basics/constants.md) · [zh-TW](../../zh-TW/language-basics/constants.md)
