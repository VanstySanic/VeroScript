# Werthilfstypen

VeroScript stellt eine kleine Gruppe vom Compiler bereitgestellter generischer Typen bereit – für potenziell fehlende Werte, nicht-besitzende Beobachtungen von Klassenobjekten, gemeinsam genutzte Struktur-Nutzlasten und Map-Einträge. Sie stehen ohne Import zur Verfügung. Die unter [Der Namensraum `std`](standard-namespace.md) beschriebenen `std::`-Schreibweisen sind Kompatibilitätsaliase für dieselben Typen.

## `optional<T>`

`optional<T>` ist ein Werttyp, der entweder keinen Wert oder genau einen Wert vom Typ `T` speichert. Sein Zustand ist explizit; ein standardkonstruiertes `optional` ist leer.

### Konstruktion und Methoden

| Form | Bedeutung |
| --- | --- |
| `optional<T>()` | Ein leeres `optional` konstruieren. |
| `optional<T>(value)` | Ein belegtes `optional` mit dem Inhalt `value` konstruieren. |
| `has_value() const` | Zurückgeben, ob ein Wert vorhanden ist. |
| `get() const` | Den gespeicherten Wert zurückgeben. Ein Aufruf im leeren Zustand schlägt über `assert` fehl. |
| `value_or(fallback) const` | Den gespeicherten Wert zurückgeben oder `fallback`, wenn leer. |
| `reset()` | Das `optional` leeren. |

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

Ein `optional` übernimmt die Wertsemantik von `T`. Bei einer Struktur-Nutzlast kopiert das Kopieren eines belegten `optional` die Struktur. Bei einer Klassen-Nutzlast wird das Klassen-Handle kopiert und damit die gemeinsame Identität bewahrt. `reset()` gibt zudem das gespeicherte Klassen-Handle frei, falls eines vorhanden ist.

`try_cast<T>` gibt `optional<T>` für eine fehlbare Konvertierung zurück. Prüfen Sie `has_value()`, bevor Sie `get()` aufrufen; siehe [Typkonvertierungen](../language-reference/type-conversions.md).

## `weak<T>`

`weak<T>` ist eine nicht-besitzende Beobachtung eines Klassenobjekts. `T` muss eine Skriptklasse, eine Schnittstelle oder ein unterstützter Host-Klassentyp sein; primitive Typen und Strukturen sind keine gültigen Ziele. Ein schwacher Wert hält sein Ziel nicht am Leben.

### Methoden schwacher Referenzen

| Form | Bedeutung |
| --- | --- |
| `weak<T>()` | Eine leere schwache Referenz konstruieren. |
| `weak<T>(target)` | Das Klassen-Handle in `target` beobachten. |
| `lock() const` | Ein starkes `T`-Handle zurückgeben, solange das Ziel lebt, oder andernfalls ein Null-Handle. |
| `expired() const` | Zurückgeben, ob das Ziel nicht mehr gesperrt werden kann. |
| `reset()` | Diese schwache Referenz leeren. |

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

Das Kopieren eines schwachen Werts erzeugt eine weitere schwache Beobachtung desselben Ziels. Das Zurücksetzen einer Kopie setzt die anderen nicht zurück. Sobald kein starkes Klassen-Handle mehr existiert, wird `expired()` wahr und `lock()` gibt ein Null-Handle zurück. Prüfen Sie das Ergebnis stets, bevor Sie auf Member zugreifen.

## `shared<T>` / `handle<T>`

`handle<T>` ist eine vom Compiler bereitgestellte generische Klasse mit einem Typparameter und einem öffentlichen Feld namens `value`. Sie ist nützlich, wenn ein Strukturwert hinter einer gemeinsamen Klassenidentität platziert werden muss. Der Standardkonstruktor erzeugt das Handle und standardkonstruiert `value` für einen Werttyp; bei einer Klasse `T` folgt die Nutzlast der Klassen-Handle-Semantik und beginnt als Null-Handle. `handle<T>(value)` kopiert die Nutzlast in ein neues gemeinsam genutztes Objekt.

`shared<T>` ist die empfohlene Schreibweise von `handle<T>`; beide Namen bezeichnen exakt denselben Typ, einschließlich innerhalb von Containern, generischen Funktionen und `weak<T>`. `std::shared<T>` und `std::handle<T>` verwenden dieselbe Identität. Explizites `shared<T>()` konstruiert einen Nicht-Null-Wrapper; das Zuweisen von `nullptr` leert ein Handle. Bei einer Struktur-Nutzlast kopiert die Konstruktion den Wert in den Wrapper, während das Kopieren eines gemeinsam genutzten Handles die Identität bewahrt. `weak<shared<T>>` beobachtet den Wrapper; `lock()` gibt ein starkes Handle auf dasselbe Objekt oder nach Ablauf `nullptr` zurück. Prüfen Sie das Ergebnis von `lock()`, bevor Sie auf `.value` zugreifen. Die Schreibweise `shared` ist ein reservierter eingebauter Typalias, kein Syntax-Schlüsselwort. Wie bei den bestehenden weichen Generic-Regeln liefert ein benutzerdeklariertes `handle<T>` mit passender Stelligkeit den Typ hinter beiden Schreibweisen.

Bei einem Nutzlastargument leitet `auto h = shared(value)` den Typ `T` ab; ein Aufruf ohne Argumente erfordert einen expliziten Zieltyp oder Typargumente.

Die Quellcode-Ausgabe unterliegt Backend-Grenzen: Die C++-Ausgabe unterstützt gemeinsam genutzte Wrapper und schwache Referenzen. Die C#-Ausgabe unterstützt gemeinsam genutzte Wrapper, aber die Konstruktion mit Struktur- oder offener generischer Nutzlast erfordert einen expliziten Wert wie `shared<Point>(Point())`, und `weak<T>` wird derzeit nicht unterstützt. Eigenständige Python-Quellcode-Ausgabe unterstützt weder gemeinsam genutzte Wrapper noch schwache Referenzen; das Python-Laufzeit-Binding unterstützt beides über den Core. Die vollständigen Lebensdauerbeispiele laufen auf den VM-, Mixed- und JIT-Backends.

### Konstruktion und gemeinsame Nutzung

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

Die Zuweisung von `first` an `second` kopiert das Klassen-Handle, sodass beide Variablen denselben `value` beobachten und ändern. Das Zuweisen von `nullptr` leert das Handle. Bei einer Struktur `T` erzeugt das Konstruieren von `handle<T>(source)` eine neue Kopie der Nutzlast; spätere Änderungen an `source` verändern diese kopierte Nutzlast nicht.

`handle<T>` ist ein gemeinsam genutzter Wrapper, kein allgemeiner Ersatz für eine Klasse. Die Konvertierung von `h.value` von einer Struktur in eine Schnittstelle verpackt eine Wertkopie. Wenn eine Schnittstelle gemeinsame veränderbare Identität bereitstellen muss, verwenden Sie eine Klasse, die die Schnittstelle implementiert.

Das vollständige ausführbare Beispiel ist [examples/handle_struct.vs](../../../../Scripts/examples/handle_struct.vs).

## `pair<T, U>`

`pair<T, U>` ist eine vom Compiler bereitgestellte generische Struktur mit zwei öffentlichen Feldern:

| Feld | Typ |
| --- | --- |
| `first` | `T` |
| `second` | `U` |

Map-APIs verwenden `pair`, um einen Schlüssel/Wert-Eintrag darzustellen. `m.entries()` gibt ein Array von Wert-Momentaufnahmen `pair<K, V>` zurück:

```VeroScript
map<string, int> scores = map<string, int>();
scores["alice"] = 95;

for (pair<string, int> entry : scores.entries())
{
	print("{} -> {}", entry.first, entry.second);
}
```

Das Iterieren über die Map selbst kann eine beschreibbare Eintragsansicht liefern. `pair<K, V>&` schreibt direkt in die Map zurück, während `pair<K, V>` eine Kopie ist:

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

Behandeln Sie ein von `entries()` zurückgegebenes `pair` nicht als Referenz auf den ursprünglichen Map-Eintrag. Die vollständigen Regeln zur Bereichsiteration finden Sie unter [Referenzen](references.md) und [Container](containers.md). Das ausführbare Map-Beispiel ist [examples/pair_map.vs](../../../../Scripts/examples/pair_map.vs).

## Benennung und Kompatibilität

`optional`, `weak`, `shared` und die Reflexions-Informationstypen sind hart reservierte eingebaute Typnamen; ein Skript kann sie nicht neu deklarieren. `readonly` bleibt ebenfalls ausschließlich reserviert, um nach der Entfernung von `readonly<T>` eine Migrationsdiagnose auszugeben.

`pair<T, U>` und `handle<T>` sind weiche generische Built-ins. Der Compiler stellt `pair` mit zwei Typparametern und `handle` mit einem Typparameter nur dann bereit, wenn keine Benutzerdeklaration mit demselben Namen und derselben generischen Stelligkeit vorhanden ist. Ein nicht-generisches `pair` oder `handle` oder eine Deklaration mit anderer Stelligkeit kann neben der entsprechenden weichen generischen Form koexistieren.

Die Standard-Namensraum-Aliase sind `std::optional`, `std::weak`, `std::shared`, `std::handle` und `std::pair`. Diese Aliase erzeugen keine eigenen Typen.

## Verwandte Referenzen

- [Datentypen](data-types.md): Eingebaute Typen, Container und schreibgeschützte Wrapper.
- [Generics](generics.md): Benutzerdefinierte generische Typen und weiche Built-ins.
- [Typkonvertierungen](../language-reference/type-conversions.md): `cast`, `try_cast`, `const_cast` und Konvertierungsergebnisse.
- [Container](containers.md): Map-Operationen und Bereichsiteration.

Bei Skriptobjekten leitet die Destruktion das Ende der Lebensdauer schwacher Referenzen ein: `lock()` gibt während oder nach der Destruktion `null` zurück und `expired()` gibt `true` zurück. Das Herausgeben von `this` aus einem Destruktor belebt das Objekt nicht wieder; nachfolgender Feld- und Methodenzugriff wird abgelehnt. Schwache Referenzen auf Host-Objekte behalten ihren Host-Lebensdauervertrag bei.

## Besitz- und `const`-Regeln

- `shared<T>` und `handle<T>` erfordern explizite Konstruktion (`shared<T>(value)` / `handle<T>(...)`).
- `get()` gibt eine echte Referenz auf den verpackten Strukturwert zurück, und `handle<T>` / `shared<T>` leiten Methodenaufrufe direkt an die verpackte Struktur weiter.
- Äußeres `const` auf einem Wrapper-Wert (`const shared<C>`, `const optional<T>`, `const weak<T>`) sperrt den Wrapper-Speicherplatz selbst (verhindert Umbinden oder `reset()`), während inneres `const` (`shared<const C>`, `weak<const C>`) die Ziel-Nutzlast über diesen Wrapper schreibgeschützt macht.
- `weak<C>` erweitert sich zu `weak<const C>`, und `reset()` ist auf `const optional<T>`- und `const weak<T>`-Speicherplätzen unzulässig.
- `readonly<T>` wurde entfernt; verwenden Sie zweistufiges `const` (`const C`, `C const`, `const C const`, `shared<const C>`, `weak<const C>`).

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/language-basics/value-utility-types.md) · [de-DE](value-utility-types.md) · [es-ES](../../es-ES/language-basics/value-utility-types.md) · [fr-FR](../../fr-FR/language-basics/value-utility-types.md) · [it-IT](../../it-IT/language-basics/value-utility-types.md) · [ja-JP](../../ja-JP/language-basics/value-utility-types.md) · [ko-KR](../../ko-KR/language-basics/value-utility-types.md) · [pt-BR](../../pt-BR/language-basics/value-utility-types.md) · [ru-RU](../../ru-RU/language-basics/value-utility-types.md) · [zh-CN](../../zh-CN/language-basics/value-utility-types.md) · [zh-TW](../../zh-TW/language-basics/value-utility-types.md)
