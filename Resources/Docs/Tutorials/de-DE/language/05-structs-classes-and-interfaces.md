# 05: Structs, Klassen und Schnittstellen

Dieses Tutorial vergleicht anhand eines kleinen Beispiels für lesbare Objekte drei benutzerdefinierte Typen: Structs für Werte, Klassen für geteilte Identität und Schnittstellen für austauschbares Verhalten.

## Schritt 1: Einen Wert mit einer Struct darstellen

```VeroScript
struct Point
{
	int x = 0;
	int y = 0;

	int distance_score() const
	{
		return x * x + y * y;
	}
};

int main()
{
	Point point = Point();
	point.x = 3;
	point.y = 4;
	print(point.distance_score());
	return 0;
}
```

Eine Struct stellt in der Regel eine Gruppe von Werten dar. Das Zuweisen einer Struct an eine andere Variable wird normalerweise als Wertkopie verstanden, was sich gut für Koordinaten, Einstellungen und kleine Datensätze eignet.

## Schritt 2: Geteilte Identität mit einer Klasse darstellen

```VeroScript
class Counter
{
public:
	int value = 0;

	Counter(int initial)
	{
		value = initial;
	}

	void add(int amount)
	{
		value = value + amount;
	}
};

int main()
{
	Counter first = Counter(10);
	Counter second = first;
	second.add(5);
	print(first.value);
	return 0;
}
```

Dies gibt `15` aus, weil `first` und `second` auf dasselbe Klassenobjekt verweisen. Eine Klassenzuweisung kopiert die Objektidentität, nicht ein unabhängiges Objekt. Konstruieren Sie ein weiteres Objekt, wenn Sie getrennten Zustand benötigen.

Klassenmember sind standardmäßig privat, daher verwendet das Beispiel `public:` für Konstruktor und Member. Halten Sie Felder in größeren Programmen privat, wenn Aufrufer stattdessen kontrollierte Operationen nutzen sollen.

### Konvertierende Konstruktoren und `explicit`

Ein nicht als `explicit` markierter Konstruktor mit einem Wertparameter kann an einer impliziten Konvertierung teilnehmen. Markieren Sie ihn mit `explicit`, wenn die Konstruktion nur durch direkten Konstruktoraufruf oder `cast<T>` erfolgen soll:

```VeroScript
struct UserId
{
	int value;
	explicit UserId(int input)
	{
		value = input;
	}
};

UserId direct(7);
UserId converted = cast<UserId>(8);
```

`UserId invalid = 9;` wird abgelehnt. Das hält die Überladungsauflösung vorhersehbar und verhindert versehentliche Wrapper-Konstruktionen.

`(T)expression` ist syntaktischer Zucker für `cast<T>(expression)` und folgt genau denselben Konvertierungsregeln:

```VeroScript
double b = 3.75;
int a = (int)b;
int same = cast<int>(b);
```

Bevorzugen Sie `cast<T>`, wenn ein einfacher Benutzertypname mit einem verdeckenden Wertausdruck verwechselt werden könnte. `(void)expression;` ist eine reine Anweisung zum expliziten Verwerfen eines Ergebnisses. Sie wertet den Ausdruck einmal aus, bewahrt Nebeneffekte und Laufzeitfehler und verwirft das Ergebnis; ein gewöhnliches `expression;` hat dasselbe Laufzeitverhalten. Diese Form ist auch in einem `for`-Initialisierer gültig, `(void)expression` kann jedoch nicht als verschachtelter Wert oder Funktionsargument verwendet werden.

```VeroScript
int calls = 0;
int touch(double value)
{
	calls += 1;
	return (int)value;
}

int main()
{
	(void)touch(2.75);
	print(calls);
	return 0;
}
```

### `mutable`-Cachefelder

Verwenden Sie das kontextuelle `mutable` nur auf einem nicht-statischen `struct`- oder `class`-Feld, wenn eine `const`-Methode internen Implementierungszustand wie einen Cache aktualisieren muss. Es macht das Objekt nicht allgemein beschreibbar, macht Code nicht threadsicher und lässt sich nicht mit `const`, `static` oder einem Referenzfeld kombinieren.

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

### Portable schreibgeschützte Nutzdaten

Verwenden Sie zweistufige `const`-Qualifizierer anstelle eines schreibgeschützten Wrappers (`readonly<T>` wurde in 0.5.1 entfernt): `const S` schützt einen Werttyp-Slot, während bei einem Klassen-Handle `const C` das referenzierte Objekt schreibgeschützt macht, `C const` den Slot fixiert und `const C const` beides fixiert.

Verwenden Sie `const_cast<T>(value)` ausschließlich zum Entfernen von äußerem Slot-`const`, wenn der Quellausdruck denselben kanonischen Typ wie `T` hat. Es entfernt niemals objektbezogenes `const` von `const C`, und gewöhnliches `cast<T>` bewahrt `const` absichtlich.

Behalten Sie die obige `Label`-Deklaration bei und verwenden Sie dieses `main` für den nächsten Schritt; die erste Ausgabe lautet `source`.

```VeroScript
int main()
{
	Label label = Label();
	label.source = "source";
	const Label published = label;
	print(published.text());

	// Deliberate outer-slot escape on a const value slot:
	Label copy = const_cast<Label>(published);
	copy.cached = "recomputed";
	return 0;
}
```

### Zwischen `cast` und `try_cast` wählen

Verwenden Sie `cast<T>`, wenn eine Konvertierung erforderlich ist und eine fehlgeschlagene geprüfte Referenzkonvertierung ein Fehler sein soll. Verwenden Sie `try_cast<T>`, wenn die Beziehung möglicherweise nicht gilt und der Aufrufer stattdessen ein `optional<T>` prüfen soll:

```VeroScript
class Base
{
};

class Derived : public Base
{
};

class Other
{
};

int main()
{
	Base value = Derived();
	optional<Derived> found = try_cast<Derived>(value);
	optional<Other> missing = try_cast<Other>(value);

	if (found.has_value())
	{
		print("derived");
	}
	if (!missing.has_value())
	{
		print("not compatible");
	}
	return 0;
}
```

`try_cast<T>` behandelt primitive, Scoped-Enum- sowie Referenz-/Schnittstellenkonvertierungen; es ruft keinen `explicit`-Konstruktor auf. Die vollständigen Konvertierungsregeln finden Sie unter [Typkonvertierungen](../../../../../VeroScript/Resources/Docs/User/de-DE/language-reference/type-conversions.md).

`cast<T>` kann auch einen passenden benutzerdefinierten Konvertierungsoperator anfordern. `try_cast<T>` ruft weder benutzerdefinierte Konstruktoren noch Konvertierungsoperatoren auf.

## Schritt 3: Verhalten mit einer Schnittstelle beschreiben

```VeroScript
interface IReadable
{
	virtual int read() const = 0;
};

class Sensor : public IReadable
{
public:
	int value = 42;

	int read() const override
	{
		return value;
	}
};

int read_twice(IReadable value)
{
	return value.read() + value.read();
}

int main()
{
	Sensor sensor = Sensor();
	print(read_twice(sensor));
	return 0;
}
```

Eine Schnittstelle erzeugt keine Objekte; sie legt fest, was eine Implementierung bereitstellen muss. `read_twice` hängt vom `IReadable`-Vertrag ab statt von einem konkreten Sensortyp.

## Schritt 4: Einen statischen Hilfstyp definieren

Verwenden Sie `static class` oder `static struct`, wenn ein Typ lediglich ein benannter Container für Operationen oder Konstanten ist. Jedes deklarierte Member wird als statisch behandelt, sodass Aufrufer Typname und `::` verwenden, ohne ein Objekt zu erzeugen:

```VeroScript
public static class Math
{
	public int Base = 40;
	public int Add(int value)
	{
		return Math::Base + value;
	}
}

static struct Limits
{
	int MaxRetries = 3;
}

void main()
{
	print(Math::Add(2));
	print(Limits::MaxRetries);
}
```

Statische Hilfstypen können nicht konstruiert, vererbt oder generisch deklariert werden. Sie dürfen keine Konstruktoren, Destruktoren, `using`-Member, keinen Standard-Initialisierungsblock, keine `mutable`-Felder und keine Instanzmodifizierer wie `virtual` oder `const` enthalten. Verwenden Sie eine gewöhnliche `class` oder `struct`, wenn der Typ objektbezogenen Zustand oder Vererbung benötigt.

## Eine praktische Entscheidungshilfe

- Verwenden Sie `struct`, wenn unabhängige Wertkopien sinnvoll sind.
- Verwenden Sie `class`, wenn mehrere Programmteile eine veränderliche Identität teilen sollen.
- Verwenden Sie `interface`, wenn Aufrufer von Verhalten statt von einer konkreten Implementierung abhängen sollen.
- Verwenden Sie einen statischen Hilfstyp, wenn weder Objektidentität noch Instanzzustand benötigt werden.

## Übungen

1. Fügen Sie `Point` eine Methode `move` hinzu.
2. Fügen Sie `Counter` eine Methode `reset` hinzu und machen Sie anschließend `value` privat.
3. Erstellen Sie eine zweite `IReadable`-Implementierung namens `FixedSensor`.

Siehe [Structs](../../../../../VeroScript/Resources/Docs/User/de-DE/language-basics/structs.md), [Klassen](../../../../../VeroScript/Resources/Docs/User/de-DE/language-basics/classes.md) und [Schnittstellen](../../../../../VeroScript/Resources/Docs/User/de-DE/language-basics/interfaces.md). Ein kombiniertes Beispiel ist [`examples/object_basics.vs`](../../../../../VeroScript/Resources/Scripts/examples/object_basics.vs).

Weiter: [Referenzen, Referenzrückgaben und Lambda-Captures](06-references-and-captures.md).

<!-- docs-navigation -->

---

[Tutorials](../index.md)

Sprache: [en-US](../../en-US/language/05-structs-classes-and-interfaces.md) · [de-DE](05-structs-classes-and-interfaces.md) · [es-ES](../../es-ES/language/05-structs-classes-and-interfaces.md) · [fr-FR](../../fr-FR/language/05-structs-classes-and-interfaces.md) · [it-IT](../../it-IT/language/05-structs-classes-and-interfaces.md) · [ja-JP](../../ja-JP/language/05-structs-classes-and-interfaces.md) · [ko-KR](../../ko-KR/language/05-structs-classes-and-interfaces.md) · [pt-BR](../../pt-BR/language/05-structs-classes-and-interfaces.md) · [ru-RU](../../ru-RU/language/05-structs-classes-and-interfaces.md) · [zh-CN](../../zh-CN/language/05-structs-classes-and-interfaces.md) · [zh-TW](../../zh-TW/language/05-structs-classes-and-interfaces.md)
