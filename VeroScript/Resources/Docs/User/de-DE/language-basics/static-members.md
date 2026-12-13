# Statische Member

Ein mit `static` deklariertes Member gehört zum Typ selbst statt zu einer einzelnen Objektinstanz. Ein statisches Feld besitzt einen Speicherplatz auf Typebene, und eine statische Methode benötigt keinen Objektempfänger.

## Statische Hilfstypen

`static class` und `static struct` deklarieren nicht instanziierbare Hilfscontainer. Jedes darin deklarierte Feld und jede Methode wird als statisch behandelt und über den Typnamen und `::` angesprochen:

```VeroScript
public static class Math
{
	public double Square(double value)
	{
		return value * value;
	}
}

static struct Limits
{
	int MaxRetries = 3;
}

void main()
{
	print(Math::Square(4.0));
	print(Limits::MaxRetries);
}
```

Eine statische Klasse oder statische Struktur kann nicht konstruiert und nicht als Basistyp verwendet werden. Sie kann nicht generisch sein, keine Konstruktoren oder Destruktoren deklarieren, keine `using`-Member deklarieren und keinen Standardinitialisierungsblock enthalten. Ihre Felder können nicht `mutable` sein, und ihre Methoden können keine Instanzmodifizierer wie `virtual`, `override`, `final`, rein virtuell oder `const` verwenden. Zugriffsabschnitte gelten weiterhin: Eine statische Klasse folgt dem Standardzugriff von Klassen, während eine statische Struktur dem Standardzugriff von Strukturen folgt. Verwenden Sie eine gewöhnliche `class` oder `struct`, wenn der Typ Instanzen, Vererbung oder Instanzzustand benötigt.

## Statische Felder

Greifen Sie über den Typnamen und `::` auf ein statisches Feld zu. Das Feld `Total` unten wird von jeder `Counter`-Instanz geteilt:

```VeroScript
class Counter
{
public:
	static int Total = 0;
	int id;

	Counter()
	{
		Counter::Total = Counter::Total + 1;
		id = Counter::Total;
	}
};

Counter first = Counter();
Counter second = Counter();
print("{} {}", first.id, Counter::Total);
```

Statische Felder unterliegen weiterhin der Zugriffskontrolle. Deklarieren Sie ein Feld in einem `public`-Abschnitt, wenn Code außerhalb des Typs darauf zugreifen muss.

## Statische Methoden

Rufen Sie eine statische Methode über den Typnamen auf, ohne für den Aufruf ein Objekt zu erzeugen:

```VeroScript
class Counter
{
public:
	static int Total = 0;

	static int Peek()
	{
		return Counter::Total;
	}
};

int current = Counter::Peek();
```

Eine statische Methode besitzt kein implizites Instanzobjekt und kann daher nicht direkt auf nicht-statische Felder zugreifen oder instanzabhängige Member aufrufen. Übergeben Sie ein Objekt explizit, wenn ein Instanzmember benötigt wird:

```VeroScript
class Formatter
{
public:
	string prefix;

	static string with_prefix(Formatter formatter, string value)
	{
		return formatter.prefix + value;
	}
};
```

## Statische Member in generischen Typen

Jede konkrete Typinstanz eines generischen Typs besitzt eigenen statischen Speicher. Beispielsweise sind `Box<int>::Count` und `Box<string>::Count` getrennte Werte:

```VeroScript
class Box<T>
{
public:
	static int Count = 0;
	T value;
};

Box<int>::Count = Box<int>::Count + 1;
Box<string>::Count = Box<string>::Count + 1;
```

Qualifizieren Sie ein statisches Member bei der Verwendung bevorzugt mit dem vollständigen Typnamen. So bleibt klar, dass das Member zum Typ und nicht zu einer Objektinstanz gehört.

## Member-Standardwerte und Initialisierung

Ein Standardwert eines Instanzfelds wird während der regulären Konstruktion dieser Instanz ausgewertet. Er darf eine später im Eigentümertyp – einschließlich eines generischen Eigentümers – deklarierte statische Methode aufrufen und liest den aktuellen statischen Wert statt einer zur Kompilierzeit erfassten Momentaufnahme. Das Konstruieren einer weiteren Instanz setzt die statischen Felder des Typs nicht zurück. Zugriffskontrolle, Konstantheit und Konstruktor-Initialisierungsregeln gelten weiterhin.

```VeroScript
class Sample<T>
{
public:
	static int Seed = 7;
	T snapshot = Sample<T>::Read();

	static T Read()
	{
		return cast<T>(Sample<T>::Seed);
	}
};

int main()
{
	Sample<int> first = Sample<int>();
	Sample<int>::Seed = 11;
	Sample<int> second = Sample<int>();
	print(first.snapshot);
	print(second.snapshot);
	print(first.snapshot);
	return 0;
}
```

Die Ausgabe lautet `7`, `11`, `7` in getrennten Zeilen.

Innerhalb eines generischen oder verschachtelten Typs verweist sein lexikalischer Eigenname auf die aktuelle Spezialisierung und behält umschließende Typ- bzw. Wertargumente bei. Explizite umschließende Argumente wie `Outer<int>::Inner` bleiben explizit. Ein Alias desselben konkreten Typs teilt sich dessen statischen Speicher. Ein lokaler Wert mit demselben Namen bleibt in Ausdrücken ein Wert, und ein führendes `::` wählt weiterhin den Stamm-Gültigkeitsbereich; siehe [Gültigkeitsbereich](scope.md).

Statische Typfelder werden als Teil des Modulstarts in jedem Ausführungszustand initialisiert; dies unterscheidet sich von der Initialisierung beim ersten Erreichen einer funktionslokalen statischen Variable. Erkennbare generische statische Abhängigkeiten werden vor dem sie verwendenden Initialisierer vorbereitet. Das bloße Speichern eines Lambdas ruft dessen Rumpf nicht auf, und ein nullbares Feld oder ein leerer Container konstruiert seine Elementwerte nicht. Betrachten Sie dies nicht als beliebige verzögerte Initialisierung oder als totale Ordnung unverwandter Typen: Halten Sie Abhängigkeiten einfach und führen Sie reihenfolgeabhängige Nebeneffekte explizit in `main` aus.

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/language-basics/static-members.md) · [de-DE](static-members.md) · [es-ES](../../es-ES/language-basics/static-members.md) · [fr-FR](../../fr-FR/language-basics/static-members.md) · [it-IT](../../it-IT/language-basics/static-members.md) · [ja-JP](../../ja-JP/language-basics/static-members.md) · [ko-KR](../../ko-KR/language-basics/static-members.md) · [pt-BR](../../pt-BR/language-basics/static-members.md) · [ru-RU](../../ru-RU/language-basics/static-members.md) · [zh-CN](../../zh-CN/language-basics/static-members.md) · [zh-TW](../../zh-TW/language-basics/static-members.md)
