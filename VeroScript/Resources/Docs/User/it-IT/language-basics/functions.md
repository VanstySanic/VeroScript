# Funzioni

Una funzione è una dichiarazione chiamabile con nome dotata di una lista di parametri e di un tipo di ritorno. Le funzioni possono essere definite a scope di modulo o come membri di una struct, classe o interfaccia.

## Dichiarazioni di funzione

Una dichiarazione di funzione contiene un tipo di ritorno, un nome, una lista di parametri e un corpo:

```VeroScript
int add(int left, int right)
{
	return left + right;
}
```

`void` indica che la funzione non restituisce alcun valore:

```VeroScript
void print_message(string message)
{
	print(message);
}
```

## Il punto di ingresso `main`

Il punto di ingresso di un'applicazione può restituire `int` o `void` e può accettare al massimo un parametro `string[]`. Un valore di ritorno `int` diventa il codice di uscita del processo; `void` viene trattato come `0`. Il parametro di ingresso non può essere un riferimento, variadico o con valore predefinito:

```VeroScript
int main(string[] args)
{
	if (len(args) == 0)
	{
		return 2;
	}
	print(args[0]);
	return 0;
}
```

Solo il modulo di ingresso può fornire `main`; un modulo libreria non può definire un punto di ingresso dell'applicazione.

Quando `int main` ritorna normalmente, o raggiunge la parentesi graffa di chiusura senza un `return` esplicito, il codice risultante è il valore restituito oppure `0`. `exit(n)` ha la precedenza sul valore di ritorno di `main`, e anche `exit(0)` registra che lo script ha richiesto esplicitamente l'uscita. Per le API del motore, un `ExitCode` diverso da zero non indica di per sé un fallimento del motore; un host dovrebbe ispezionare insieme `bSuccess`, `ExitCode` e `bExitRequested`.

I parametri e le variabili locali nel corpo della funzione seguono le normali regole di scope di funzione e di blocco.

## Parametri e valori di ritorno

Gli argomenti vengono associati ai parametri nell'ordine di dichiarazione. I loro tipi devono soddisfare le regole di conversione del linguaggio:

```VeroScript
double average(double total, int count)
{
	return total / count;
}
```

Il tipo di un'espressione `return` deve essere compatibile con il tipo di ritorno della funzione. Una funzione `void` può usare `return` senza espressione per terminare anticipatamente l'esecuzione.

## Argomenti predefiniti

Un parametro può fornire un valore predefinito. Se il chiamante omette tale argomento, viene utilizzata l'espressione predefinita dichiarata:

```VeroScript
int clamp(int value, int minimum = 0, int maximum = 100)
{
	if (value < minimum)
	{
		return minimum;
	}
	if (value > maximum)
	{
		return maximum;
	}
	return value;
}

int main()
{
	print(clamp(120));
	print(clamp(-1, -10, 10));
}
```

I parametri predefiniti devono formare una sequenza finale nella lista dei parametri. Non posizionare un parametro obbligatorio dopo uno facoltativo.

## Overloading delle funzioni

Più funzioni con lo stesso nome possono essere dichiarate nello stesso scope quando le loro liste di parametri le distinguono:

```VeroScript
int abs_value(int value)
{
	return value < 0 ? -value : value;
}

double abs_value(double value)
{
	return value < 0.0 ? -value : value;
}
```

Quando una funzione viene chiamata, il compilatore seleziona un overload usando il nome, il numero di argomenti, i tipi degli argomenti e le conversioni disponibili. Se più candidati corrispondono allo stesso livello, la compilazione fallisce con un'ambiguità di overload.

## Parametri per riferimento

I parametri per riferimento consentono a una funzione di modificare un oggetto posseduto dal chiamante usando `&` in coda (`T&`, `const T&`). I chiamanti passano normalmente gli argomenti direttamente; il compilatore lega il riferimento automaticamente, e `&value` può essere scritto esplicitamente per disambiguare gli overload:

```VeroScript
void increment(int& value)
{
	value += 1;
}

int main()
{
	int value = 1;
	increment(value);
}
```

VeroScript non ha un tipo puntatore generico a livello di script e i riferimenti non supportano l'aritmetica dei puntatori. Vedi [Riferimenti](references.md) per `const` a due livelli, la disambiguazione esplicita `&x` e la classificazione degli overload.

## Deduzione del tipo di ritorno e tipi di ritorno in coda

Le funzioni libere, i metodi statici, i metodi non virtuali e le funzioni generiche possono dedurre il proprio tipo di ritorno con `auto`, `auto&`, `const auto&` o `decltype(auto)`, oppure dichiarare un tipo di ritorno esplicito in coda con `auto name(...) -> ReturnType`:

```VeroScript
auto scale(int x) -> double
{
	return x * 1.5;
}

auto double_it(int x)
{
	return x * 2;
}

int GlobalCounter = 1;
decltype(auto) counter_ref()
{
	return (GlobalCounter);
}

int main()
{
	assert(double_it(3) == 6);
	assert(scale(2) == 3.0);
	counter_ref() = 9;
	assert(GlobalCounter == 9);
	return 0;
}
```

- L'`auto` ordinario rimuove i riferimenti e il `const` di livello superiore; `decltype(auto)` preserva il tipo esatto (inclusa la natura di riferimento) dell'espressione di ritorno, continuando comunque ad applicare i controlli sul ciclo di vita del ritorno per riferimento.
- Tutte le istruzioni `return` raggiungibili devono concordare esattamente sullo stesso tipo; i corpi vuoti o con solo `return` senza espressione deducono `void`.
- Le liste con parentesi graffe nude (`return {3, 4};`), `null`/`nullptr` nudi, `-> auto`, `auto main(...)`, i metodi virtuali/di interfaccia e le dichiarazioni native non possono usare la deduzione del tipo di ritorno.

## Parametri generici abbreviati

Le funzioni libere ordinarie e i metodi non virtuali possono usare parametri `auto`, `auto&` o `const auto&` come forma abbreviata per i parametri template:

```VeroScript
auto add_any(auto a, auto b)
{
	return a + b;
}

void bump_any(auto& value)
{
	value += 1;
}

int main()
{
	int n = 2;
	bump_any(n);
	assert(add_any(n, 4) == 7);
	assert(add_any(1, 2.5) == 3.5);
	return 0;
}
```

Ogni parametro `auto` introduce un parametro template indipendente. `auto...`, segnaposto annidati come `array<auto>` e parametri `auto` abbreviati su metodi virtuali, `main` o costruttori non sono supportati.

## Parametri variadici tipizzati e parameter pack

Una funzione può usare `T... name` per dichiarare una sequenza omogenea di argomenti con un unico tipo di elemento:

```VeroScript
void print_all(string... values)
{
	for (string value : values)
	{
		print(value);
	}
}
```

All'interno della funzione, un parametro variadico tipizzato omogeneo (`T... name`) si comporta come un `array<T>` (quindi `values...` e `sizeof...(values)` vengono rifiutati su di esso). Deve essere l'ultimo parametro, non può avere un valore predefinito e non può essere un riferimento (`T&...` vale solo per i template parameter pack). Per i parameter pack eterogenei elemento per elemento (`template<typename... Ts> void f(Ts... args)`) e le fold expression, vedi [Generics](generics.md).

## Valori funzione e lambda

Le funzioni possono essere passate come valori e le lambda possono creare funzioni anonime. Un tipo funzione descrive la propria lista di parametri e il tipo di ritorno:

```VeroScript
int apply(function(int) -> int operation, int value)
{
	return operation(value);
}

int main()
{
	function(int) -> int increment = function(int value) -> int => value + 1;
	print(apply(increment, 41));
}
```

`fn` è una forma abbreviata di `function`. Le regole di cattura per valori funzione e lambda, così come le funzioni generiche e le funzioni membro, sono trattate nei riferimenti dedicati.

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/language-basics/functions.md) · [de-DE](../../de-DE/language-basics/functions.md) · [es-ES](../../es-ES/language-basics/functions.md) · [fr-FR](../../fr-FR/language-basics/functions.md) · [it-IT](functions.md) · [ja-JP](../../ja-JP/language-basics/functions.md) · [ko-KR](../../ko-KR/language-basics/functions.md) · [pt-BR](../../pt-BR/language-basics/functions.md) · [ru-RU](../../ru-RU/language-basics/functions.md) · [zh-CN](../../zh-CN/language-basics/functions.md) · [zh-TW](../../zh-TW/language-basics/functions.md)
