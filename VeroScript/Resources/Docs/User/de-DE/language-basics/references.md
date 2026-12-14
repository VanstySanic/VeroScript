# Referenzen und Referenzsemantik

Eine Referenz ist ein Alias auf einen bestehenden Speicherplatz oder Handle-Slot. Sie erzeugt kein eigenständiges Objekt und besitzt das referenzierte Objekt nicht. VeroScript-Referenzen werden für Parameter, lokale Aliase, Bereichsiteration, Elementzugriff, Referenzrückgaben und Lambda-Referenz-Captures verwendet. Sie sind keine allgemeinen Skript-Zeiger und unterstützen keine Zeigerarithmetik.

## Referenzparameter

Deklarieren Sie Referenzparameter mit einem nachgestellten `&`. Aufrufer übergeben Argumente normalerweise direkt ohne Präfix; der Compiler bindet die Referenz automatisch, wenn der ausgewählte Parameter eine Referenz ist:

```VeroScript
void increment(int& value)
{
	value += 1;
}

int main()
{
	int value = 1;
	increment(value);
	print(value);
	return 0;
}
```

### Explizite Disambiguierung mit `&x`

Sie können an einer Aufrufstelle `&expression` schreiben, um explizit anzugeben, dass das Argument an einen Referenzparameter gebunden werden muss:

- `&x` lehnt Wertparameter sowie temporäre Werte ohne zugrunde liegenden Speicherplatz ab (und gilt nur für Aufrufargumente, nicht für Operatorausdrücke).
- Wenn sowohl eine Wertüberladung `f(T)` als auch eine Referenzüberladung `f(T&)` für denselben exakten Typ existieren, bevorzugt `f(x)` die Wertüberladung `f(T)` (ohne `x` zu ändern), während `f(&x)` eindeutig die Referenzüberladung `f(T&)` auswählt.
- `f(x)` und `f(&x)` binden an denselben zugrunde liegenden Speicherplatz und wählen dieselbe Template-Instanziierung, wenn sie auf dieselbe Deklaration auflösen.

Da gewöhnliche Aufrufe wie `increment(value)` ein `int&` automatisch binden, sollten sich Aufrufer bewusst sein, dass eine Funktion mit `T&` in die Variable des Aufrufers zurückschreiben kann. Enthält eine Überladungsmenge sowohl `f(int&)` als auch `f(double)`, bevorzugt das Übergeben einer `int`-Variable `f(a)` die exakte `int&`-Übereinstimmung gegenüber einer numerischen Konvertierung nach `double`; schreiben Sie `f(cast<double>(a))`, um die Wertüberladung zu erzwingen, ohne `a` zu ändern.

## Schreibgeschützte Referenzen und zweistufiges `const`

Bei Werttypen wie Skalaren und Strukturen ist `const T&` (und `T const&`) eine schreibgeschützte Referenz. Sie kann an eine `const`-Variable, eine veränderbare Variable oder einen temporären bzw. konvertierten Wert binden (wobei ein aufrufgebundener temporärer Speicherplatz entsteht):

```VeroScript
int read_value(const int& value)
{
	return value;
}

int main()
{
	const int value = 42;
	print(read_value(value));
	print(read_value(10 + 5));
	return 0;
}
```

Bei Klassen-Handles (`class C`) gilt `const` unabhängig für das Zielobjekt und den Handle-Speicherplatz:

| Parametertyp | Darf Objektfelder ändern? | Darf Handle-Speicherplatz des Aufrufers umbinden? |
| --- | --- | --- |
| `C&` | Ja | Ja |
| `C const&` | Ja | Nein |
| `const C&` | Nein | Ja |
| `const C const&` | Nein | Nein |

Wird ein veränderbares Handle `C` an `const C const&` übergeben, konvertiert der Compiler das Handle einmalig in einen aufrufgebundenen, schreibgeschützten temporären Speicherplatz, statt den veränderbaren Handle-Speicherplatz des Aufrufers direkt auszuleihen (konsistent mit der lokalen Initialisierung von `const C const&`). Änderungen am ursprünglichen Objekt über ein anderes veränderbares Handle bleiben weiterhin sichtbar, während das Umbinden der ursprünglichen `C`-Variable des Aufrufers den Parameter während des Aufrufs nicht umlenkt. Die Übergabe einer `const C`-Variable leiht den ursprünglichen Speicherplatz direkt aus.

Eine veränderbare Referenz kann nicht an ein `const`-Objekt oder eine `const`-Referenzrückgabe binden. Bevorzugen Sie `const T&` (oder `const C const&`), wenn eine Funktion ein Objekt lediglich auslesen muss.

### Migration von der `ref`-Syntax aus 0.6.1

Das Schlüsselwort `ref` und die Aufrufmarkierung `ref x` wurden in 0.7.1 entfernt. Aktualisieren Sie Deklarationen und Aufrufe wie folgt:

| 0.6.1-Syntax | 0.7.1-Ersatz | Hinweise |
| --- | --- | --- |
| `ref T` (Werttyp oder Klasse) | `T&` | Veränderbare Speicherplatz-Referenz. |
| `const ref T` (Skalar / Struktur) | `const T&` | Schreibgeschützte Wertreferenz. |
| `const ref C` (Klassen-Handle) | `C const&` | **Achtung:** In 0.6.1 fixierte `const ref C` den Handle-Speicherplatz, während das `C`-Objekt veränderbar blieb. Verwenden Sie `const C const&` nur, wenn sowohl Objekt als auch Speicherplatz schreibgeschützt sein sollen. |
| `f(ref x)` | `f(x)` oder `f(&x)` | Automatisches Binden `f(x)` ist der Standard; verwenden Sie `f(&x)`, wenn explizite Disambiguierung gewünscht ist. |
| `catch (ref E e)` | `catch (E& e)` | Referenz-Ausnahmebindung. |

## Lokale Referenzaliase

Eine lokale Variable kann als Alias auf ein bestehendes Objekt deklariert werden:

```VeroScript
int main()
{
	int value = 1;
	int& alias = value;
	const int& view = value;

	alias = 2;
	print(view);
	return 0;
}
```

Sowohl `alias` als auch `view` verweisen auf den Speicherplatz von `value`. Eine Referenzvariable wird kein eigenständiges Objekt und kopiert ihr Ziel nicht.

## Referenzen in der Bereichsiteration

Eine normale Bereichsvariable erhält einen Elementwert. Bei Werttypen wie Strukturen schreibt das Ändern der Schleifenvariable nicht in den ursprünglichen Container zurück:

```VeroScript
for (Point point : points)
{
	point.x = 0;
}
```

Verwenden Sie `T&`, um die Schleifenvariable zu einem Alias auf das ursprüngliche Element zu machen:

```VeroScript
for (Point& point : points)
{
	point.x = 0;
}
```

Arrays, native Arrays fester Größe, Deques und Map-Werte unterstützen Referenz-Bereichsiteration. Verwenden Sie `const T&` für eine schreibgeschützte Sammlung.

Wenn eine Map-Iteration sowohl Schlüssel als auch Wert benötigt, verwenden Sie `pair<K, V>&`; wenn nur der Wert benötigt wird, iterieren Sie über `V&`:

```VeroScript
for (pair<string, int>& entry : counts)
{
	entry.second += 1;
}
```

## Elementreferenzen

Ein Array- oder Map-Element kann direkt als Referenzargument übergeben werden:

```VeroScript
void bump(int& value)
{
	value += 1;
}

bump(values[0]);
bump(counts["total"]);
```

Eine Elementreferenz kopiert das Element nicht, sodass darüber vorgenommene Änderungen nach dem Aufruf im ursprünglichen Container bestehen bleiben. Verschachtelte Felder und Elementpfade können ebenfalls Referenzen erzeugen, solange jedes Objekt entlang des Pfades gültig bleibt.

## Referenzrückgaben

Eine Funktion kann eine veränderbare oder schreibgeschützte Referenz zurückgeben. Ein Ausdruck, der eine Referenz zurückgibt, bleibt ein zuweisbarer L-Wert und kann inkrementiert oder an eine weitere Referenz gebunden werden:

```VeroScript
int Counter = 1;
array<int> Values = array<int>();

int& counter_ref()
{
	return Counter;
}

int& first_value()
{
	return Values[0];
}

const int& read_counter()
{
	return Counter;
}

int main()
{
	Values.push(40);
	counter_ref() += 4;
	first_value() += 2;
	print(read_counter());
	return 0;
}
```

Eine Referenzrückgabe muss auf Speicher verweisen, der gültig bleibt. Sie darf eine globale Variable, ein Containerelement, ein Objektfeld oder eine bestehende Referenz zurückgeben; sie darf keine gewöhnliche funktionslokale Variable zurückgeben, deren Stack-Speicher mit der Funktion endet. Eine veränderbare Referenz kann nicht an eine `const`-Referenzrückgabe binden.

Eine Klassen-Handle-Variable kann ebenfalls über eine Referenzrückgabe umgebunden werden: Die Referenz verweist auf den Handle-Speicherplatz statt ein neues Objekt zu kopieren. Dies unterscheidet sich vom Verhalten der gemeinsamen Identität der Klasse selbst und sollte in einer API explizit dokumentiert werden.

## Referenzen und Funktionstypen

Die Referenzrichtung ist Teil eines Funktionstyps. Funktionswerte und Lambdas können `int&` oder `const int&` verwenden; Aufrufe binden Referenzargumente automatisch (oder akzeptieren explizites `&value` zur Disambiguierung):

```VeroScript
void add_one(int& value)
{
	value += 1;
}

int main()
{
	function(int&) -> void mutate = add_one;
	int value = 3;
	mutate(value);
	print(value);
	return 0;
}
```

## Überladungsrangfolge mit Referenzen

Sind mehrere Überladungen geeignet, vergleicht der Compiler die Argumente paarweise mittels Pareto-Dominanz: Ein Kandidat gewinnt, wenn er bei keinem Parameter schlechter und bei mindestens einem Parameter strikt besser ist.

- **Einzelparameter desselben Typs**: Wenn `f(T)` und `f(T&)` (oder `f(const T&)`) bei einem einzelnen Argument `x` gleichermaßen exakt passen, bevorzugt `f(x)` die Wertüberladung `f(T)` (und ein temporärer Wert bevorzugt entsprechend `f(T)` gegenüber `f(const T&)`); übergeben Sie `f(&x)`, um `f(T&)` zu wählen und nach `x` zurückzuschreiben. Existieren nur `f(T&)` und `f(const T&)`, bevorzugt ein veränderbarer L-Wert `f(T&)` und ein schreibgeschützter L-Wert `f(const T&)`. Eine exakte `T&`-Übereinstimmung schlägt weiterhin eine implizite numerische Konvertierung (beispielsweise schlägt `f(int&)` ein `f(double)` für eine `int`-Variable).
- **Echte Mehrparameter-Mehrdeutigkeit**: Begünstigen verschiedene Parameter unterschiedliche Kandidaten (beispielsweise `f(int, int&)` gegen `f(int&, int)` beim Aufruf `f(a, b)`), dominiert keiner der Kandidaten und der Aufruf ist echt mehrdeutig. Verwenden Sie `f(a, &b)` oder `f(&a, b)`, um die gewünschte Überladung auszuwählen.
- **Operatorausdrücke**: Explizites `&x` ist ausschließlich eine Aufrufargument-Markierung und wird niemals in Operatorausdrücken (`a + b`, `a[i]`) verwendet.

```VeroScript
int pick(int value) { return 1; }
int pick(int& value) { value = 8; return 2; }

int main()
{
	int x = 3;
	assert(pick(x) == 1 && x == 3);
	assert(pick(&x) == 2 && x == 8);
	return 0;
}
```

## Einschränkungen und Lebensdauer

- Veränderbare Referenzparameter können keine Standardwerte besitzen. Schreibgeschützte Referenzparameter dürfen unterstützte Literal-Standardwerte verwenden, die aufruferseitige temporäre Werte binden. Referenzparameter können nicht variadisch sein.
- Referenzen besitzen keine Objekte, unterstützen keine Zeigerarithmetik und verlängern nicht automatisch die Lebensdauer gewöhnlicher Objekte.
- `T&`, `T const&`, `const T&` und `const T const&` beeinflussen Funktionstypen, Überladungen und Bindungsprüfungen.
- Ein an eine schreibgeschützte Referenz gebundener temporärer Wert lebt für die gesamte Dauer des umschließenden Aufrufs; das Zurückgeben oder Erfassen (Capture) einer Referenz auf einen temporären Wert wird abgelehnt.
- Eine gewöhnliche Referenz muss verwendet werden, solange ihr Zielspeicher gültig bleibt.
- Lambda-Referenz-Captures verwenden verwaltete gemeinsam genutzte Referenzzellen, sodass eine Closure die Funktion, die sie erzeugt hat, sicher überleben kann; siehe [Lambdas und Funktionswerte](lambdas.md).

Ausführbare Referenzbeispiele sind im [Beispielindex](../examples.md) aufgeführt.

Eine Containerelement-Referenz leiht den ursprünglichen Container und Eintrag aus. Das Umbinden der Containervariable lenkt sie nicht um. Direkte Zuweisung an Ort und Stelle, Anhängen am Ende und unverwandtes Einfügen in Maps bewahren das Ziel; ein abgelaufener Eintrag oder eine von einem anderen Element belegte Position erzeugt eine Diagnose wegen ungültiger Referenz. Verwaltete Referenzrückgaben und Lambda-Captures behalten ihre bestehenden Lebensdauerregeln bei.

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/language-basics/references.md) · [de-DE](references.md) · [es-ES](../../es-ES/language-basics/references.md) · [fr-FR](../../fr-FR/language-basics/references.md) · [it-IT](../../it-IT/language-basics/references.md) · [ja-JP](../../ja-JP/language-basics/references.md) · [ko-KR](../../ko-KR/language-basics/references.md) · [pt-BR](../../pt-BR/language-basics/references.md) · [ru-RU](../../ru-RU/language-basics/references.md) · [zh-CN](../../zh-CN/language-basics/references.md) · [zh-TW](../../zh-TW/language-basics/references.md)
