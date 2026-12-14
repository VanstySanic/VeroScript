# Lambda e valori funzione

Una lambda è un valore funzione che può essere memorizzato, passato e invocato. I tipi funzione usano la grafia `function`; `fn` è il suo alias compatto.

## Tipi funzione

Un tipo funzione combina la lista dei parametri e il tipo di ritorno. Mantieni gli spazi attorno alla freccia nel codice pubblico in modo che le dichiarazioni più lunghe restino leggibili:

```VeroScript
function(int) -> int increment = function(int value) -> int => value + 1;
function() -> string get_name = function() -> string => "VeroScript";
function(int&, int) -> void mutate = function(int& value, int amount) -> void
{
	value += amount;
};
```

I valori funzione possono essere parametri, valori di ritorno o variabili locali:

```VeroScript
int apply(function(int) -> int operation, int value)
{
	return operation(value);
}

function(int) -> int double_value = function(int x) -> int => x * 2;
int result = apply(double_value, 21);
```

`fn(int) -> int` e `function(int) -> int` sono equivalenti. La documentazione pubblica e le dichiarazioni più lunghe utilizzano generalmente la grafia completa `function`.

## Espressioni lambda

Una lambda può usare un corpo a espressione oppure un corpo a blocco:

```VeroScript
function(int) -> int increment = function(int x) -> int => x + 1;

function(int) -> int square = function(int x) -> int
{
	return x * x;
};
```

Invoca un valore funzione con la stessa sintassi tra parentesi usata per una funzione ordinaria:

```VeroScript
int a = increment(41);
int b = square(5);
```

Quando un tipo funzione ha un parametro per riferimento, le chiamate legano automaticamente il riferimento (oppure accettano un marcatore esplicito `&expression` per la disambiguazione):

```VeroScript
void add_to(int& value, int amount)
{
	value = value + amount;
}

function(int&, int) -> void mutate = add_to;
int value = 40;
mutate(value, 2);
```

## Catture per valore

Una lambda può catturare variabili locali da uno scope contenitore. Una lambda ordinaria e `[=]` richiedono la cattura per valore; una lista esplicita cattura solo i nomi elencati:

```VeroScript
int base = 40;

function(int) -> int add = function(int x) -> int => x + base;
function(int) -> int add_explicit = [base](int x) -> int => x + base;
```

Le catture per valore vengono inizializzate quando la closure viene creata e sono di sola lettura per impostazione predefinita. Posiziona `mutable` dopo la lista dei parametri per modificare le catture possedute e conservare le modifiche tra chiamate successive. Copiare un valore funzione ne condivide l'ambiente; valutare nuovamente l'espressione di creazione produce un ambiente indipendente. Una sorgente `const` rimane `const` per una cattura ordinaria.

VM, Mixed, JIT e Core-backed AOT utilizzano gli stessi servizi di runtime. L'esportazione sorgente standalone verso C++/C# supporta le proprie catture per valore e le variabili statiche locali scalari; le catture per riferimento inizializzate, gli oggetti statici complessi e i riferimenti a variabili statiche esterne richiedono un percorso Core. L'esportazione sorgente verso Python rifiuta ancora le lambda e le variabili statiche locali.

L'esportazione C++ standalone richiede inoltre Core AOT quando una lambda restituisce un riferimento e possiede catture o un ricevitore: il suo riferimento nativo non può trattenere l'archiviazione della closure dopo che il valore funzione è stato rilasciato.

Una lista di cattura vuota `[]` non cattura alcuna variabile locale esterna, mentre i nomi globali restano disponibili tramite la normale ricerca dei nomi:

```VeroScript
function(int) -> int increment = [](int x) -> int => x + 1;
```

## Catture per riferimento

VeroScript supporta le catture per riferimento. `[&]` cattura per riferimento le variabili locali esterne utilizzate, e `[&name]` cattura per riferimento solo la variabile nominata. Una cattura predefinita può essere combinata con catture per valore esplicite:

```VeroScript
int running = 40;
function() -> int next = [&]() -> int
{
	running++;
	return running;
};

print(next());
print(running);

int step = 2;
function() -> int advance = [=, &running]() -> int
{
	running += step;
	return running;
};
```

Le forme di cattura disponibili sono:

- `[&]`: cattura per riferimento le variabili locali esterne utilizzate.
- `[&name]`: cattura `name` per riferimento.
- `[=]` o una lambda ordinaria `function(...)`: cattura per valore le variabili locali esterne utilizzate.
- `[=, &name]`: cattura per valore per impostazione predefinita, eccetto `name`.
- `[&, name]`: cattura per riferimento per impostazione predefinita, eccetto `name`.
- `[]`: non cattura alcuna variabile locale esterna.

Una variabile locale catturata per riferimento viene promossa in un'archiviazione condivisa sicura. Una closure può quindi sopravvivere alla funzione che l'ha creata senza mantenere uno slot di stack pendente; lo scope contenitore, un'altra closure sullo stesso binding e la closure corrente osservano lo stesso stato mutabile. Se il binding esterno è `const`, la cattura per riferimento ne preserva la natura di sola lettura.

I nomi in una lista di cattura esplicita devono riferirsi a binding esterni consentiti. Una cattura non può ripetere in modo ridondante una forma già coperta da una cattura predefinita. Una lista di cattura vuota non può accedere a una variabile locale esterna; le variabili globali e i membri di oggetto restano soggetti alla propria ricerca dei nomi e semantica degli handle.

## Restituire una lambda da una funzione membro

Una funzione membro può restituire un valore funzione che cattura lo stato dell'oggetto corrente:

```VeroScript
class Counter
{
public:
	int value;

	Counter(int initial)
	{
		value = initial;
	}

	function() -> int getter()
	{
		return function() -> int => value;
	}
};

Counter counter = Counter(42);
function() -> int get = counter.getter();
int current = get();
```

Qui `value` è un membro di oggetto anziché una normale variabile locale uscita dallo scope. La closure segue comunque la semantica degli handle di classe e del ciclo di vita degli oggetti; la cattura per riferimento cambia il modo in cui si accede a un binding, non il fatto che un oggetto arbitrario venga copiato automaticamente per valore.

Se una lambda utilizza il ricevitore stesso, il ricevitore segue la semantica del tipo contenitore. Un ricevitore di classe viene mantenuto come handle condiviso, quindi la closure può osservare modifiche successive ai campi. Un ricevitore di struct viene catturato come snapshot per valore, quindi le modifiche successive alla struct originale non alterano il ricevitore catturato. Le lambda annidate mantengono o copiano il ricevitore già catturato secondo la stessa regola. Una lambda senza catture non può utilizzare `this`.

## Relazione con i riferimenti

Le regole di chiamata per i parametri per riferimento, i ritorni per riferimento e le sorgenti di riferimento sicure sono trattate in [Riferimenti e semantica dei riferimenti](references.md). La cattura per riferimento è una regola delle closure e non può essere sostituita da una normale cattura per valore.

Vedi la voce Lambda nell'[Indice degli esempi](../examples.md) per un esempio completo.

## Deduzione del tipo di ritorno, lambda generiche e lambda template esplicite

Le lambda possono omettere il `-> ReturnType` esplicito sia nella forma con corpo espressione sia in quella con corpo a blocco, anche senza un tipo di destinazione `function` atteso:

- **Deduzione del tipo di ritorno**: senza un tipo funzione di destinazione, il tipo di ritorno viene dedotto per valore dal corpo (ad esempio `auto inc = [](int x) { return x + 1; };`, oppure `void` quando non viene restituito alcun valore). Usa un `-> T&` o `-> decltype(auto)` esplicito quando è richiesto un ritorno per riferimento; `-> auto` viene rifiutato.
- **Lambda variadiche tipizzate**: le lambda accettano un parametro variadico omogeneo finale come `auto count = [](int... xs) { return len(xs); };`, e possono anche convertirsi in `fn(array<int>) -> int`.
- **Lambda generiche**: usa parametri `auto` (`[](auto x, auto y) { return x + y; }`) per accettare tipi di argomento diversi a ogni chiamata.
- **Lambda template esplicite**: le lambda con parentesi quadre supportano un'intestazione template esplicita `[]<typename T>(T a, T b) { return a + b; }` (e `[]<class T>`, `[]<T>`, parametri di valore, `requires` e parameter pack con fold expression). Le lambda `fn(...)` e `function(...)` non accettano intestazioni template `<...>`.

```VeroScript
int main()
{
	auto inc = [](int x) { return x + 1; };
	auto same_add = []<typename T>(T a, T b) { return a + b; };
	auto sum_all = []<typename... Ts>(Ts... xs) { return (0 + ... + xs); };
	auto count_ints = [](int... xs) { return len(xs); };

	assert(inc(2) == 3);
	assert(same_add(1, 2) == 3);
	assert(sum_all(1, 2, 3) == 6);
	assert(count_ints(4, 5) == 2);
	return 0;
}
```

## Catture inizializzate, `mutable` e variabili statiche locali

`mutable` consente di modificare lo stato catturato per valore tra le chiamate e funziona sia con tipi di ritorno dedotti sia espliciti (ad esempio `[count = 0]() mutable { return ++count; }` oppure `[count = 0]() mutable -> int { return ++count; }`).

Per le costanti statiche locali, `static const int value = 42;` e `const static int value = 42;` sono equivalenti. Preferisci `static const` per coerenza di scrittura.

```VeroScript
function() -> int make_counter()
{
	return [count = 0]() mutable -> int { return ++count; };
}

int remember_first(int seed)
{
	static int value = seed;
	return ++value;
}

void capture_example()
{
	auto next = make_counter();
	auto alias = next;
	assert(next() == 1 && alias() == 2);
	int total = 0;
	auto advance = [&target = total, step = 2]() -> int { target += step;
		return target; };
	assert(advance() == 2 && total == 2);
	assert(remember_first(10) == 11 && remember_first(99) == 12);
}
```

Gli inizializzatori di cattura vengono valutati una sola volta, da sinistra a destra, nello scope contenitore. I nuovi nomi sono visibili solo nel corpo. `[&name = expression]` richiede un lvalue trattenibile e preserva la constness della sorgente. Variabili globali, campi statici di tipo e variabili statiche locali restano ricerche dirette per nome; usa una cattura inizializzata per crearne uno snapshot.

Una variabile statica locale viene inizializzata al primo raggiungimento ed è condivisa dalle chiamate successive. Le closure provenienti dalla stessa espressione lambda condividono le sue variabili statiche di funzione. Un'inizializzazione fallita può essere ritentata dopo una pulizia riuscita; un'inizializzazione ricorsiva segnala un errore. Stati di programma, sessioni e worker sono isolati. Azzerare lo stato fa ripartire il ciclo. Le variabili statiche di tipo riferimento non sono supportate.

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/language-basics/lambdas.md) · [de-DE](../../de-DE/language-basics/lambdas.md) · [es-ES](../../es-ES/language-basics/lambdas.md) · [fr-FR](../../fr-FR/language-basics/lambdas.md) · [it-IT](lambdas.md) · [ja-JP](../../ja-JP/language-basics/lambdas.md) · [ko-KR](../../ko-KR/language-basics/lambdas.md) · [pt-BR](../../pt-BR/language-basics/lambdas.md) · [ru-RU](../../ru-RU/language-basics/lambdas.md) · [zh-CN](../../zh-CN/language-basics/lambdas.md) · [zh-TW](../../zh-TW/language-basics/lambdas.md)
