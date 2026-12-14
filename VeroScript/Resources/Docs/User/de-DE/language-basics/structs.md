# Strukturen

`struct` definiert einen benutzerdefinierten Typ mit Wertsemantik. Eine Struktur kann Felder, Methoden, Konstruktoren und Destruktoren enthalten. Sie kann außerdem von einem Basistyp erben oder Schnittstellen implementieren. Das Strukturobjekt selbst wird per Wert kopiert; jedes Feld folgt dabei weiterhin der Semantik seines eigenen Typs.

## Deklaration und Member

Eine Strukturdeklaration besteht aus einem Namen und einer Memberliste. Strukturmember sind standardmäßig `public`:

```VeroScript
struct Point
{
	int x = 0;
	int y = 0;

	void translate(int dx, int dy)
	{
		this.x += dx;
		this.y += dy;
	}
};
```

Innerhalb einer Memberfunktion verweist `this` auf das aktuelle Strukturobjekt. Auf ein Member, das über seinen einfachen Namen zugänglich ist, kann auch als `this.member` zugegriffen werden.

Strukturen unterstützen `public`, `protected` und `private` als Zugriffskontrolle. Obwohl Member standardmäßig öffentlich sind, verwenden Sie einen expliziten Zugriffsspezifizierer, wenn der Zugriff eingeschränkt werden soll:

```VeroScript
struct Account
{
public:
	int id = 0;

private:
	int balance = 0;
};
```

## Konstruktion und Initialisierung

Felder können Standardinitialisierungsausdrücke angeben. Eine Struktur kann auch Konstruktoren deklarieren; die Konstruktion wählt anhand der Argumentliste eine Überladung aus:

```VeroScript
struct Point
{
	int x = 0;
	int y = 0;

	Point()
	{
	}

	Point(int new_x, int new_y)
	{
		x = new_x;
		y = new_y;
	}
};

Point origin = Point();
Point point = Point(3, 4);
Point literal = Point{7, 8};
```

Eine Konstruktor-Initialisiererliste kann direkte Instanzfelder vor dem Konstruktorrumpf initialisieren. Feldeinträge in der Liste werden in der Reihenfolge der Felddeklaration initialisiert. Eine Konstruktor-Initialisiererliste darf den Deklarations-Standardinitialisierer eines Felds (einschließlich `const`-Feldern) überschreiben: Der Standardausdruck wird beim Überschreiben nicht ausgewertet, und ausgelassene Felder verwenden weiterhin ihre Deklarations-Standardwerte; siehe [Konstanten](constants.md) für die Regeln zu `const`-Feldern. Ein Feld darf in derselben Initialisiererliste nicht mehrfach vorkommen.

### Aggregat-, benannte und variadische Konstruktion

Ein `struct` mit ausschließlich öffentlichen, nicht-statischen Feldern, ohne Basisklassen, ohne Referenzfelder und ohne benutzerdeklarierte Konstruktoren oder Destruktoren ist ein **Aggregat** und unterstützt drei zusätzliche Initialisierungsformen (alle strikt von links nach rechts ausgewertet):

- **Geschweifte Aggregatinitialisierung**: `Point p{3, 4};`, `Point p = {3, 4};` oder `Point{3}` (ausgelassene hintere Felder verwenden ihre Deklarations-Standardwerte). Geschweifte Listen lehnen verengende Konvertierungen ab (beispielsweise wird `int{3.25}` abgelehnt).
- **Geklammerte Aggregatinitialisierung**: `Point p(3, 4);` oder `Point(3)`. Die geklammerte Aggregatinitialisierung folgt den gewöhnlichen impliziten Konvertierungsregeln statt den geschweiften Verengungsregeln.
- **Benannte Initialisierer (Designated Initializers)**: `Point p{.x = 3, .y = 4};` oder `Point{.y = 4};` initialisiert Felder nach Namen in Deklarationsreihenfolge. Ausgelassene Felder verwenden ihre Standardwerte (überschriebene Standardwerte werden nicht ausgewertet). Doppelte Namen, Namen außerhalb der Deklarationsreihenfolge, das Mischen positionaler und benannter Einträge auf derselben Ebene sowie geklammerte Designatoren werden abgelehnt.

Generische Structs und Klassen unterstützen außerdem **Class Template Argument Deduction (CTAD)** (beispielsweise `Duo p(3, 4)` oder `Duo{3, 4}` für `template<typename T> struct Duo { T x; T y; };` sowie eingebautes `pair(1, "x")` / `pair{1, "x"}`), und Konstruktoren können einen abschließenden **typisierten variadischen Parameter** wie `S(int... xs)` deklarieren (der in einem `array<int>` gesammelt wird).

```VeroScript
struct Config
{
	int width = 800;
	int height = 600;
	bool fullscreen = false;
};

int main()
{
	Config a{.height = 720};
	Config b(1280, 600, true);
	assert(a.width == 800 && a.height == 720 && !a.fullscreen);
	assert(b.width == 1280 && b.height == 600 && b.fullscreen);
	return 0;
}
```

## Wertsemantik

Die Zuweisung einer Struktur kopiert deren Wert. Das Ändern eines direkten Felds auf der Kopie verändert die ursprüngliche Struktur nicht:

```VeroScript
struct Counter
{
	int value = 0;
};

Counter first = Counter();
Counter second = first;
second.value = 10;

print(first.value);  // 0
print(second.value); // 10
```

Die Wertsemantik beschreibt das Strukturobjekt selbst. Ist ein Feld ein `array<T>`, `map<K, V>` oder ein anderer Typ mit gemeinsam genutztem Handle, behält dieses Feld beim Kopieren der Struktur sein eigenes Shared-Handle-Verhalten bei. Kopieren Sie Containerinhalte explizit, wenn ein unabhängiger Container benötigt wird.

## Methoden und Referenzen

Eine Strukturmethode kann das aktuelle Objekt lesen oder ändern. Verwenden Sie einen Referenzparameter, wenn eine Funktion die Struktur des Aufrufers direkt ändern muss:

```VeroScript
struct Point
{
	int x = 0;
	int y = 0;

	Point(int new_x, int new_y)
	{
		x = new_x;
		y = new_y;
	}

	void translate(int dx, int dy)
	{
		x += dx;
		y += dy;
	}
};

void reset(Point& point)
{
	point.x = 0;
	point.y = 0;
}

int main()
{
	Point point = Point{3, 4};
	point.translate(1, 2);
	reset(point);
	print("{}, {}", point.x, point.y);
	return 0;
}
```

Gewöhnliche Parameter und wertbasierte Bereichsiteration erzeugen Wertkopien der Struktur. Referenzparameter und Referenz-Bereichsiteration schreiben direkt in das ursprüngliche Objekt zurück. Siehe [Referenzen](references.md) für die detaillierten Regeln.

## Veränderbare Implementierungsfelder (`mutable`)

Ein nicht-statisches Strukturfeld darf mit `mutable` markiert werden, wenn eine `const`-Memberfunktion Implementierungszustand wie einen Cache aktualisieren muss:

```VeroScript
struct Label
{
	string source;
	mutable string cached;

	string text() const
	{
		if (cached == "")
		{
			cached = source;
		}
		return cached;
	}
};
```

Nur das markierte Feld erhält diese Ausnahme. `mutable` kann nicht mit `const`, `static` oder einem Referenzfeld kombiniert werden und ist kein Synchronisationsmechanismus.

## Vererbung und Schnittstellen

Eine Struktur kann von einer Struktur-Basisklasse erben und eine oder mehrere Schnittstellen implementieren:

```VeroScript
interface IReadable
{
	virtual int read() const = 0;
};

struct Counter : IReadable
{
	int value = 0;

	int read() const
	{
		return value;
	}
};
```

Die Konvertierung einer Struktur in einen Schnittstellentyp erzeugt die für die Schnittstelle erforderliche Wertdarstellung. Das Ändern dieses Schnittstellenwerts schreibt nicht in die ursprüngliche Struktur zurück. Schnittstellenvererbung wird auf der Seite [Schnittstellen](interfaces.md) behandelt; generische Einschränkungen auf der Seite [Generics](generics.md).

## Standardmäßig erzeugte spezielle Member

```VeroScript
struct Record
{
	int value = 0;
	Record() = default;
	Record(const Record& other) = default;
	Record& operator=(const Record& other) = default;
	bool operator==(const Record& other) const = default;
	bool operator!=(const Record& other) const = default;
};
```

Eine Struktur kann memberweise Kopierkonstruktion, Zuweisung und Gleichheit anfordern. Die Kopierkonstruktion führt Feldinitialisierer nicht erneut aus. Die Zuweisung aktualisiert bestehende Unterobjekte und gibt das ursprüngliche Objekt per Referenz zurück. Ein `const`- oder Referenzfeld kann die Standardzuweisung unverfügbar machen; Kopieren und Gleichheit bleiben getrennte Fähigkeiten.

Klassen können Standardgleichheit anfordern und behalten dabei das Kopieren gemeinsam genutzter Handles bei. Gelöschte oder unzugängliche Operationen fallen niemals auf rohes Kopieren zurück. Direkte Konstruktion kann einen expliziten Kopierkonstruktor auswählen; implizite Initialisierung nicht. Frische Konstruktorergebnisse benötigen keine zusätzliche Kopie. Skript-Move-Operationen werden nicht eingeführt.

Diese Deklarationen verwenden Core-Ausführung, einschließlich VM-Fallback unter Mixed/JIT und Core AOT. Eigenständiger C++-, C#- und Python-Quellcode-Export lehnt nicht unterstützte Standardmember ab. Beispiel: `default_special_members.vs`.

Verschachtelte Typen, lokale Deklarationen, Zugriffsregeln und segmentierte generische Argumente sind unter [Typ-Gültigkeitsbereiche](scope.md) beschrieben.

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/language-basics/structs.md) · [de-DE](structs.md) · [es-ES](../../es-ES/language-basics/structs.md) · [fr-FR](../../fr-FR/language-basics/structs.md) · [it-IT](../../it-IT/language-basics/structs.md) · [ja-JP](../../ja-JP/language-basics/structs.md) · [ko-KR](../../ko-KR/language-basics/structs.md) · [pt-BR](../../pt-BR/language-basics/structs.md) · [ru-RU](../../ru-RU/language-basics/structs.md) · [zh-CN](../../zh-CN/language-basics/structs.md) · [zh-TW](../../zh-TW/language-basics/structs.md)
