# Typkonvertierungen

Typkonvertierungen legen fest, ob ein Ausdruck als Wert eines anderen Typs verwendet werden kann. Ob eine Konvertierung zulässig ist, hängt von Quelltyp, Zieltyp und Ausdruckskontext ab.

## Numerische Typen

Kompatible Ganzzahl- und Gleitkommatypen können gemäß den numerischen Konvertierungsregeln der Sprache an Zuweisungen, Argumentübergaben und Operationen teilnehmen. Ganzzahlen fester Breite sind an expliziten Datenbreitengrenzen hilfreich; prüfen Sie bei der Konvertierung in einen schmaleren oder vorzeichenlosen Typ, dass der Wertebereich nicht unerwartet abgeschnitten oder verändert wird.

```VeroScript
int count = 10;
double total = count;
int rounded = to_int(total);
```

Verwenden Sie eine explizite Zieltyp-Konstruktion oder Konvertierungsform, wenn die Absicht wichtig ist. Nutzen Sie keine Zeichenkettenverkettung oder implizite Konvertierung als Ersatz für eine numerische Konvertierung.

## Konvertierungskontexte

VeroScript unterscheidet Konvertierungen, die automatisch erlaubt sind, von Konvertierungen, die explizit angefordert werden müssen:

| Kontext | Zweck | Wichtige Regeln |
| --- | --- | --- |
| Zuweisung, Argumentübergabe und Rückgabewerte | Implizite Konvertierung | Kompatible numerische Konvertierungen sowie kompatible Basis-/Schnittstellenkonvertierungen werden berücksichtigt. Ein nicht mit `explicit` markierter Einzelwert-Konstruktor kann ebenfalls teilnehmen. |
| `cast<T>(value)` | Explizite Konvertierung oder Konstruktion | Unterstützt explizite numerische, bereichsbezogene Enum-, Referenz-, Schnittstellen-, Konstruktor- und benutzerdefinierte Konvertierungsoperator-Fälle. Ein fehlgeschlagener geprüfter Referenz-Cast löst einen Laufzeitfehler aus. |
| `try_cast<T>(value)` | Fehlschlagbare Konvertierung | Gibt `optional<T>` zurück. Eine fehlgeschlagene Laufzeit-Referenzkonvertierung ergibt ein leeres Optional. Ruft keinen `explicit`-Konstruktor auf. |
| `const_cast<T>(value)` | `const`-Zugriffsfähigkeit entfernen | Die Quelle muss `const` sein und denselben kanonischen Typ wie `T` besitzen. Dies ist keine Wertkonvertierung und führt keine Laufzeit-Typprüfung durch. |

Der Compiler verkettet keine benutzerdefinierten Konvertierungen. Er konvertiert `A` nicht stillschweigend in `B` und dann `B` in `C`, nur weil beide Einzelkonvertierungen existieren.

## Texttypen

`string` und `wstring` sind unterschiedliche Typen und können bei Zuweisung, Vergleich oder Verkettung nicht direkt gemischt werden. Verwenden Sie die expliziten Konvertierungsfunktionen der Standardbibliothek:

```VeroScript
string text = "hello";
wstring wide = to_wstring(text);
string restored = to_string(wide);
```

Verwenden Sie `to_string`, um numerische oder boolesche Werte in Text umzuwandeln, statt sich auf gemischttypige implizite Verkettung zu verlassen.

## Konvertierungskonstruktoren und Konvertierungsoperatoren

Ein Konstruktor mit einem einzelnen Wertparameter kann als Konvertierungskonstruktor verwendet werden, wenn er nicht als `explicit` markiert ist:

```VeroScript
struct Meter
{
	int value;

	Meter(int input)
	{
		value = input;
	}
};

Meter assigned = 7;
```

Markieren Sie den Konstruktor als `explicit`, wenn er nur durch direkte Konstruktion oder ein explizites `cast<T>` aufrufbar sein soll:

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
// UserId invalid = 9; // Compile error.
```

Ein benutzerdefinierter Konvertierungsoperator wie `operator bool()` kann ebenfalls überall dort teilnehmen, wo die Sprache eine benutzerdefinierte Konvertierung zulässt. Setzen Sie solche Operatoren sparsam ein, damit implizite Konvertierungen nachvollziehbar bleiben.

`cast<T>` kann einen passenden benutzerdefinierten Konvertierungsoperator explizit anfordern. `try_cast<T>` ist auf die dokumentierten primitiven, bereichsbezogenen Enum- und Referenz-/Schnittstellenfälle beschränkt; es ruft keine benutzerdefinierten Konstruktoren oder Konvertierungsoperatoren auf.

## `cast<T>`

`cast<T>(value)` fordert eine explizite Konvertierung an. Es unterstützt kompatible numerische Konvertierungen, Konvertierungen in und aus den zugrunde liegenden Ganzzahlen bereichsbezogener Enums, geprüfte Klassen- und Schnittstellen-Referenzkonvertierungen sowie die explizite Konstruktion eines Ziel-Structs oder einer Zielklasse.

```VeroScript
double precise = cast<double>(7);
int narrowed = cast<int>(2.9);

enum class Mode
{
	Idle = 3
};

Mode mode = cast<Mode>(3);
int raw_mode = cast<int>(mode);
```

Bei Klassen- und Schnittstellenreferenzen prüft `cast<T>` die Laufzeitbeziehung, wenn ein Downcast oder Cross-Cast erforderlich ist. Ein fehlgeschlagener geprüfter Referenz-Cast ist ein Laufzeitfehler. Eine Struct-zu-Schnittstelle-Konvertierung nutzt die Schnittstellenrepräsentation des Struct-Werts; eine Klasse-zu-Schnittstelle-Konvertierung bewahrt die gemeinsame Klassenidentität. Ein erfolgreicher Cast zu einem Struct-Wert folgt Wertsemantik.

`cast<T>` entfernt nicht die `const`-Zugriffsfähigkeit. Ist die Quelle `const`, bleibt das Ergebnis `const`-zugreifbar. Verwenden Sie `const_cast<T>` nur für den unten beschriebenen bewussten `const`-Ausbruch.

## Geklammerte Cast-Syntax

`(T)expression` ist eine alternative Schreibweise für `cast<T>(expression)`. Sie verwendet dieselben expliziten Konvertierungsregeln, einschließlich numerischer, bereichsbezogener Enum-, Referenz-/Schnittstellen-, expliziter Konstruktions- und passender benutzerdefinierter Konvertierungsoperator-Fälle:

```VeroScript
double b = 3.75;
int a = (int)b;
int same = cast<int>(b);

int calls = 0;
int touch(double value)
{
	calls += 1;
	return (int)value;
}

int main()
{
	(void)touch(2.75);
	print("a={}, calls={}", a, calls);
	return 0;
}
```

Der Parser erkennt diese Form an der Position eines unären Ausdrucks. Ein einfacher benutzerdefinierter Typname kann mit einem Wertausdruck mehrdeutig sein; bevorzugen Sie daher `cast<T>`, wenn der beabsichtigte Zieltyp nicht offensichtlich ist.

`(void)expression;` ist ein ausschließlich als Anweisung zulässiges explizites Verwerfen des Ergebnisses. Es wertet den Ausdruck genau einmal aus, bewahrt seine Seiteneffekte und Laufzeitfehler und verwirft das Ergebnis. Dasselbe Präfix wird in einem `for`-Initialisierer akzeptiert. Es ist kein Wertausdruck: `(void)expr` kann nicht als Argument, Zuweisungswert, Arithmetikoperand oder verschachtelter Ausdruck verwendet werden. Eine gewöhnliche Anweisung `expression;` hat dasselbe Laufzeitverhalten; das Präfix `(void)` dokumentiert die Absicht, das Ergebnis zu verwerfen.

## `try_cast<T>`

`try_cast<T>(value)` ist das fehlschlagbare Gegenstück für primitive, bereichsbezogene Enum- sowie Referenz-/Schnittstellenkonvertierungen. Sein Ergebnis ist `optional<T>`:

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

Base base = Derived();
optional<Derived> found = try_cast<Derived>(base);
optional<Other> missing = try_cast<Other>(base);

if (found.has_value())
{
	print("derived");
}

if (!missing.has_value())
{
	print("not compatible");
}
```

`try_cast` liefert bei erfolgreicher Konvertierung ein belegtes Optional zurück. Eine fehlgeschlagene geprüfte Referenzkonvertierung liefert ein leeres Optional. Eine Konvertierung einer Nullreferenz ist dennoch eine erfolgreiche Konvertierung in ein nullable Ziel und kann daher ein belegtes Optional mit `nullptr` erzeugen. Numerische Konvertierungen liefern den konvertierten Wert; zum Beispiel enthält `try_cast<int>(2.9)` den Wert `2`.

`try_cast<T>` wählt keinen `explicit`-Konstruktor aus. Verwenden Sie `cast<T>`, wenn eine explizite Konstruktion beabsichtigt ist.

## `const_cast<T>`

`const_cast<T>(value)` ist ein eng begrenzter `const`-Ausbruch. Der Quellausdruck muss `const` sein, und sein kanonischer Typ muss nach Auflösung aller Aliase exakt `T` entsprechen:

```VeroScript
class Counter
{
public:
	int value = 41;
};

int main()
{
	Counter const fixedSlot = Counter();
	const_cast<Counter>(fixedSlot).value = 42;
	print(fixedSlot.value);
	return 0;
}
```

Dieses Beispiel ändert ein Feld des gemeinsam genutzten Klassenobjekts. `const_cast<int>(view)` erzeugt einen skalaren Wert, keine zuweisbare Referenz, daher ist `const_cast<int>(view) = 42` ungültig. Der Cast macht aus einer skalaren Kopie keinen Alias des ursprünglichen Speichers.

Die Operation entfernt lediglich die `const`-Zugriffsfähigkeit zur Kompilierzeit. Sie konvertiert den Wert nicht, ändert nicht seinen Laufzeittyp und führt keinen geprüften Cast durch. Sie entfernt ausschließlich das äußere Slot-`const` (niemals das Objekt-`const` auf `const C`) und eignet sich nur, wenn das zugrunde liegende Handle oder der Wert bewusst in einen veränderlichen Slot kopiert wird.

Die folgenden Formen werden abgewiesen:

```VeroScript
const int number = 1;
// const_cast<double>(number); // The target type must be exactly int.
// const_cast<int>(mutable_value); // The source must be const.
```

## Structs, Klassen, Schnittstellen und Container

Struct-Konvertierungen folgen der Wertsemantik und erzeugen eine Kopie des Struct-Werts. Ein Struct-Feld, das selbst ein gemeinsames Handle ist, behält dennoch die Handle-Semantik dieses Felds. Klassenkonvertierungen bewahren die gemeinsame Objektidentität:

```VeroScript
interface IReadable
{
	virtual int read() const = 0;
};

struct Point : IReadable
{
	int value;
	int read() const override
	{
		return value;
	}
};

Point point = Point();
IReadable readable = point;
```

Die Konvertierung eines Structs in eine Schnittstelle erzeugt die von der Schnittstelle benötigte Wertrepräsentation; die Konvertierung einer Klasse in eine Schnittstelle bewahrt die gemeinsame Identität des Klassenobjekts. Der konkrete Typ muss alle rein virtuellen Methoden implementieren, die die Schnittstelle verlangt.

Element-, Schlüssel- und Werttypen von Containern müssen den Regeln ihrer Deklarationen entsprechen. Eine generische Funktion oder ein generischer Typ kann nur instanziiert werden, wenn die Argumente die deklarierten Constraints erfüllen; ein `where`-Constraint lockert ansonsten keine Konvertierungsregeln.

## Konvertierungen, auf die man sich nicht verlassen sollte

`nullptr` gilt nur für nullable Handle-Typen. Texttypen können nicht über gewöhnliche Zuweisung ausgetauscht werden, und ein Struct-Wert lässt sich nicht mit einem Klassen-Handle austauschen, nur weil ihre Felder ähnlich aussehen. Bevorzugen Sie an Host-Binding- und Schnittstellengrenzen explizite Zieltypen.

## `const_cast<T>`-Grenze ab 0.5.1

In 0.5.1 wurde `readonly<T>` entfernt, und `const_cast<T>` entfernt ausschließlich äußeres Slot-`const` (niemals inneres Pointee-`const` auf `const C`).

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/language-reference/type-conversions.md) · [de-DE](type-conversions.md) · [es-ES](../../es-ES/language-reference/type-conversions.md) · [fr-FR](../../fr-FR/language-reference/type-conversions.md) · [it-IT](../../it-IT/language-reference/type-conversions.md) · [ja-JP](../../ja-JP/language-reference/type-conversions.md) · [ko-KR](../../ko-KR/language-reference/type-conversions.md) · [pt-BR](../../pt-BR/language-reference/type-conversions.md) · [ru-RU](../../ru-RU/language-reference/type-conversions.md) · [zh-CN](../../zh-CN/language-reference/type-conversions.md) · [zh-TW](../../zh-TW/language-reference/type-conversions.md)
