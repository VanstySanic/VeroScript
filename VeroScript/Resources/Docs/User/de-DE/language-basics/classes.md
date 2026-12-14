# Klassen

`class` definiert einen benutzerdefinierten Typ mit gemeinsamer Identität. Klassenwerte sind Handles, können null sein und unterstützen Felder, Methoden, Konstruktoren, Destruktoren, Vererbung und virtuelle Methoden. Anders als bei einer Struktur kopiert die Zuweisung einer Klassenvariablen normalerweise das Objekt-Handle statt des Objekts selbst.

## Deklaration und Zugriffskontrolle

Eine Klasse kann Felder und Memberfunktionen enthalten. Klassenmember sind standardmäßig `private`; verwenden Sie daher einen expliziten `public`-Abschnitt für die Schnittstelle, die für Aufrufer zugänglich ist:

```VeroScript
class Counter
{
	int value = 0;

public:
	void add(int amount)
	{
		value += amount;
	}

	int get() const
	{
		return value;
	}
};
```

Member können auch `protected` oder `private` sein. Ein Zugriffsspezifizierer steuert, welche Member für die Klasse, abgeleitete Klassen und externen Code sichtbar sind. `friend` kann einer bestimmten Funktion oder Klasse zusätzlichen Zugriff gewähren.

## Konstruktion und Null-Objekte

Eine Klasse kann einen oder mehrere Konstruktoren deklarieren. Ein Konstruktionsausdruck erzeugt ein neues Klassenobjekt:

```VeroScript
class Counter
{
public:
	int value = 0;

	Counter(int initial)
	{
		value = initial;
	}
};

Counter counter = Counter(10);
```

Eine Konstruktor-Initialisiererliste kann direkte Basiskonstruktoren aufrufen und direkte Instanzfelder vor dem Konstruktorrumpf initialisieren. Feldeinträge in der Liste werden in der Reihenfolge der Felddeklaration initialisiert. Eine Konstruktor-Initialisiererliste darf den Deklarations-Standardinitialisierer eines Felds (einschließlich `const`-Feldern) überschreiben, wobei die Auswertung des überschriebenen Standardwerts entfällt; ausgelassene Felder verwenden weiterhin ihre Standardwerte. Siehe [Konstanten](constants.md) für die Regeln zu `const`-Feldern.

Klassen sind keine Aggregate (im Gegensatz zu qualifizierenden `struct`-Typen) und werden daher über ihre Konstruktoren initialisiert. Generische Klassen unterstützen Class Template Argument Deduction (CTAD), wenn Konstruktorargumente die Typparameter bestimmen (beispielsweise leiten `Box b(42);` oder `Box{42}` `Box<int>` ab), und Klassenkonstruktoren dürfen einen abschließenden typisierten variadischen Parameter deklarieren (beispielsweise `Counter(int... values)`).

Während der Konstruktion oder Destruktion verwenden virtuelle Aufrufe auf dem Objekt die Implementierung des Typs, dessen Konstruktor oder Destruktor gerade ausgeführt wird – einschließlich Aufrufen über Hilfsfunktionen oder gebundene Methoden. Ein Basiskonstruktor ruft keine Überschreibung auf dem noch nicht initialisierten abgeleiteten Teil auf. Der Aufruf einer rein virtuellen Methode ohne Implementierung führt in dieser Phase zu einem Laufzeitfehler. Sobald die Konstruktion abgeschlossen ist, nutzt die gewöhnliche dynamische Bindung den tatsächlichen abgeleiteten Typ.

Schlägt die Konstruktion fehl, wird der Destruktor des fehlgeschlagenen Typs nicht ausgeführt. Bereits initialisierte Member und fertiggestellte Basisklassen werden in umgekehrter Konstruktionsreihenfolge freigegeben.

Ein Klassen-Handle kann `nullptr` enthalten:

```VeroScript
Counter empty = nullptr;
if (empty == nullptr)
{
	print("empty");
}
```

Der Aufruf eines Instanzmembers über ein Null-Handle verursacht einen Laufzeitfehler. Stellen Sie sicher, dass ein Handle auf ein gültiges Objekt verweist, bevor Sie es verwenden.

## Gemeinsame Identität

Wenn Sie eine Klassenvariable einer anderen zuweisen, verweisen beide Variablen auf dasselbe Objekt:

```VeroScript
class Box
{
public:
	int value = 0;

	void set(int next)
	{
		value = next;
	}
};

Box first = Box();
Box second = first;
second.set(10);

print(first.value);  // 10
```

Konstruieren Sie ein weiteres Objekt, wenn eine unabhängige Identität erforderlich ist; kopieren Sie nicht einfach das Handle. Klassenfelder, Klassenwerte in Containern und Klassenparameter folgen derselben Semantik der gemeinsamen Identität.

## Konstante Objekte und Abfragemethoden

Eine Memberfunktion kann mit `const` qualifiziert werden, was bedeutet, dass sie Member über das aktuelle Objekt nicht ändern darf. Ein konstantes Objekt kann nur Methoden aufrufen, die für konstante Objekte zulässig sind:

```VeroScript
class Counter
{
public:
	int value = 0;

	int get() const
	{
		return value;
	}
};

const Counter counter = Counter();
print(counter.get());
```

Bevorzugen Sie `const`-Memberfunktionen für Operationen, die lediglich den Objektzustand auslesen. Eine nicht-`const`-Memberfunktion kann nicht über ein `const`-Objekt aufgerufen werden.

### Veränderbare Implementierungsfelder (`mutable`)

`mutable` ist ein kontextabhängiger Feldspezifizierer für ein nicht-statisches Instanzfeld einer `struct` oder `class`. Er erlaubt, genau dieses Feld aus einer `const`-Memberfunktion heraus zu aktualisieren:

```VeroScript
class Label
{
	string source;
	mutable string cached;

public:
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

`mutable` macht nicht das gesamte Objekt beschreibbar, bietet keine Thread-Sicherheit und kann nicht mit `const`, `static` oder einem Referenzfeld kombiniert werden. Es ist kontextabhängig statt global reserviert: Außerhalb einer Felddeklaration darf `mutable` weiterhin als gewöhnlicher Bezeichner verwendet werden, wo es die Grammatik zulässt.

## Vererbung und virtuelle Methoden

Eine Klasse kann von einer oder mehreren Basisklassen erben und Schnittstellen implementieren. Verwenden Sie `virtual` für dynamisch gebundene Methoden und `override`, um die Überschreibung einer Basismethode explizit zu machen:

```VeroScript
class Base
{
public:
	virtual int value() const
	{
		return 1;
	}
};

class Derived : public Base
{
public:
	int value() const override
	{
		return 2;
	}
};

int main()
{
	Base object = Derived();
	print(object.value());
}
```

Eine abstrakte Klasse kann eine rein virtuelle Methode wie `virtual int value() const = 0;` deklarieren. Eine Klasse mit einem nicht implementierten rein virtuellen Slot kann nicht instanziiert werden. Ein virtueller Destruktor stellt den korrekten Destruktionspfad sicher, wenn ein abgeleitetes Objekt über eine Basisklassen-Identität zerstört wird.

### Explizite Aufrufe von Vorfahrenmethoden

Um die dynamische Bindung für einen einzelnen Aufruf zu umgehen und die Implementierung eines bestimmten Vorfahren aufzurufen, qualifizieren Sie den Methodennamen mit dem Ziel-Vorfahrentyp über `::`:

```VeroScript
class A
{
public:
	virtual int value() const
	{
		return 1;
	}
};

class B : public A
{
public:
	int value() const override
	{
		return A::value() + 10;
	}
};

class C : public B
{
public:
	int fromA() const
	{
		return A::value(); // 1 (skips B)
	}

	int fromSuper() const
	{
		return Super::value(); // 11 (immediate base B)
	}
};

int main()
{
	C item = C();
	print(item.A::value()); // 1
	print(item.B::value()); // 11
	return 0;
}
```

- Innerhalb einer Instanzmethode rufen `A::f()` und `this.A::f()` die Implementierung von `A` auf dem aktuellen Objekt auf. Außerhalb verwenden Sie `obj.A::f()` (oder qualifizierte bzw. generische Vorfahrennamen wie `obj.N::Base<int>::f()`).
- Anders als `Super::f()`, das immer auf die unmittelbare Basisklasse zielt, kann die explizite Vorfahren-Qualifizierung jede erreichbare direkte oder indirekte Basisklasse ansprechen oder Mehrfachvererbung eindeutig auflösen (`Left::f()` vs. `Right::f()`).
- Nur der qualifizierte Aufruf selbst wird statisch gebunden; gewöhnliche virtuelle Aufrufe innerhalb der gewählten Basismethode werden weiterhin dynamisch auf dem tatsächlichen Objekt aufgelöst.
- Wenn ein abgeleiteter Typ zusätzlich ein Feld mit demselben Namen wie ein Vorfahrentyp `A` deklariert, greift `obj.A.f()` auf das Feld zu, während `obj.A::f()` als Konflikt diagnostiziert wird; führen Sie einen Typalias (`using ParentA = A;`) ein und schreiben Sie `obj.ParentA::f()`, um die Vorfahren-Implementierung auszuwählen.

Die vollständigen Regeln für Schnittstellen, Vererbungszugriff und Mehrfachvererbung finden Sie in der Dokumentation zu [Schnittstellen](interfaces.md).

## Destruktoren

Eine Klasse kann einen Destruktor als `~TypeName()` deklarieren, der ausgeführt wird, wenn die Lebensdauer des Objekts endet. Ein Destruktor kann ebenfalls virtuell oder rein virtuell sein. Wählen Sie bei Vererbung das Design mit virtuellem Destruktor entsprechend der Art, wie das Objekt zerstört wird.

## Definitionen außerhalb der Klasse

Deklarieren Sie Member in der Klasse und definieren Sie sie später im selben Quellmodul mit `Type::member`. Die Definition muss in Parameter- und Rückgabetypen, Referenzqualifizierern und `const` mit der Deklaration übereinstimmen. Konstruktoren haben keinen Rückgabetyp. Dabei handelt es sich um Quelldefinitionen; teilen Sie Deklarationen und Implementierungen nicht auf unabhängig gelinkte Skriptmodule auf.

```VeroScript
class Counter
{
public:
	Counter(int seed);
	int Add(int delta) const;
	int value;
};

Counter::Counter(int seed)
{
	this.value = seed;
}

int Counter::Add(int delta) const
{
	return this.value + delta;
}

void main()
{
	Counter counter = Counter(6);
	print(counter.Add(1));
}
```

Verschachtelte Typen, lokale Deklarationen, Zugriffsregeln und segmentierte generische Argumente sind unter [Typ-Gültigkeitsbereiche](scope.md) beschrieben.

## Selbstreferenzierende Felder

Eine generische Klasse kann ein Handle auf ihre eigene Spezialisierung speichern. Das Feld kann mit `nullptr` beginnen; das Zuweisen eines anderen Objekts bewahrt dessen Identität.

```VeroScript
class Node<T>
{
public:
	T value;
	Node<T> next = nullptr;
};
```

Direkte oder wechselseitig rekursive Strukturfelder, die per Wert gespeichert werden, bleiben unzulässig. Zyklische Vererbung und unbegrenzte Template-Expansion werden ebenfalls abgelehnt; die Tiefenlimits des Compilers gelten weiterhin.

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/language-basics/classes.md) · [de-DE](classes.md) · [es-ES](../../es-ES/language-basics/classes.md) · [fr-FR](../../fr-FR/language-basics/classes.md) · [it-IT](../../it-IT/language-basics/classes.md) · [ja-JP](../../ja-JP/language-basics/classes.md) · [ko-KR](../../ko-KR/language-basics/classes.md) · [pt-BR](../../pt-BR/language-basics/classes.md) · [ru-RU](../../ru-RU/language-basics/classes.md) · [zh-CN](../../zh-CN/language-basics/classes.md) · [zh-TW](../../zh-TW/language-basics/classes.md)
