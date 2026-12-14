# Generics

Generics ermöglichen es einem Typ oder einer Funktion, Typ- und Wertparameter in der Deklaration zu verwenden und an den Verwendungsstellen konkrete Argumente einzusetzen. VeroScript unterstützt generische Strukturen, Klassen, Schnittstellen und Funktionen zusammen mit `where`-Schnittstelleneinschränkungen, nachgestellten `requires (...)`-Kompilierzeiteinschränkungen und wiederverwendbaren `concept`-Deklarationen.

## Generische Typen

Deklarieren Sie Typparameter in spitzen Klammern hinter dem Typnamen:

```VeroScript
class Duo<T, U = int>
{
public:
	T first;
	U second;

	Duo(T first_value, U second_value)
	{
		first = first_value;
		second = second_value;
	}
};

Duo<string> text_pair = Duo<string>("score", 10);
Duo<int, string> number_pair = Duo<int, string>(10, "points");
```

Nachgestellte Typparameter können Standardtypen haben, und ein Standardtyp darf sich auf einen früheren Typparameter beziehen. Explizite Typargumente bilden ein Präfix; spätere Argumente können aus dem Kontext oder den Aufrufargumenten abgeleitet werden. Generische Klassen, Structs und eingebautes `pair` unterstützen außerdem **Class Template Argument Deduction (CTAD)** aus Konstruktor- oder Aggregatargumenten (beispielsweise leitet `Duo("score", 10)` `Duo<string, int>` ab, und `pair(1, "x")` / `pair{1, "x"}` leitet `pair<int, string>` ab).

## Generische Funktionen

Deklarieren Sie Funktions-Typparameter hinter dem Funktionsnamen:

```VeroScript
T identity<T>(T value)
{
	return value;
}

string text = identity<string>("VeroScript");
int number = identity(42);
```

Wenn die Argumente genügend Informationen liefern, können die Typargumente weggelassen werden. Geben Sie sie explizit an, wenn ein bestimmter Typ ausgewählt werden muss.

`template<T>` ist eine weitere gut lesbare Schreibweise für eine generische Deklaration. Sie folgt denselben generischen Regeln wie ein Typ- oder Funktionsname gefolgt von `<T>`:

```VeroScript
template<T>
T identity_again(T value)
{
	return value;
}
```

## Typeinschränkungen

Verwenden Sie `where`, um einen Schnittstellenvertrag von einem Typparameter zu verlangen:

```VeroScript
interface IReadable
{
	virtual int read() const = 0;
};

T read_once<T>(T value) where T : IReadable
{
	return value;
}
```

Ein Typparameter kann mehrere Schnittstelleneinschränkungen besitzen:

```VeroScript
T describe<T>(T value) where T : IReadable, IName
{
	return value;
}
```

Einschränkungen werden zur Kompilierzeit geprüft. Ein konkreter Typ, der zum Aufruf einer generischen Funktion oder zur Instanziierung eines generischen Typs verwendet wird, muss jede deklarierte Einschränkung erfüllen.

Ein Schnittstellen-Typalias oder eine Alias-Kette kann als Einschränkung verwendet werden: Nach `using Readable = IReadable;` können Sie `where T : Readable` schreiben. Aliase auf konkrete generische Schnittstellen wie `IBox<int>` werden ebenfalls unterstützt. Der Alias wird im Modul der Deklaration aufgelöst, und das konkrete Argument muss weiterhin die resultierende Schnittstelle implementieren.

## Kompilierzeiteinschränkungen (`requires`), `concept` und `if constexpr`

VeroScript trennt Schnittstelleneinschränkungen, boolesche Kompilierzeiteinschränkungen, wiederverwendbare strukturelle Concepts und Kompilierzeit-Verzweigungen auf Rumpfebene:

| Konstrukt | Rolle | Beispiel |
| --- | --- | --- |
| `template<...>` oder nachgestelltes `<...>` | Typ- und Wert-Templateparameter deklarieren | `template<T, int N>` oder `readBlock<T, int N>` |
| `template<Concept T>` | Kurzform für eine Ein-Parameter-Concept-Einschränkung | `template<Addable T>` oder `combine<Addable T>` |
| `where` | Schnittstellenkonformität verlangen | `where T : IReader` |
| `requires (...)` | Einen Kandidaten anhand eines Kompilierzeit-`bool`-Ausdrucks filtern | `requires (N > 0 && N <= 64)` |
| `concept` | Eine wiederverwendbare Kompilierzeiteinschränkung oder Ausdrucksprüfung benennen | `concept Readable<T> = requires(T x) { x.read(); };` |
| `if constexpr (...)` | Einen Kompilierzeitzweig innerhalb eines bereits gewählten Rumpfs auswählen | `if constexpr (std::Hashable<T>) { ... }` |

### Nachgestellte `requires (...)`-Klauseln

Generische freie Funktionen, Methodentemplates, generische Klassen, Strukturen und Schnittstellen akzeptieren eine optionale nachgestellte `requires`-Klausel nach `where` (sowie nach beliebigen Methodenqualifizierern oder der Vererbungsliste):

```VeroScript
interface IReader
{
	virtual int read(int size) = 0;
};

class Reader : public IReader
{
public:
	int read(int size) override
	{
		return size;
	}
};

template<T, int N>
int readBlock(T input)
	where T : IReader
	requires (N > 0 && N <= 64)
{
	return input.read(N);
}

int main()
{
	print(readBlock<Reader, 16>(Reader())); // 16
	return 0;
}
```

- Die Bedingung muss zu einem Kompilierzeit-`bool` ausgewertet werden (Ganzzahlen werden nicht implizit konvertiert). Standard-Kurzschlussauswertung (`&&`, `||`, `!`) gilt, sodass `requires (N != 0 && 64 / N > 0)` bei `N == 0` sicher zu `false` ausgewertet wird.
- Besteht die gesamte Bedingung aus einer einzelnen Concept-Referenz, können die äußeren Klammern weggelassen werden (`requires Readable<T>`).
- Einschränkungen werden der Reihe nach geprüft: zuerst `where`, dann Concept-Kurzformen in der Parameterliste von links nach rechts, dann nachgestelltes `requires`. Eine `false`-Einschränkung schließt den Kandidaten aus, ohne dessen Rumpf zu instanziieren, sodass andere geeignete Überladungen gewählt werden können.
- **v1-Geltungsbereichsgrenzen**: Alleinstehende vorangestellte `requires`-Klauseln, Einschränkungen an Alias-Templates, Einschränkungen an nicht-generischen Deklarationen sowie das Deklarieren zweier ansonsten signaturgleicher Überladungen, die sich ausschließlich durch unterschiedliche `requires`-Klauseln unterscheiden, werden derzeit nicht unterstützt.

### `concept`-Deklarationen und `requires(T x) { ... }`-Prüfungen

Verwenden Sie `concept`, um wiederverwendbare Einschränkungen über Typ- oder Wertparameter zu benennen. Ein `requires(params) { ... }`-Ausdruck prüft, ob Ausdrücke gültig sind, und prüft optional mit `{ expr } -> ExpectedType;` deren exakten Ergebnistyp:

```VeroScript
template<T>
concept Addable = requires(T a, T b)
{
	a + b;
};

template<T>
concept ClosedAddable = requires(T a, T b)
{
	{ a + b } -> T;
};

template<Addable T>
T sum_two(T a, T b)
{
	return a + b;
}

int main()
{
	print(sum_two(20, 22)); // 42
	if constexpr (ClosedAddable<int>)
	{
		print("closed");
	}
	return 0;
}
```

- Sowohl `template<T> concept Name = ...;` als auch `concept Name<T> = ...;` werden unterstützt.
- `concept` und `requires` sind kontextabhängige Schlüsselwörter: Gewöhnliche Funktionen, Variablen oder Typen namens `concept` oder `requires` bleiben außerhalb von Einschränkungspositionen gültig.
- Concept-Prüfungen testen Ausdrucksgültigkeit und Zugriff, ohne Konstruktoren, Methoden oder Host-Callbacks auszuführen.
- Zu den eingebauten Container-Schlüssel-Concepts (`std::Equatable<T>` und `std::Hashable<K>`) siehe [Container](containers.md). Für Kompilierzeit-Typabfragen und -Transformationen (`std::traits`) siehe [Kompilierzeit-Typ-Traits](../standard-library/traits.md).

## Variadische Parameterpakete und Fold-Ausdrücke

Template-Deklarationen unterstützen abschließende **Parameterpakete** für Typen (`typename... Ts`, `class... Ts`, `Concept... Ts` oder nachgestellt `<Ts...>`), Kompilierzeitwerte (`int... Ns`) und Funktionsparameter (`Ts... args`, `Ts&... refs`):

- **Paketgröße und Expansion**: `sizeof...(Ts)` und `sizeof...(args)` werten zur Kompilierzeit auf die Elementanzahl aus. Muster gefolgt von `...` expandieren elementweise (beispielsweise `forward(args...)`, `array<int>{args...}` oder `Point{xs, ys}...`).
- **Vier Fold-Ausdrucksformen** (stets geklammert):
  - Unärer Links-Fold: `(... op pack)` — z. B. ergibt `(... - xs)` für `10, 3, 2` `((10 - 3) - 2) == 5`.
  - Unärer Rechts-Fold: `(pack op ...)` — z. B. ergibt `(xs - ...)` für `10, 3, 2` `(10 - (3 - 2)) == 9`.
  - Binärer Links-Fold: `(init op ... op pack)` — z. B. ergibt `(20 - ... - xs)` `(((20 - 10) - 3) - 2) == 5`.
  - Binärer Rechts-Fold: `(pack op ... op init)` — z. B. ergibt `(xs - ... - 20)` `(10 - (3 - (2 - 20))) == -11`.
- **Leere Pakete**: Unäres `&&` faltet zu `true`, unäres `||` faltet zu `false`, binäre Folds werten `init` einmal aus, und leere unäre arithmetische Folds werden abgelehnt.
- **Abgrenzung zu typisierten Variadics**: Ein homogener typisierter variadischer Parameter `int... xs` sammelt Argumente in ein `array<int>` (und unterstützt weder `xs...` noch `sizeof...(xs)`), während ein Template-Parameterpaket `Ts... xs` jedes heterogene Argument unabhängig expandiert.

```VeroScript
template<typename... Ts>
auto left_sub(Ts... xs)
{
	return (... - xs);
}

template<typename... Ts>
auto right_sub(Ts... xs)
{
	return (xs - ...);
}

template<typename... Ts>
int count_args(Ts... xs)
{
	return sizeof...(xs);
}

int main()
{
	assert(left_sub(10, 3, 2) == 5);
	assert(right_sub(10, 3, 2) == 9);
	assert(count_args(1, "a", true) == 3);
	assert(count_args() == 0);
	return 0;
}
```

## Generische Member und Schnittstellen

Ein generischer Typ kann eine Schnittstelle oder einen generischen Basistyp erben, und eine Schnittstelle kann selbst Typparameter besitzen:

```VeroScript
interface IBox<T>
{
	virtual T get() const = 0;
};

class Box<T> : public IBox<T>
{
public:
	T value;

	T get() const override
	{
		return value;
	}
};
```

Member einer generischen Deklaration folgen weiterhin den normalen Regeln für Zugriffskontrolle, virtuelle Methoden, Überladungen und statische Member. Generische statische Member besitzen für jeden konkreten Typ eigenen Speicher; siehe [Statische Member](static-members.md).

## Grenzen für Typparameter

Ein Typparameter darf nur mit Operationen verwendet werden, die der Compiler aus seiner Deklaration ableiten kann. Fügen Sie eine `where`-Einschränkung hinzu, bevor Sie eine Schnittstellenmethode aufrufen oder auf ein eingeschränktes Member zugreifen; verlassen Sie sich nicht auf nicht deklarierte implizite Member.

Qualifizierter statischer Zugriff wie `T::member` wird nach dem Einsetzen des konkreten Typs geprüft: Dieser Typ muss das passende zugängliche statische Feld oder die passende statische Methode bereitstellen. Zugriffs-, Überladungs- und `const`/Referenzregeln gelten weiterhin. Siehe [Statische Member](static-members.md) für Eigentypen, Aliase und Feld-Standardwertbeispiele.

Verschachtelte Typen, lokale Deklarationen, Zugriffsregeln und segmentierte generische Argumente sind unter [Typ-Gültigkeitsbereiche](scope.md) beschrieben.

## Methodentemplates und Wertparameter

`T`, `typename T` und `class T` deklarieren Typparameter. Instanzmethoden, statische Methoden und nicht-virtuelle Schnittstellen-Hilfsmethoden mit Rumpf können eigene Templateparameter besitzen. Innere Parameter dürfen umschließende Parameter nicht verdecken. Methodentemplates können nicht `virtual`, `override` oder `final` sein.

```VeroScript
template<typename T>
class Box
{
public:
	template<class U = T>
	U echo(U value)
	{
		return value;
	}
};

template<typename T, int Count = 4>
struct Buffer
{
	T values[Count];
	int capacity() const { return Count; }
};
```

Wertparameter akzeptieren `bool`, Ganzzahlen fester Breite sowie Skript- oder registrierte Host-Aufzählungen. Ihr Typ darf von einem früheren Typparameter abhängen: `template<typename T, T Value>`. Werte sind unveränderliche Kompilierzeitkonstanten. Reine Skalarausdrücke, geprüfte Casts, Aufzählungsmitglieder und auswertbare `const`-Initialisierer werden unterstützt; qualifizierte [constexpr-Funktionen](../language-reference/constexpr.md) können ausgewertet werden; andere Funktionen und Host-Callbacks werden nicht ausgeführt. Überlauf, Division durch null, Werte außerhalb des Bereichs und nicht übereinstimmende Aufzählungsidentitäten sind Fehler. Feste Array-Größen werden nach der Substitution geprüft.

Nach dem ersten Standardwert benötigen alle verbleibenden eigenen Parameter ebenfalls Standardwerte. Standardwerte binden im Deklarationskontext und dürfen sich auf umschließende oder frühere Parameter beziehen. Aufrufe wenden explizite Präfix-Argumente an, leiten aus der Struktur der Argumenttypen ab und füllen dann Standardwerte auf. Laufzeit-Argumentwerte leiten keine Wertparameter ab.

`box.echo<string>("x")` wählt Templates explizit aus; `box.echo("x")` erlaubt Typableitung. `f<>()` berücksichtigt ausschließlich Templates. Die Konvertierungsqualität wird zuerst verglichen; gewöhnliche Kandidaten gewinnen bei gleicher Konvertierungsqualität. Weitere Rangfolgen nutzen beweisbare strukturelle Spezialisierung, andernfalls ist der Aufruf mehrdeutig. Die Typsuche bevorzugt die exakte eigene Gesamtstelligkeit vor der Vervollständigung durch Standardwerte; mehrere über Standardwerte vervollständigbare Deklarationen sind mehrdeutig.

`identity<int>`, `box.echo<string>` und Referenzen auf statische Methoden bilden aufrufbare Werte; eine explizite Zielsignatur `fn(...) -> ...` kann die Ableitung unterstützen. Dynamische Zeichenkettennamen instanziieren niemals offene Methodentemplates. Definitionen außerhalb der Klasse verwenden einen Templatekopf für jeden generischen Eigentümer und für die Methode und ordnen Parameter positionsbasiert zu, ohne Standardwerte zu wiederholen.

Siehe [method_templates.vs](../../../../Scripts/examples/method_templates.vs), [value_template_parameters.vs](../../../../Scripts/examples/value_template_parameters.vs) und [template_methods_main.vs](../../../../Scripts/examples/template_methods_main.vs). Diese Funktionen nutzen Core VM/Mixed/JIT oder Core AOT; eigenständige Quellcode-Exporter diagnostizieren nicht unterstützte Templates vor der Ausgabe. Kompilierte Bibliotheken behalten offene Deklarationen für neue Aufruferargumente ohne ursprünglichen Quellcode bei. Reflexion auf offenen Deklarationen instanziiert keine ausführbaren Rümpfe.

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/language-basics/generics.md) · [de-DE](generics.md) · [es-ES](../../es-ES/language-basics/generics.md) · [fr-FR](../../fr-FR/language-basics/generics.md) · [it-IT](../../it-IT/language-basics/generics.md) · [ja-JP](../../ja-JP/language-basics/generics.md) · [ko-KR](../../ko-KR/language-basics/generics.md) · [pt-BR](../../pt-BR/language-basics/generics.md) · [ru-RU](../../ru-RU/language-basics/generics.md) · [zh-CN](../../zh-CN/language-basics/generics.md) · [zh-TW](../../zh-TW/language-basics/generics.md)
