# Container

Containertypen in VeroScript verwenden generische Argumente, um ihre Element- oder Schlüssel/Wert-Typen zu beschreiben. Abgesehen von nativen Arrays fester Größe werden Container im Allgemeinen über gemeinsam genutzte Handles dargestellt; das Zuweisen eines Containers an eine andere Variable kann dazu führen, dass beide Variablen auf dasselbe Containerobjekt verweisen.

## Gemeinsame Regeln

Containertypen verwenden spitze Klammern für Typargumente, unterstützen sowohl Kopierlisten- (`= {...}`) als auch direkte geschweifte Initialisierung (`array<int> values{1, 2, 3};`, strikt von links nach rechts ausgewertet), und `len` gibt die Anzahl ihrer Elemente oder Einträge zurück:

```VeroScript
array<int> values{1, 2, 3};
map<string, int> counts = map<string, int>();
auto item = pair(1, "x");

print(len(values));
print(len(counts));
print(item.first);
```

Eingebautes `pair<A, B>` unterstützt Zwei-Wert-Konstruktion und CTAD (`pair(1, "x")` / `pair{1, "x"}`) und lässt sich mit lokalen Structured Bindings (`auto [k, v] = item;`) sauber entpacken. Eingefügte Elemente müssen dem deklarierten Elementtyp entsprechen; falsche Index- oder Map-Schlüsseltypen (wie das Indizieren von `map<int, int>` mit `string` oder `int64`) werden zur Kompilierzeit abgelehnt. Werttypen wie Strukturen werden beim Einfügen kopiert; Klassen und andere Handle-Typen behalten ihre Handle-Semantik bei.

Die meisten Container unterstützen Bereichsiteration. Eine Wert-Schleifenvariable erhält eine Elementkopie; eine `T&`-Schleifenvariable kann das Element im Container ändern. Maps unterstützen zudem Wert-, Schlüssel- und Schlüssel/Wert-Eintragsiteration.

## `map` und `ordered_map`

`map<K, V>` ordnet Schlüsseln Werte zu und verwendet Indizierung, um auf einen Wert zuzugreifen:

```VeroScript
map<string, int> scores = map<string, int>();
scores["alice"] = 95;
scores["bob"] = 88;

print(scores["alice"]);
print(scores.has("bob"));
```

Häufige Operationen umfassen:

| Operation | Beschreibung |
| --- | --- |
| `m[key]` | Den Wert für einen Schlüssel lesen oder schreiben |
| `key in m` | Prüfen, ob ein Schlüssel vorhanden ist (Mitgliedschaftsoperator; funktioniert auch bei Sets) |
| `m.has(key)` | Prüfen, ob ein Schlüssel vorhanden ist |
| `m.remove(key)` | Einen Schlüssel entfernen und zurückgeben, ob er entfernt wurde |
| `m.keys()` | Die Schlüssel als `array<K>` zurückgeben |
| `m.values()` | Die Werte als `array<V>` zurückgeben |
| `m.entries()` | Die Schlüssel/Wert-Einträge als Array zurückgeben |
| `m.clear()` | Die Map leeren |
| `len(m)` | Die Anzahl der Schlüssel zurückgeben |

`map` ist ungeordnet; die von `keys()` zurückgegebene Reihenfolge ist nicht festgelegt. `ordered_map` bewahrt die Reihenfolge des ersten Einfügens unterschiedlicher Schlüssel. Das Aktualisieren eines vorhandenen Schlüssels verschiebt ihn nicht.

Eine Skriptklasse kann als Schlüssel in einer Map oder als Mitglied eines Sets verwendet werden, einschließlich geordneter und Multi-Varianten. Container halten diese Objekte stark und vergleichen ihre Identität. Zwei verschiedene Instanzen bleiben getrennt, selbst wenn ihre Felder übereinstimmen. Eine Null-Skriptreferenz besitzt keine Schlüsselidentität.

## Schlüssel-Eignung, Standard-Concepts und Skript-Strukturschlüssel

Alle sieben assoziativen Container (`map`, `ordered_map`, `multimap`, `ordered_multimap`, `set`, `multiset`, `ordered_multiset`) teilen sich eine einheitliche Prüfung der Schlüssel-Eignung. Mit `using` oder `typedef` deklarierte Typaliase (zum Beispiel `using Index = int;`) werden sowohl in direkten Deklarationen (`map<Index, int>`, `set<Index>`) als auch in generischen Instanziierungen transparent aufgelöst.

### Unterstützte Schlüsselkategorien

| Schlüsselart | Gleichheits- und Speicherregel |
| --- | --- |
| Eingebaute Skalare und Zeichenketten | `char`, `int`, `unsigned int`, `int64`, `uint64`, `string`, `wstring` (und ihre Aliase) werden nach Wert verglichen. |
| Aufzählungen | Bereichsgebundene Aufzählungen und geeignete Host-Aufzählungen bewahren ihre Aufzählungstyp-Identität und werden nach Wert verglichen. |
| Skriptklassen, Host-Klassen, `shared<T>` / `handle<T>` | Stark gehalten und nach **Instanz- oder Wrapper-Identität** verglichen, unabhängig von Feldern und benutzerdefinierten `operator==` oder `hash()`. Null- oder ungültige Handles werden abgelehnt. |
| Host-Strukturen | Als Kopie gespeichert, wenn der Host Clone-, Equals- und Hash-Callbacks für den Typ registriert. |
| Skript-Strukturen | Als **unabhängige Wert-Momentaufnahmen** gespeichert und nach Wert verglichen, wenn die Struktur den unten stehenden v1-Wertschlüssel-Vertrag erfüllt. |
| Abgelehnte Typen | `bool`, `float`, `double`, `variant`, Schnittstellen, `weak<T>` und dynamische Container können keine Schlüssel sein. |

### `std::Equatable<T>`, `std::Hashable<K>`, `std::hash` und `std::key_equal`

Der Namensraum `std` stellt zwei unabhängige Ein-Parameter-Concepts und zwei Schlüsselprotokoll-Funktionen bereit:

- `std::Equatable<T>`: erfüllt, wenn `requires(const T a, const T b) { { a == b } -> bool; }` gilt.
- `std::Hashable<K>`: erfüllt, wenn `K` ein vollständiges Container-Schlüsselprotokoll besitzt. Eine Klasse mit gelöschtem `operator==` erfüllt weiterhin `std::Hashable<K>` (per Identität), scheitert aber an `std::Equatable<K>`; eine Struktur, die nur `operator==` besitzt, erfüllt `std::Equatable<T>`, aber nicht `std::Hashable<T>`.
- `std::hash(k) -> uint64` und `std::key_equal(a, b) -> bool`: rufen exakt dasselbe Schlüsselprotokoll auf, das auch assoziative Container verwenden (mit automatischem schreibgeschütztem Ausleihen; explizites `std::hash<K>(k)` / `std::key_equal<K>(a, b)` wird ebenfalls unterstützt).

### Wertschlüssel für Skript-Strukturen (v1-Vertrag)

Um eine Skript-`struct K` als Map-Schlüssel oder Set-Element zu verwenden:

1. **Erforderliche Methoden**: `K` muss ein öffentliches, nicht gelöschtes, nicht-generisches `bool operator==(const K& other) const` (das `= default` sein darf) und `uint64 hash() const` deklarieren. Implizite memberweise Gleichheit allein reicht nicht aus.
2. **Kopierbare Wertfelder**: `K` muss memberweise kopierbar sein (impliziter oder `= default`-Kopierkonstruktor; eigene normale Konstruktoren sind zulässig und ein Standardkonstruktor ist nicht erforderlich). Instanzfelder und Basisfelder dürfen Ganzzahlen, `char`, `bool`, `string`, Aufzählungen oder verschachtelte kopierbare Skript-Strukturen sein. Referenzfelder, `mutable`-Felder, Gleitkommafelder (`float`/`double`), Klassen-Handles, Wrapper, Container sowie benutzerdefinierte Kopierkonstruktoren oder Destruktoren werden für Strukturschlüssel in v1 abgelehnt.
3. **Hash-Konsistenzpflicht**: `operator==` muss reflexiv, symmetrisch und transitiv sein, und `std::key_equal(a, b)` muss `std::hash(a) == std::hash(b)` implizieren. Beide Methoden müssen stabil und frei von beobachtbaren Nebeneffekten sein. Hash-Werte sind nicht garantiert stabil über Prozesse, Architekturen oder Versionen hinweg.
4. **Momentaufnahme, Mutation und Wiedereintritt**: Das Einfügen eines Strukturschlüssels speichert eine unabhängige Momentaufnahme; das Ändern der Variable des Aufrufers oder einer von `keys()` / `entries()` zurückgegebenen Kopie verändert gespeicherte Schlüssel nicht. Direkte Map-Eintragsiteration (`pair<K, V>&`) verbietet das Ändern von `.first`. Der Wiedereintritt in denselben Container während der Ausführung von `hash()` oder `operator==` seines Schlüssels wird abgelehnt, und Ausnahmen lassen den Containerzustand unverändert.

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

## `multimap` und `ordered_multimap`

`multimap<K, V>` erlaubt es, einem Schlüssel mehrere Werte zuzuordnen. Verwenden Sie `add`, um einen Wert anzuhängen; Indizierung gibt das dem Schlüssel zugeordnete `array<V>` zurück:

```VeroScript
multimap<string, int> grouped = multimap<string, int>();
grouped.add("alpha", 1).add("alpha", 2);

print(grouped["alpha"][0]);
print(len(grouped["alpha"]));
```

`remove(key)` entfernt alle unter diesem Schlüssel gespeicherten Werte. `ordered_multimap` bewahrt zusätzlich die Reihenfolge des ersten Einfügens unterschiedlicher Schlüssel.

## `set` und `multiset`

`set<T>` speichert eindeutige Elemente. Das Hinzufügen eines bereits vorhandenen Elements erzeugt kein zweites Element:

```VeroScript
set<string> names = set<string>();
names.add("alice");
names.add("alice");
print(names.has("alice"));
```

`remove(value)` entfernt ein Element, und `clear()` leert das Set. `multiset<T>` erlaubt wiederholte Werte und stellt `count(value)` bereit:

```VeroScript
multiset<int> numbers = {2, 1, 2, 3, 2};
print(numbers.count(2));
numbers.remove(2);
```

Bei einem `multiset` entfernt `remove(value)` genau ein Vorkommen. `ordered_multiset` bewahrt die Reihenfolge des ersten Einfügens unterschiedlicher Werte.

## Queues, Stacks, Priority Queues und Deques

| Typ | Semantik | Häufige Operationen |
| --- | --- | --- |
| `queue<T>` | First in, first out (FIFO) | `push`, `pop`, `front` |
| `stack<T>` | Last in, first out (LIFO) | `push`, `pop`, `top` |
| `priority_queue<T>` | Entfernt nach Priorität; die aktuelle Implementierung liefert das Maximum zuerst | `push`, `pop`, `top` |
| `deque<T>` | Einfügen und Entfernen an beiden Enden sowie Ganzzahl-Indizierung | `push_front`, `push_back`, `pop_front`, `pop_back` |

Beispielsweise fügt `queue<T>` hinten hinzu und entfernt vorne, während `stack<T>` oben hinzufügt und entfernt. Verwenden Sie `len`, um die aktuelle Anzahl der Elemente abzufragen.

## Map-Iteration

Über eine Map kann nach Wert oder nach Schlüssel/Wert-Eintrag iteriert werden:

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

Sie können auch über `scores.keys()` iterieren und mit `scores[key]` auf jeden Wert zugreifen. Die Reihenfolge einer ungeordneten Map darf nicht als Programmlogik verwendet werden.

### Momentaufnahmen und Eintragsansichten

`m.entries()` gibt ein `array<pair<K, V>>` aus Wert-Momentaufnahmen zurück. Ein `pair<K, V>&`, das durch direktes Iterieren über `m` gewonnen wird, ist eine beschreibbare Ansicht auf den Map-Eintrag. Verwenden Sie eine Referenz auf ein Element von `m.entries()` nicht so, als wäre sie eine Referenz in die Map; ändern Sie die Map über direkte Eintragsiteration oder `m[key]`.

## `channel`

`channel<T>` ist ein gemeinsam genutztes Handle zur Kommunikation zwischen nebenläufigen Aufgaben. Die Standardbibliothek `concurrent.vs` stellt die Funktionen `channel_send`, `channel_recv` und `channel_close` bereit:

```VeroScript
import "concurrent.vs";

channel<int> values = channel<int>();
std::concurrent::channel_send(values, 42);
int result = std::concurrent::channel_recv(values);
std::concurrent::channel_close(values);
```

Channels werden normalerweise zusammen mit `spawn`, `join` und Aufgabenfunktionen verwendet. Blockierungsverhalten, übertragbare Typen und Aufgabenlebensdauern sind in der Laufzeitreferenz für Nebenläufigkeit statt in der allgemeinen Container-Referenz dokumentiert.

Containerlängen und Elementanzahlen, einschließlich `multiset.count(value)`, geben nicht-negative `int64`-Werte zurück. Deque-Indizes verwenden `int64`, während Map-Schlüssel ihren deklarierten Schlüsseltyp behalten. Siehe [Eingebaute Funktionen](../standard-library/builtins.md) für Längenkonvertierungs- und Bereichsregeln sowie [Nebenläufigkeit](../standard-library/concurrent.md) für Channel-Anzahlen und -Kapazitäten.

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/language-basics/containers.md) · [de-DE](containers.md) · [es-ES](../../es-ES/language-basics/containers.md) · [fr-FR](../../fr-FR/language-basics/containers.md) · [it-IT](../../it-IT/language-basics/containers.md) · [ja-JP](../../ja-JP/language-basics/containers.md) · [ko-KR](../../ko-KR/language-basics/containers.md) · [pt-BR](../../pt-BR/language-basics/containers.md) · [ru-RU](../../ru-RU/language-basics/containers.md) · [zh-CN](../../zh-CN/language-basics/containers.md) · [zh-TW](../../zh-TW/language-basics/containers.md)
