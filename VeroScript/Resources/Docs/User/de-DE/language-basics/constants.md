# Konstanten

Eine Konstante ist eine Variable oder ein Member, das über seinen deklarierten Namen nicht geändert werden kann. VeroScript verwendet `const` für Konstanten.

`const` bietet schreibgeschützten Zugriff; es erfordert keine Initialisierung zur Kompilierzeit. Verwenden Sie [constexpr](../language-reference/constexpr.md), wenn ein unterstützter skalarer Wert bereits während der Kompilierung bekannt sein muss.

## Konstante Variablen

`const` kann für lokale Variablen und Variablen auf Modulebene verwendet werden. Eine Konstante muss bei ihrer Deklaration initialisiert werden:

```VeroScript
const int max_count = 100;

int main()
{
	const string product_name = "VeroScript";
	print(product_name);
}
```

Nach der Initialisierung kann einer Konstanten über diesen Namen kein neuer Wert zugewiesen werden:

```VeroScript
const int limit = 10;
// limit = 20; // Compile error.
```

Die Konstante behält den in ihrer Deklaration angegebenen Typ. `const` konvertiert den Wert nicht und ändert auch nicht seinen Gültigkeitsbereich.

## Konstante Member

Eine Struktur oder Klasse kann ein konstantes Feld deklarieren:

```VeroScript
class Settings
{
public:
	const int version = 1;
};
```

Ein nicht-statisches Feld (mit oder ohne Deklarations-Standardinitialisierer) kann in der Konstruktor-Initialisiererliste initialisiert oder überschrieben werden:

```VeroScript
struct Settings
{
	const int version = 1;

	Settings()
	{
	}

	Settings(int initial_version)
		: version(initial_version)
	{
	}
};

int main()
{
	Settings a = Settings();
	Settings b = Settings(7);
	assert(a.version == 1 && b.version == 7);
	return 0;
}
```

Die Liste darf nur direkte Instanzfelder benennen. Direkte Basiseinträge in der Konstruktor-Initialisiererliste werden zuerst ausgeführt; Feldeinträge in dieser Liste folgen danach in der Reihenfolge der Felddeklaration, noch vor dem Konstruktorrumpf. Wenn eine Konstruktor-Initialisiererliste ein Feld explizit initialisiert, das auch einen Deklarations-Standardwert besitzt (mittels `x(expr)`, `x{expr}`, `x()` oder `x{}`), wird der Deklarations-Standardwert übersprungen (0-mal ausgewertet); ausgelassene Felder verwenden weiterhin ihre Deklarations-Standardwerte. Ein Feld darf in derselben Initialisiererliste nicht doppelt vorkommen. Zuweisungen im Konstruktorrumpf bleiben gewöhnliche Zuweisungen und können ein `const`-Feld daher nicht ändern.

## Zweistufiges `const` und Wrapper-Berechtigungen

Bei Werttypen (Skalare und Structs) sind Präfix-`const T` und Postfix-`T const` äquivalent. Bei Klassen-Handles (`class C`) und gemeinsam genutzten Wrappern (`shared<T>` / `handle<T>`) steuern äußeres `const` und inneres `const` unterschiedliche Berechtigungen:

| Deklaration | Slot/Wrapper neu bindbar? | Zielobjekt/Payload änderbar? | Hinweise |
| --- | --- | --- | --- |
| `C` | Ja | Ja | Veränderbarer Handle-Slot und veränderbares Objekt. |
| `const C` | Ja | Nein | Handle-Slot kann neu gebunden werden; Zielobjekt ist schreibgeschützt. |
| `C const` | Nein | Ja | Handle-Slot ist fest; Zielobjekt bleibt veränderbar. |
| `const C const` | Nein | Nein | Sowohl Handle-Slot als auch Zielobjekt sind schreibgeschützt. |
| `const shared<int>` | Nein | Nein | Wrapper-Slot ist schreibgeschützt; die Ganzzahl-Payload kann über diesen Pfad nicht verändert werden. |
| `const shared<C>` (oder `const handle<C>`) | Nein | Ja | Wrapper-Slot kann nicht an eine andere Payload neu gebunden werden, während das veränderbare `C`-Objekt darin beschreibbar bleibt. |
| `shared<const C>` (oder `handle<const C>`) | Ja | Nein | Wrapper-Slot kann neu gebunden werden, während das referenzierte `C`-Objekt schreibgeschützt ist. |
| `const shared<const C>` | Nein | Nein | Sowohl Wrapper-Slot als auch referenziertes `C`-Objekt sind schreibgeschützt. |

Wrapper-Typen leiten Feldzugriffe nicht implizit weiter; greifen Sie über `.value.field` oder `.get().field` auf Felder zu (Methoden werden wie dokumentiert weitergeleitet).

## `const`-Memberfunktionen

Eine Memberfunktion kann `const` hinter ihrer Parameterliste tragen, um anzugeben, dass sie den veränderbaren Zustand des aktuellen Objekts nicht ändern darf:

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
```

Konstante Memberfunktionen eignen sich für Abfragen. Ob eine Memberfunktion aufgerufen werden darf, hängt von der Konstantheit des Objekts und dem `const`-Qualifizierer der Funktion ab.

### Die `mutable`-Ausnahme

Ein nicht-statisches Instanzfeld darf mit `mutable` markiert werden, wenn es Implementierungszustand darstellt, den eine `const`-Abfrage aktualisieren darf – am häufigsten ein Cache:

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

Diese Ausnahme gilt ausschließlich für das markierte Feld. Sie macht ein konstantes Objekt weder allgemein beschreibbar noch macht sie nebenläufige Zugriffe sicher. Ein `mutable`-Feld darf nicht gleichzeitig `const`, `static` oder ein Referenzfeld sein.

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/language-basics/constants.md) · [de-DE](constants.md) · [es-ES](../../es-ES/language-basics/constants.md) · [fr-FR](../../fr-FR/language-basics/constants.md) · [it-IT](../../it-IT/language-basics/constants.md) · [ja-JP](../../ja-JP/language-basics/constants.md) · [ko-KR](../../ko-KR/language-basics/constants.md) · [pt-BR](../../pt-BR/language-basics/constants.md) · [ru-RU](../../ru-RU/language-basics/constants.md) · [zh-CN](../../zh-CN/language-basics/constants.md) · [zh-TW](../../zh-TW/language-basics/constants.md)
