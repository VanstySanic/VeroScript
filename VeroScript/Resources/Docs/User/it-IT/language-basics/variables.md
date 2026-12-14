# Variabili

Una variabile è una dichiarazione con nome e tipo che memorizza un valore a runtime. Le variabili possono essere dichiarate a scope di modulo, all'interno di funzioni o blocchi e come membri di struct o classi.

## Dichiarazioni

Una dichiarazione di variabile specifica un tipo, un nome e un inizializzatore:

```VeroScript
int count = 0;
int limit = 10;
string name = "VeroScript";
```

Le variabili a livello di modulo, le variabili `const`, le variabili `auto` e i riferimenti richiedono un inizializzatore esplicito alla dichiarazione. Le variabili locali mutabili con tipo esplicito possono omettere l'inizializzatore (ad esempio, `int count;`) purché ogni percorso del flusso di controllo assegni un valore prima della prima lettura; i contenitori locali vengono costruiti con il costruttore predefinito quando dichiarati senza inizializzatore. I campi di struct e classi possono omettere l'inizializzatore e in tal caso seguono le regole di default dei campi del rispettivo tipo.

## Inizializzazione

VeroScript supporta le chiamate a costruttori e l'inizializzazione con parentesi graffe:

```VeroScript
array<int> values = array<int>{1, 2, 3};
map<string, int> counts = map<string, int>();
```

I tipi definiti dall'utente possono essere inizializzati chiamando un costruttore:

```VeroScript
struct Point
{
	int x;
	int y;
};

int main()
{
	Point point = Point();
	point.x = 10;
	point.y = 20;
}
```

## Assegnazione

Dopo la dichiarazione, una variabile può essere modificata con un'espressione di assegnazione:

```VeroScript
int value = 1;
value = 2;
value += 3;
```

I due lati di un'assegnazione devono soddisfare le regole di conversione del linguaggio. L'assegnazione non cambia il tipo statico della variabile.

## Variabili locali e globali

Una variabile dichiarata in una funzione o in un blocco è locale. Una variabile dichiarata a scope di modulo è globale e può essere acceduta dalle funzioni nello stesso modulo:

```VeroScript
int global_count = 0;

void increment()
{
	global_count += 1;
}
```

L'accesso a una variabile globale tra moduli è soggetto alle regole di importazione ed esportazione. Lo scope descrive dove un nome è valido; la visibilità è influenzata anche dai confini dei moduli e dagli specificatori di accesso.

## `auto`, `decltype` e structured binding

`auto` deduce il tipo dall'inizializzatore e supporta l'inizializzazione per copia (`=`), diretta con parentesi tonde (`auto a(1)`) e diretta con parentesi graffe a singolo elemento (`auto b{1}`), oltre ai gruppi di dichiarazioni dello stesso tipo (`auto x(1), y{2}, z = x + y;`):

```VeroScript
int main()
{
	auto a(1);
	auto b{2};
	auto c = a + b;
	auto first = 1, second = first + 1;
	assert(c == 3 && second == 2);
	return 0;
}
```

Una variabile `auto` deve essere inizializzata. Le liste con parentesi graffe vuote o multi-elemento (`auto x{}`, `auto x{1, 2}`), le forme copy-list (`auto x = {1}`), `null`/`nullptr` nudi senza tipo di destinazione e i gruppi `auto` eterogenei (`auto a = 1, b = 2.0;`) vengono rifiutati. Una volta dedotto, la variabile rimane tipizzata staticamente.

### `decltype(expr)` e `decltype(auto)`

- **`decltype(expr)`** produce il tipo statico di `expr` **senza valutare `expr`** (gli effetti collaterali come `++x` o le chiamate di funzione non vengono eseguiti). Per un semplice identificatore o nome di campo `x`, `decltype(x)` produce il tipo dichiarato; per un'espressione lvalue tra parentesi `(x)`, `decltype((x))` produce un tipo riferimento (`T&` o `const T&`).
- **`decltype(auto)`** deduce il tipo esatto del proprio inizializzatore usando le regole di `decltype` (preservando riferimenti e qualificatori), a differenza di `auto` ordinario che rimuove riferimenti e `const` di livello superiore. Le parentesi di inizializzazione diretta (`decltype(auto) v(a);`) sono delimitatori di dichiarazione, non parentesi di espressione, quindi `v` deduce una copia per valore mentre `decltype(auto) r = (a);` deduce `int&`:

```VeroScript
int main()
{
	int a = 1;
	auto copy = a;
	decltype(auto) exact_val(a);
	decltype(auto) exact_ref = (a);
	exact_ref = 4;
	assert(copy == 1 && exact_val == 1 && a == 4);
	return 0;
}
```

### Structured binding locali

Gli structured binding a singolo livello scompongono `pair<A, B>`, array a dimensione fissa e struct aggregate idonee in variabili locali (`auto [a, b] = ...;` per copie per valore, `auto& [c, d] = ...;` o `const auto& [c, d] = ...;` per riferimenti):

```VeroScript
int main()
{
	auto p = pair(1, 2);
	auto [x, y] = p;
	x = 10;
	assert(p.first == 1 && x == 10 && y == 2);

	auto& [rx, ry] = p;
	rx = 7;
	assert(p.first == 7 && ry == 2);
	return 0;
}
```

L'espressione sorgente viene valutata una sola volta. La destrutturazione annidata multilivello (come `auto [a, [b, c]] = ...;`) e i contenitori a lunghezza dinamica (`array<T>`) non sono supportati.

## Assegnazione definita, `const` a due livelli e `null`

- **Assegnazione definita**: le variabili locali mutabili con tipo esplicito possono essere dichiarate senza inizializzatore e assegnate prima della prima lettura. L'analisi completa del grafo del flusso di controllo (CFG) rifiuta le letture lungo qualsiasi percorso in cui la variabile non è sicuramente assegnata — inclusi rami, cicli che potrebbero eseguirsi zero volte, archi di lancio eccezioni da operatori sovraccaricati, ordine dei gestori `catch` tipizzati, blocchi `try`/`finally` annidati e catene di `goto` all'indietro. La prima assegnazione completa a una struct locale differita viene trattata come costruzione, mentre le assegnazioni successive invocano gli operatori di assegnazione. Vedi [examples/definite_assignment.vs](../../../../Scripts/examples/definite_assignment.vs).
- **`const` a due livelli (handle diretti vs tipi wrapper)**:
  - Per **handle diretti di classe o interfaccia** (`class C`, `interface I`): `const C` rende immutabile l'oggetto destinazione consentendo al contempo di riassegnare lo slot dell'handle; `C const` rende lo slot dell'handle non riassegnabile mentre l'oggetto destinazione rimane mutabile; `const C const` rende immutabili entrambi.
  - Per **tipi valore wrapper** (`shared<T>`, `handle<T>`, `weak<T>`, `optional<T>`): il `const` esterno qualifica lo slot del wrapper stesso, mentre il `const` interno qualifica il payload. Ad esempio, `const shared<C>` impedisce di riassegnare lo slot del wrapper (il payload `C` resta mutabile), `shared<const C>` impedisce di mutare la destinazione attraverso quel wrapper (lo slot del wrapper può comunque essere riassegnato) e `const shared<const C>` impedisce entrambe le cose.
  - `readonly<T>` è stato rimosso a favore di `const` a due livelli; il nome resta riservato esclusivamente per segnalare una diagnostica di migrazione.

```VeroScript
// Bare class handle:
const Node view = Node();   // target read-only; slot can be rebound
Node const fixed = Node();  // slot fixed; target mutable
const Node const locked = Node(); // both fixed and read-only

// Wrapper value type:
const shared<Node> fixed_wrapper = shared<Node>(Node()); // wrapper slot fixed; target mutable
shared<const Node> readonly_payload = shared<const Node>(Node()); // target read-only; slot rebindable
```

- **`null` riservato**: `null` è un letterale handle nullo riservato equivalente a `nullptr` e non può più essere usato come identificatore.

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/language-basics/variables.md) · [de-DE](../../de-DE/language-basics/variables.md) · [es-ES](../../es-ES/language-basics/variables.md) · [fr-FR](../../fr-FR/language-basics/variables.md) · [it-IT](variables.md) · [ja-JP](../../ja-JP/language-basics/variables.md) · [ko-KR](../../ko-KR/language-basics/variables.md) · [pt-BR](../../pt-BR/language-basics/variables.md) · [ru-RU](../../ru-RU/language-basics/variables.md) · [zh-CN](../../zh-CN/language-basics/variables.md) · [zh-TW](../../zh-TW/language-basics/variables.md)
