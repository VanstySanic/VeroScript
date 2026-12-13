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

## Variabili `auto`

`auto` deduce il tipo dall'inizializzatore:

```VeroScript
auto answer = 42;
auto text = "hello";
```

Una variabile `auto` deve essere inizializzata. Una volta dedotto, il tipo resta statico e alla variabile non può essere assegnato un tipo diverso in seguito.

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
