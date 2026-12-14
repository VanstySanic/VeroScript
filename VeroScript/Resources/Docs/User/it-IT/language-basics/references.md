# Riferimenti e semantica dei riferimenti

Un riferimento crea un alias verso una posizione di archiviazione o uno slot di handle esistente. Non crea un oggetto indipendente e non possiede l'oggetto a cui fa riferimento. I riferimenti di VeroScript sono utilizzati per parametri, alias locali, iterazione su intervalli, accesso agli elementi, ritorni per riferimento e catture per riferimento nelle lambda. Non sono puntatori generici di script e non supportano l'aritmetica dei puntatori.

## Parametri per riferimento

Dichiara i parametri per riferimento con `&` in coda. I chiamanti passano normalmente gli argomenti direttamente senza prefisso; il compilatore lega automaticamente il riferimento quando il parametro selezionato è un riferimento:

```VeroScript
void increment(int& value)
{
	value += 1;
}

int main()
{
	int value = 1;
	increment(value);
	print(value);
	return 0;
}
```

### Disambiguazione esplicita `&x`

Puoi scrivere `&expression` nel punto di chiamata per dichiarare esplicitamente che l'argomento deve legarsi a un parametro per riferimento:

- `&x` rifiuta parametri per valore e temporanei privi di archiviazione sottostante (e si applica solo agli argomenti di chiamata, non alle espressioni di operatori).
- Quando esistono sia un overload per valore `f(T)` sia un overload per riferimento `f(T&)` per lo stesso tipo esatto, `f(x)` preferisce `f(T)` per valore (senza modificare `x`), mentre `f(&x)` seleziona in modo non ambiguo l'overload per riferimento `f(T&)`.
- `f(x)` e `f(&x)` si legano allo stesso slot sottostante e selezionano la stessa istanziazione di template quando risolvono la stessa dichiarazione.

Poiché chiamate ordinarie come `increment(value)` legano `int&` automaticamente, i chiamanti devono tenere presente che una funzione che accetta `T&` può scrivere nella variabile del chiamante. Quando un insieme di overload contiene sia `f(int&)` sia `f(double)`, passare una variabile `int` tramite `f(a)` preferisce la corrispondenza esatta `int&` rispetto a una conversione numerica a `double`; scrivi `f(cast<double>(a))` per forzare l'overload per valore senza modificare `a`.

## Riferimenti di sola lettura e `const` a due livelli

Per tipi valore come scalari e struct, `const T&` (e `T const&`) è un riferimento di sola lettura. Può legarsi a una variabile `const`, a una variabile mutabile o a un valore temporaneo/convertito (creando uno slot temporaneo con scope di chiamata):

```VeroScript
int read_value(const int& value)
{
	return value;
}

int main()
{
	const int value = 42;
	print(read_value(value));
	print(read_value(10 + 5));
	return 0;
}
```

Per gli handle di classe (`class C`), `const` si applica indipendentemente all'oggetto destinazione e allo slot dell'handle:

| Tipo parametro | Può mutare i campi dell'oggetto? | Può riassegnare lo slot dell'handle del chiamante? |
| --- | --- | --- |
| `C&` | Sì | Sì |
| `C const&` | Sì | No |
| `const C&` | No | Sì |
| `const C const&` | No | No |

Quando un handle mutabile `C` viene passato a `const C const&`, il compilatore converte l'handle una volta in uno slot temporaneo di sola lettura con scope di chiamata anziché prendere in prestito direttamente lo slot mutabile del chiamante (coerentemente con l'inizializzazione locale `const C const&`). Le mutazioni sull'oggetto originale attraverso un altro handle mutabile restano visibili, mentre riassegnare la variabile `C` originale del chiamante non ridirige il parametro durante la chiamata. Passare una variabile `const C` prende invece in prestito direttamente lo slot originale.

Un riferimento mutabile non può legarsi a un oggetto `const` o a un ritorno per riferimento `const`. Preferisci `const T&` (o `const C const&`) quando una funzione deve solo ispezionare un oggetto.

### Migrazione dalla sintassi `ref` della 0.6.1

La parola chiave `ref` e il marcatore di chiamata `ref x` sono stati rimossi nella versione 0.7.1. Aggiorna dichiarazioni e chiamate come segue:

| Sintassi 0.6.1 | Sostituzione 0.7.1 | Note |
| --- | --- | --- |
| `ref T` (tipo valore o classe) | `T&` | Riferimento a slot mutabile. |
| `const ref T` (scalare / struct) | `const T&` | Riferimento a valore di sola lettura. |
| `const ref C` (handle di classe) | `C const&` | **Attenzione:** nella 0.6.1 `const ref C` fissava lo slot dell'handle mantenendo mutabile l'oggetto `C`. Usa `const C const&` solo se desideri che sia l'oggetto sia lo slot siano di sola lettura. |
| `f(ref x)` | `f(x)` oppure `f(&x)` | Il binding automatico `f(x)` è predefinito; usa `f(&x)` quando serve disambiguazione esplicita. |
| `catch (ref E e)` | `catch (E& e)` | Binding per riferimento dell'eccezione. |

## Alias di riferimento locali

Una variabile locale può essere dichiarata come alias verso un oggetto esistente:

```VeroScript
int main()
{
	int value = 1;
	int& alias = value;
	const int& view = value;

	alias = 2;
	print(view);
	return 0;
}
```

Sia `alias` sia `view` fanno riferimento all'archiviazione di `value`. Una variabile riferimento non diventa un oggetto indipendente e non copia la propria destinazione.

## Riferimenti nell'iterazione su intervalli

Una normale variabile di intervallo riceve il valore dell'elemento. Per tipi valore come le struct, modificare la variabile di ciclo non aggiorna il contenitore originale:

```VeroScript
for (Point point : points)
{
	point.x = 0;
}
```

Usa `T&` per rendere la variabile di ciclo un alias verso l'elemento originale:

```VeroScript
for (Point& point : points)
{
	point.x = 0;
}
```

Array, array nativi a dimensione fissa, deque e valori di mappa supportano l'iterazione su intervalli per riferimento. Usa `const T&` per una raccolta di sola lettura.

Quando l'iterazione su una mappa necessita sia della chiave sia del valore, usa `pair<K, V>&`; quando serve solo il valore, itera su `V&`:

```VeroScript
for (pair<string, int>& entry : counts)
{
	entry.second += 1;
}
```

## Riferimenti a elementi

Un elemento di array o mappa può essere passato direttamente come argomento per riferimento:

```VeroScript
void bump(int& value)
{
	value += 1;
}

bump(values[0]);
bump(counts["total"]);
```

Un riferimento a elemento non copia l'elemento, quindi le modifiche effettuate tramite esso rimangono nel contenitore originale dopo la chiamata. Anche campi annidati e percorsi di elementi possono produrre riferimenti, purché ogni oggetto nel percorso rimanga valido.

## Ritorni per riferimento

Una funzione può restituire un riferimento mutabile o di sola lettura. Un'espressione che restituisce un riferimento rimane un lvalue assegnabile e può essere incrementata o legata a un altro riferimento:

```VeroScript
int Counter = 1;
array<int> Values = array<int>();

int& counter_ref()
{
	return Counter;
}

int& first_value()
{
	return Values[0];
}

const int& read_counter()
{
	return Counter;
}

int main()
{
	Values.push(40);
	counter_ref() += 4;
	first_value() += 2;
	print(read_counter());
	return 0;
}
```

Un ritorno per riferimento deve puntare a un'archiviazione che rimanga valida. Può restituire una variabile globale, un elemento di contenitore, un campo di oggetto o un riferimento esistente; non può restituire una normale variabile locale di funzione la cui archiviazione sullo stack termina con la funzione. Un riferimento mutabile non può legarsi a un ritorno per riferimento `const`.

Anche una variabile handle di classe può essere riassegnata tramite un ritorno per riferimento: il riferimento punta allo slot dell'handle anziché copiare un nuovo oggetto. Questo differisce dal comportamento di identità condivisa della classe stessa e dovrebbe essere documentato esplicitamente in un'API.

## Riferimenti e tipi funzione

La direzione del riferimento fa parte del tipo funzione. Valori funzione e lambda possono usare `int&` o `const int&`; le chiamate legano automaticamente gli argomenti per riferimento (oppure accettano `&value` esplicito per la disambiguazione):

```VeroScript
void add_one(int& value)
{
	value += 1;
}

int main()
{
	function(int&) -> void mutate = add_one;
	int value = 3;
	mutate(value);
	print(value);
	return 0;
}
```

## Classificazione degli overload con riferimenti

Quando più overload sono utilizzabili, il compilatore confronta gli argomenti a coppie mediante dominanza di Pareto: un candidato vince se non è peggiore su alcun parametro ed è strettamente migliore su almeno un parametro.

- **Singolo parametro dello stesso tipo**: quando `f(T)` e `f(T&)` (o `f(const T&)`) hanno corrispondenze di tipo altrettanto esatte su un singolo argomento `x`, `f(x)` preferisce `f(T)` per valore (e anche un temporaneo preferisce `f(T)` rispetto a `f(const T&)`); passa `f(&x)` per selezionare `f(T&)` e scrivere su `x`. Quando esistono solo `f(T&)` e `f(const T&)`, un lvalue mutabile preferisce `f(T&)` e un lvalue di sola lettura preferisce `f(const T&)`. Una corrispondenza esatta `T&` prevale comunque su una conversione numerica implicita (ad esempio `f(int&)` prevale su `f(double)` per una variabile `int`).
- **Vera ambiguità multiparametro**: quando parametri diversi favoriscono candidati diversi (ad esempio `f(int, int&)` rispetto a `f(int&, int)` chiamati come `f(a, b)`), nessun candidato domina e la chiamata è genuinamente ambigua. Usa `f(a, &b)` o `f(&a, b)` per selezionare l'overload desiderato.
- **Espressioni di operatori**: `&x` esplicito è un marcatore valido solo per gli argomenti di chiamata e non viene mai usato nelle espressioni di operatori (`a + b`, `a[i]`).

```VeroScript
int pick(int value) { return 1; }
int pick(int& value) { value = 8; return 2; }

int main()
{
	int x = 3;
	assert(pick(x) == 1 && x == 3);
	assert(pick(&x) == 2 && x == 8);
	return 0;
}
```

## Restrizioni e ciclo di vita

- I parametri per riferimento mutabili non possono avere valori predefiniti. I parametri per riferimento di sola lettura possono usare letterali predefiniti supportati, che si legano a temporanei di proprietà del chiamante. I parametri per riferimento non possono essere variadici.
- I riferimenti non possiedono oggetti, non supportano l'aritmetica dei puntatori e non estendono automaticamente il ciclo di vita degli oggetti ordinari.
- `T&`, `T const&`, `const T&` e `const T const&` influiscono sui tipi funzione, sugli overload e sui controlli di binding.
- Un temporaneo legato a un riferimento di sola lettura vive per l'intera durata della chiamata che lo racchiude; restituire o catturare un riferimento a un temporaneo viene rifiutato.
- Un riferimento ordinario deve essere usato finché la sua archiviazione di destinazione rimane valida.
- Le catture per riferimento nelle lambda usano celle di riferimento condivise gestite, quindi una closure può sopravvivere in sicurezza alla funzione che l'ha creata; vedi [Lambda e valori funzione](lambdas.md).

Esempi eseguibili sui riferimenti sono elencati nell'[Indice degli esempi](../examples.md).

Un riferimento a un elemento di contenitore prende in prestito il contenitore e la voce originali. Riassegnare la variabile del contenitore non lo ridirige. L'assegnazione sul posto, l'aggiunta in coda e l'inserimento di chiavi non correlate nella mappa preservano la destinazione; una voce scaduta o una posizione occupata da un altro elemento produce una diagnostica di riferimento non valido. I ritorni per riferimento gestiti e le catture nelle lambda mantengono le proprie regole di ciclo di vita esistenti.

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/language-basics/references.md) · [de-DE](../../de-DE/language-basics/references.md) · [es-ES](../../es-ES/language-basics/references.md) · [fr-FR](../../fr-FR/language-basics/references.md) · [it-IT](references.md) · [ja-JP](../../ja-JP/language-basics/references.md) · [ko-KR](../../ko-KR/language-basics/references.md) · [pt-BR](../../pt-BR/language-basics/references.md) · [ru-RU](../../ru-RU/language-basics/references.md) · [zh-CN](../../zh-CN/language-basics/references.md) · [zh-TW](../../zh-TW/language-basics/references.md)
