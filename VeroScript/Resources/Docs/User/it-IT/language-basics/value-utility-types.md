# Tipi di utilità per valori

VeroScript fornisce un piccolo gruppo di tipi generici offerti dal compilatore per valori che possono essere assenti, osservazioni non proprietarie di oggetti classe, payload di struct condivisi e voci di mappa. Sono disponibili senza bisogno di importazione. Le grafie `std::` descritte in [Il namespace `std`](standard-namespace.md) sono alias di compatibilità per gli stessi tipi.

## `optional<T>`

`optional<T>` è un tipo valore che memorizza nessun valore oppure un solo valore di tipo `T`. Il suo stato è esplicito; un `optional` costruito con il costruttore predefinito è vuoto.

### Costruzione e metodi

| Forma | Significato |
| --- | --- |
| `optional<T>()` | Costruisce un `optional` vuoto. |
| `optional<T>(value)` | Costruisce un `optional` valorizzato contenente `value`. |
| `has_value() const` | Restituisce se è presente un valore. |
| `get() const` | Restituisce il valore memorizzato. Chiamarlo quando è vuoto fallisce tramite `assert`. |
| `value_or(fallback) const` | Restituisce il valore memorizzato oppure `fallback` se vuoto. |
| `reset()` | Rende vuoto l'`optional`. |

```VeroScript
optional<int> score = optional<int>();
print(score.has_value());
print(score.value_or(0));

score = optional<int>(95);
if (score.has_value())
{
	print(score.get());
}

score.reset();
```

Un `optional` replica la semantica di valore di `T`. Per un payload di tipo struct, copiare un `optional` valorizzato copia la struct. Per un payload di tipo classe, copia l'handle della classe e quindi preserva l'identità condivisa. `reset()` rilascia inoltre l'eventuale handle di classe memorizzato.

`try_cast<T>` restituisce `optional<T>` per una conversione che può fallire. Verifica `has_value()` prima di chiamare `get()`; vedi [Conversioni di tipo](../language-reference/type-conversions.md).

## `weak<T>`

`weak<T>` è un'osservazione non proprietaria di un oggetto classe. `T` deve essere una classe di script, un'interfaccia o un tipo classe host supportato; i tipi primitivi e le struct non sono destinazioni valide. Un valore debole non mantiene in vita la propria destinazione.

### Metodi dei riferimenti deboli

| Forma | Significato |
| --- | --- |
| `weak<T>()` | Costruisce un riferimento debole vuoto. |
| `weak<T>(target)` | Osserva l'handle di classe in `target`. |
| `lock() const` | Restituisce un handle forte `T` se la destinazione è attiva, oppure un handle nullo altrimenti. |
| `expired() const` | Restituisce se la destinazione non può più essere bloccata. |
| `reset()` | Azzeramento di questo riferimento debole. |

```VeroScript
class Session
{
public:
	int id = 0;
};

Session owner = Session();
weak<Session> observer = weak<Session>(owner);

Session locked = observer.lock();
if (locked != nullptr)
{
	print(locked.id);
}
```

Copiare un valore `weak` crea un'altra osservazione debole della stessa destinazione. Chiamare `reset()` su una copia non azzera le altre. Una volta scomparsi tutti gli handle forti della classe, `expired()` diventa `true` e `lock()` restituisce un handle nullo. Controlla sempre il risultato prima di accedere ai membri.

## `shared<T>` / `handle<T>`

`handle<T>` è una classe generica fornita dal compilatore con un parametro di tipo e un campo pubblico chiamato `value`. È utile quando un valore struct deve essere collocato dietro un'identità di classe condivisa. Il costruttore predefinito crea l'handle e costruisce con il costruttore predefinito `value` per un tipo valore; per una classe `T`, il payload segue la semantica degli handle di classe e assume per default un handle nullo. `handle<T>(value)` copia il payload in un nuovo oggetto condiviso.

`shared<T>` è la grafia consigliata per `handle<T>`; entrambi i nomi denotano esattamente lo stesso tipo, anche all'interno di contenitori, funzioni generiche e `weak<T>`. `std::shared<T>` e `std::handle<T>` utilizzano la stessa identità. `shared<T>()` esplicito costruisce un wrapper non nullo; assegnare `nullptr` azzera un handle. Per un payload struct, la costruzione copia il valore nel wrapper, mentre copiare un handle condiviso preserva l'identità. `weak<shared<T>>` osserva il wrapper; `lock()` restituisce un handle forte allo stesso oggetto oppure `nullptr` dopo la scadenza. Controlla il risultato di `lock()` prima di accedere a `.value`. La grafia `shared` è un alias di tipo incorporato riservato, non una parola chiave sintattica. Come per le regole esistenti sui tipi generici incorporati "soft", una `handle<T>` dichiarata dall'utente con la stessa arità fornisce il tipo dietro entrambe le grafie.

Con un argomento payload, `auto h = shared(value)` deduce `T`; una chiamata senza argomenti richiede un tipo di destinazione esplicito o argomenti di tipo espliciti.

L'emissione di codice sorgente presenta limiti di backend: l'emissione C++ supporta wrapper condivisi e riferimenti deboli. L'emissione C# supporta i wrapper condivisi, ma la costruzione di payload struct o generici aperti richiede un valore esplicito, come `shared<Point>(Point())`, e `weak<T>` non è attualmente supportato. L'emissione sorgente Python standalone non supporta wrapper condivisi né riferimenti deboli; il binding runtime Python supporta entrambi tramite il core. Gli esempi completi sul ciclo di vita vengono eseguiti sui backend VM, Mixed e JIT.

### Costruzione e condivisione

```VeroScript
struct Point
{
	int x = 0;
	int y = 0;
};

void bump_x(handle<Point> point)
{
	point.value.x += 1;
}

shared<Point> first = shared<Point>(Point());
handle<Point> second = first;
first.value.x = 10;
bump_x(second);
print(first.value.x);
```

Assegnare `first` a `second` copia l'handle della classe, quindi entrambe le variabili osservano e mutano lo stesso `value`. Assegnare `nullptr` azzera l'handle. Per una struct `T`, costruire `handle<T>(source)` crea una nuova copia del payload; modifiche successive a `source` non alterano quel payload copiato.

`handle<T>` è un wrapper condiviso, non un sostituto generico di una classe. Convertire `h.value` da una struct a un'interfaccia esegue il boxing di una copia per valore. Se un'interfaccia deve esporre un'identità mutabile condivisa, usa una classe che implementa l'interfaccia.

L'esempio eseguibile completo è [examples/handle_struct.vs](../../../../Scripts/examples/handle_struct.vs).

## `pair<T, U>`

`pair<T, U>` è una struct generica fornita dal compilatore con due campi pubblici:

| Campo | Tipo |
| --- | --- |
| `first` | `T` |
| `second` | `U` |

Le API delle mappe usano `pair` per rappresentare una voce chiave/valore. `m.entries()` restituisce un array di snapshot per valore `pair<K, V>`:

```VeroScript
map<string, int> scores = map<string, int>();
scores["alice"] = 95;

for (pair<string, int> entry : scores.entries())
{
	print("{} -> {}", entry.first, entry.second);
}
```

Iterare sulla mappa stessa può esporre una vista scrivibile della voce. `pair<K, V>&` scrive direttamente nella mappa, mentre `pair<K, V>` è una copia:

```VeroScript
for (pair<string, int>& entry : scores)
{
	entry.second += 1;
}

for (auto& [key, value] : scores)
{
	value += 1;
}
```

Non trattare un `pair` restituito da `entries()` come un riferimento alla voce originale della mappa. Per le regole complete sull'iterazione su intervalli, vedi [Riferimenti](references.md) e [Contenitori](containers.md). L'esempio eseguibile di mappatura è [examples/pair_map.vs](../../../../Scripts/examples/pair_map.vs).

## Nomi e compatibilità

`optional`, `weak`, `shared` e i tipi di informazioni di riflessione sono nomi di tipi incorporati riservati in modo rigido; uno script non può ridichiararli. Anche `readonly` rimane riservato esclusivamente per emettere una diagnostica di migrazione dopo la rimozione di `readonly<T>`.

`pair<T, U>` e `handle<T>` sono tipi generici incorporati "soft". Il compilatore fornisce `pair` con due parametri di tipo e `handle` con un parametro di tipo solo quando non è presente una dichiarazione utente con lo stesso nome e la stessa arità generica. Un `pair` o un `handle` non generico, oppure una dichiarazione con un'altra arità, può coesistere con la corrispondente forma generica incorporata soft.

Gli alias del namespace standard sono `std::optional`, `std::weak`, `std::shared`, `std::handle` e `std::pair`. Questi alias non creano tipi distinti.

## Riferimenti correlati

- [Tipi di dato](data-types.md): tipi incorporati, contenitori e wrapper di sola lettura.
- [Generics](generics.md): tipi generici definiti dall'utente e tipi incorporati soft.
- [Conversioni di tipo](../language-reference/type-conversions.md): `cast`, `try_cast`, `const_cast` e risultati delle conversioni.
- [Contenitori](containers.md): operazioni sulle mappe e iterazione su intervalli.

Per gli oggetti di script, la distruzione avvia la fine del ciclo di vita dei riferimenti deboli: `lock()` restituisce `null` ed `expired()` restituisce `true` durante o dopo la distruzione. Far sfuggire `this` da un distruttore non riporta in vita l'oggetto; gli accessi successivi a campi e metodi vengono rifiutati. I riferimenti deboli a oggetti host mantengono il contratto di ciclo di vita dell'host.

## Regole di proprietà e `const`

- `shared<T>` e `handle<T>` richiedono una costruzione esplicita (`shared<T>(value)` / `handle<T>(...)`).
- `get()` restituisce un riferimento reale al valore struct incapsulato, e `handle<T>` / `shared<T>` inoltrano le chiamate ai metodi direttamente alla struct incapsulata.
- Il `const` esterno su un valore wrapper (`const shared<C>`, `const optional<T>`, `const weak<T>`) blocca lo slot del wrapper stesso (impedendo la riassegnazione o `reset()`), mentre il `const` interno (`shared<const C>`, `weak<const C>`) rende il payload di destinazione di sola lettura attraverso quel wrapper.
- `weak<C>` si amplia a `weak<const C>`, e `reset()` non è consentito sugli slot `const optional<T>` e `const weak<T>`.
- `readonly<T>` è stato rimosso; usa `const` a due livelli (`const C`, `C const`, `const C const`, `shared<const C>`, `weak<const C>`).

<!-- docs-navigation -->

---

[Documentazione utente](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../../en-US/language-basics/value-utility-types.md) · [de-DE](../../de-DE/language-basics/value-utility-types.md) · [es-ES](../../es-ES/language-basics/value-utility-types.md) · [fr-FR](../../fr-FR/language-basics/value-utility-types.md) · [it-IT](value-utility-types.md) · [ja-JP](../../ja-JP/language-basics/value-utility-types.md) · [ko-KR](../../ko-KR/language-basics/value-utility-types.md) · [pt-BR](../../pt-BR/language-basics/value-utility-types.md) · [ru-RU](../../ru-RU/language-basics/value-utility-types.md) · [zh-CN](../../zh-CN/language-basics/value-utility-types.md) · [zh-TW](../../zh-TW/language-basics/value-utility-types.md)
