# Contenitori

I tipi contenitore di VeroScript utilizzano argomenti generici per descrivere i tipi degli elementi o delle coppie chiave/valore. Ad eccezione degli array nativi a dimensione fissa, i contenitori sono generalmente rappresentati da handle condivisi; assegnare un contenitore a un'altra variabile può far sì che entrambe facciano riferimento allo stesso oggetto contenitore.

## Regole comuni

I tipi contenitore usano parentesi angolari per gli argomenti di tipo, supportano sia l'inizializzazione copy-list (`= {...}`) sia quella diretta con parentesi graffe (`array<int> values{1, 2, 3};`, valutata rigorosamente da sinistra a destra), e `len` restituisce il numero di elementi o voci:

```VeroScript
array<int> values{1, 2, 3};
map<string, int> counts = map<string, int>();
auto item = pair(1, "x");

print(len(values));
print(len(counts));
print(item.first);
```

Il tipo integrato `pair<A, B>` supporta la costruzione a due valori e la CTAD (`pair(1, "x")` / `pair{1, "x"}`), e si scompone in modo pulito con gli structured binding locali (`auto [k, v] = item;`). Gli elementi inseriti devono corrispondere al tipo di elemento dichiarato; tipi di indice o chiave di mappa errati (come indicizzare `map<int, int>` con `string` o `int64`) vengono rifiutati in fase di compilazione. I tipi valore come le struct vengono copiati all'inserimento; le classi e gli altri tipi handle mantengono la propria semantica di handle.

La maggior parte dei contenitori supporta l'iterazione su intervalli. Una variabile di ciclo per valore riceve una copia dell'elemento; una variabile di ciclo `T&` può modificare l'elemento nel contenitore. Le mappe supportano inoltre l'iterazione per valore, per chiave e per voce chiave/valore.

## `map` e `ordered_map`

`map<K, V>` associa chiavi a valori e utilizza l'indicizzazione per accedere a un valore:

```VeroScript
map<string, int> scores = map<string, int>();
scores["alice"] = 95;
scores["bob"] = 88;

print(scores["alice"]);
print(scores.has("bob"));
```

Le operazioni comuni includono:

| Operazione | Descrizione |
| --- | --- |
| `m[key]` | Legge o scrive il valore per una chiave |
| `key in m` | Verifica se una chiave esiste (operatore di appartenenza; funziona anche sui set) |
| `m.has(key)` | Verifica se una chiave esiste |
| `m.remove(key)` | Rimuove una chiave e restituisce se è stata rimossa |
| `m.keys()` | Restituisce le chiavi come `array<K>` |
| `m.values()` | Restituisce i valori come `array<V>` |
| `m.entries()` | Restituisce le voci chiave/valore come array |
| `m.clear()` | Svuota la mappa |
| `len(m)` | Restituisce il numero di chiavi |

`map` non è ordinata; l'ordine restituito da `keys()` non è specificato. `ordered_map` preserva l'ordine di primo inserimento delle chiavi distinte. Aggiornare una chiave esistente non la sposta.

Una classe di script può essere usata come chiave in una mappa o come membro di un set, incluse le varianti ordinate e multi. I contenitori trattengono questi oggetti con riferimenti forti e ne confrontano l'identità. Due istanze distinte restano separate anche quando i loro campi coincidono. Un riferimento di script nullo non possiede identità di chiave.

## Idoneità delle chiavi, concept standard e chiavi struct di script

Tutti e sette i contenitori associativi (`map`, `ordered_map`, `multimap`, `ordered_multimap`, `set`, `multiset`, `ordered_multiset`) condividono un unico controllo unificato di idoneità delle chiavi. Gli alias di tipo dichiarati con `using` o `typedef` (ad esempio `using Index = int;`) si risolvono in modo trasparente sia nelle dichiarazioni dirette (`map<Index, int>`, `set<Index>`) sia nelle istanziazioni generiche.

### Categorie di chiavi supportate

| Tipo di chiave | Regola di uguaglianza e archiviazione |
| --- | --- |
| Scalari e stringhe incorporati | `char`, `int`, `unsigned int`, `int64`, `uint64`, `string`, `wstring` (e relativi alias) confrontano per valore. |
| Enum | Gli enum con scope e gli enum host idonei preservano l'identità del tipo enum e confrontano per valore. |
| Classi di script, classi host, `shared<T>` / `handle<T>` | Trattenuti con riferimento forte e confrontati per **identità di istanza o di wrapper**, ignorando i campi ed eventuali `operator==` o `hash()` definiti dall'utente. Gli handle nulli o non validi vengono rifiutati. |
| Struct host | Memorizzate per copia quando l'host registra callback di clone, uguaglianza e hash per il tipo. |
| Struct di script | Memorizzate come **snapshot per valore indipendenti** e confrontate per valore quando la struct soddisfa il contratto v1 per le chiavi valore descritto sotto. |
| Tipi rifiutati | `bool`, `float`, `double`, `variant`, interfacce, `weak<T>` e contenitori dinamici non possono essere chiavi. |

### `std::Equatable<T>`, `std::Hashable<K>`, `std::hash` e `std::key_equal`

Il namespace `std` fornisce due concept indipendenti a singolo parametro e due funzioni del protocollo delle chiavi:

- `std::Equatable<T>`: soddisfatto quando vale `requires(const T a, const T b) { { a == b } -> bool; }`.
- `std::Hashable<K>`: soddisfatto quando `K` dispone di un protocollo completo per chiavi di contenitore. Una classe con `operator==` eliminato soddisfa comunque `std::Hashable<K>` (per identità) pur fallendo `std::Equatable<K>`; una struct con solo `operator==` soddisfa `std::Equatable<T>` ma non `std::Hashable<T>`.
- `std::hash(k) -> uint64` e `std::key_equal(a, b) -> bool`: invocano l'esatto protocollo delle chiavi utilizzato dai contenitori associativi (con prestito automatico di sola lettura; sono supportate anche le forme esplicite `std::hash<K>(k)` / `std::key_equal<K>(a, b)`).

### Chiavi valore struct di script (contratto v1)

Per utilizzare una `struct K` di script come chiave di mappa o elemento di set:

1. **Metodi richiesti**: `K` deve dichiarare un `bool operator==(const K& other) const` pubblico, non eliminato e non template (che può essere `= default`) e `uint64 hash() const`. L'uguaglianza implicita membro per membro da sola non è sufficiente.
2. **Campi valore copiabili**: `K` deve essere copiabile membro per membro (costruttore di copia implicito o `= default`; sono consentiti costruttori normali personalizzati e non è richiesto un costruttore predefinito). I campi di istanza e i campi base possono essere interi, `char`, `bool`, `string`, enum o struct di script copiabili annidate. Campi riferimento, campi `mutable`, campi in virgola mobile (`float`/`double`), handle di classe, wrapper, contenitori e costruttori di copia o distruttori definiti dall'utente sono rifiutati per le chiavi struct nella v1.
3. **Obbligo di coerenza dell'hash**: `operator==` deve essere riflessivo, simmetrico e transitivo, e `std::key_equal(a, b)` deve implicare `std::hash(a) == std::hash(b)`. Entrambi i metodi devono essere stabili e privi di effetti collaterali osservabili. I valori hash non sono garantiti stabili tra processi, architetture o versioni diverse.
4. **Snapshot, mutazione e rientranza**: l'inserimento di una chiave struct memorizza uno snapshot indipendente; mutare la variabile del chiamante o una copia restituita da `keys()` / `entries()` non altera le chiavi memorizzate. L'iterazione diretta sulle voci della mappa (`pair<K, V>&`) vieta di mutare `.first`. Rientrare nello stesso contenitore mentre `hash()` o `operator==` della sua chiave è in esecuzione viene rifiutato, e le eccezioni lasciano invariato lo stato del contenitore.

```VeroScript
struct Key
{
	int id = 0;

	Key(int n)
	{
		id = n;
	}

	bool operator==(const Key& other) const = default;

	uint64 hash() const
	{
		return cast<uint64>(id & 1); // intentional hash collision for 1 and 3
	}
};

template<std::Hashable K>
bool containsKey(std::map<K, int> m, K k)
{
	return k in m;
}

int main()
{
	Key a = Key(1);
	Key b = Key(1);
	Key c = Key(3);
	print(std::hash(a) == std::hash(c)); // true (collision)
	print(std::key_equal(a, c));         // false

	std::map<Key, int> m = std::map<Key, int>();
	m[a] = 10;
	m[c] = 30;
	m[b] = 11;
	a.id = 9;
	print(len(m));              // 2
	print(m[b]);                // 11
	print(m[c]);                // 30
	print(containsKey(m, a));   // false
	return 0;
}
```

## `multimap` e `ordered_multimap`

`multimap<K, V>` consente a una chiave di avere più valori. Usa `add` per accodare un valore; l'indicizzazione restituisce l'`array<V>` associato alla chiave:

```VeroScript
multimap<string, int> grouped = multimap<string, int>();
grouped.add("alpha", 1).add("alpha", 2);

print(grouped["alpha"][0]);
print(len(grouped["alpha"]));
```

`remove(key)` rimuove tutti i valori memorizzati sotto quella chiave. `ordered_multimap` preserva inoltre l'ordine di primo inserimento delle chiavi distinte.

## `set` e `multiset`

`set<T>` memorizza elementi univoci. Aggiungere un elemento già esistente non crea un secondo elemento:

```VeroScript
set<string> names = set<string>();
names.add("alice");
names.add("alice");
print(names.has("alice"));
```

`remove(value)` rimuove un elemento e `clear()` svuota il set. `multiset<T>` consente valori ripetuti e fornisce `count(value)`:

```VeroScript
multiset<int> numbers = {2, 1, 2, 3, 2};
print(numbers.count(2));
numbers.remove(2);
```

Per un `multiset`, `remove(value)` rimuove una sola occorrenza. `ordered_multiset` preserva l'ordine di primo inserimento dei valori distinti.

## Code, stack, code di priorità e deque

| Tipo | Semantica | Operazioni comuni |
| --- | --- | --- |
| `queue<T>` | First in, first out | `push`, `pop`, `front` |
| `stack<T>` | Last in, first out | `push`, `pop`, `top` |
| `priority_queue<T>` | Rimuove per priorità; l'implementazione corrente restituisce prima il massimo | `push`, `pop`, `top` |
| `deque<T>` | Inserimento e rimozione a entrambe le estremità, più indicizzazione intera | `push_front`, `push_back`, `pop_front`, `pop_back` |

Ad esempio, `queue<T>` aggiunge in coda e rimuove in testa, mentre `stack<T>` aggiunge e rimuove in cima. Usa `len` per ottenere il numero corrente di elementi.

## Iterazione sulle mappe

Una mappa può essere iterata per valore o per voce chiave/valore:

```VeroScript
map<string, int> scores = map<string, int>();
scores["alice"] = 95;

for (int value : scores)
{
	print(value);
}

for (pair<string, int>& entry : scores)
{
	entry.second += 1;
}
```

Puoi anche iterare su `scores.keys()` e accedere a ciascun valore con `scores[key]`. L'ordine di una mappa non ordinata non deve essere usato come logica del programma.

### Snapshot e viste delle voci

`m.entries()` restituisce un `array<pair<K, V>>` di snapshot per valore. Un `pair<K, V>&` ottenuto iterando direttamente `m` è una vista scrivibile della voce della mappa. Non usare un riferimento a un elemento di `m.entries()` come se fosse un riferimento diretto nella mappa; modifica la mappa tramite iterazione diretta sulle voci oppure tramite `m[key]`.

## `channel`

`channel<T>` è un handle condiviso utilizzato per comunicare tra task concorrenti. La libreria standard `concurrent.vs` fornisce le funzioni `channel_send`, `channel_recv` e `channel_close`:

```VeroScript
import "concurrent.vs";

channel<int> values = channel<int>();
std::concurrent::channel_send(values, 42);
int result = std::concurrent::channel_recv(values);
std::concurrent::channel_close(values);
```

I canali vengono normalmente usati con `spawn`, `join` e le funzioni dei task. Il comportamento bloccante, i tipi trasferibili e il ciclo di vita dei task appartengono al riferimento del runtime di concorrenza anziché al riferimento generale dei contenitori.

Le lunghezze dei contenitori e i conteggi degli elementi, incluso `multiset.count(value)`, restituiscono un `int64` non negativo. Gli indici delle deque usano `int64`, mentre le chiavi delle mappe mantengono il proprio tipo chiave dichiarato. Vedi [Funzioni incorporate](../standard-library/builtins.md) per le regole di conversione delle lunghezze e degli intervalli, e [Concorrenza](../standard-library/concurrent.md) per conteggi e capacità dei canali.

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/language-basics/containers.md) · [de-DE](../../de-DE/language-basics/containers.md) · [es-ES](../../es-ES/language-basics/containers.md) · [fr-FR](../../fr-FR/language-basics/containers.md) · [it-IT](containers.md) · [ja-JP](../../ja-JP/language-basics/containers.md) · [ko-KR](../../ko-KR/language-basics/containers.md) · [pt-BR](../../pt-BR/language-basics/containers.md) · [ru-RU](../../ru-RU/language-basics/containers.md) · [zh-CN](../../zh-CN/language-basics/containers.md) · [zh-TW](../../zh-TW/language-basics/containers.md)
