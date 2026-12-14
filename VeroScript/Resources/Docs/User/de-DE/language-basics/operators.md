# Operatoren

Operatoren berechnen, vergleichen, kombinieren oder ändern Ausdruckswerte. VeroScript unterstützt arithmetische, Vergleichs-, logische, bitweise, Zuweisungs-, Indizierungs-, Memberzugriffs- und bedingte Operatoren.

## Operatorkategorien

| Kategorie | Operatoren |
| --- | --- |
| Arithmetisch | `+`, `-`, `*`, `/`, `%` |
| Vergleich | `==`, `!=`, `<`, `>`, `<=`, `>=`, `in` |
| Logisch | `!`, `&&`, `||` |
| Bitweise | `&`, `|`, `^`, `<<`, `>>` |
| Zuweisung | `=`, `+=`, `-=`, `*=`, `/=`, `%=`, `&=`, `|=`, `^=`, `<<=`, `>>=` |
| Inkrement/Dekrement | `++`, `--` |
| Bedingt | `condition ? when_true : when_false` |
| Zugriff | `.`, `::`, `[]`, `()` |

## Vorrang und Assoziativität

Die folgenden Stufen sind von niedrigstem zu höchstem Vorrang geordnet:

| Stufe | Operatoren | Assoziativität |
| --- | --- | --- |
| Zuweisung | `=`, `+=`, `-=`, `*=`, `/=`, `%=`, `&=`, `|=`, `^=`, `<<=`, `>>=` | rechts |
| Bedingt | `?:` | rechts |
| Logisches ODER | `||` | links |
| Logisches UND | `&&` | links |
| Bitweises ODER | `|` | links |
| Bitweises XOR | `^` | links |
| Bitweises UND | `&` | links |
| Vergleich | `==`, `!=`, `<`, `>`, `<=`, `>=`, `in` | links |
| Bitverschiebung | `<<`, `>>` | links |
| Additiv | `+`, `-` | links |
| Multiplikativ | `*`, `/`, `%` | links |
| Präfix | `!`, `~`, unäres `+`/`-`, Präfix `++`/`--`, `new`, `delete`, Casts und `&` (explizite Referenzargument-Markierung) | rechts |
| Postfix/Zugriff | Aufrufe `()`, Indizierung `[]`, `.`, `::`, Postfix `++`/`--` | links |

`&&` und `||` werten zuerst ihren linken Operanden aus und führen Kurzschlussauswertung durch. `?:` wertet zuerst seine Bedingung aus und anschließend genau einen Zweig. Außerhalb dieser Garantien sollten Sie sich nicht auf die relative Auswertungsreihenfolge von Operanden oder Funktionsargumenten verlassen, wenn Nebeneffekte eine Rolle spielen; teilen Sie solche Arbeit in getrennte Anweisungen auf. Operatorüberladung ändert niemals Vorrang oder Assoziativität. VeroScript kennt keinen allgemeinen Komma-Operator; kommagetrennte Ausdrücke werden nur in der Initialisierer- und Iterationsklausel einer klassischen `for`-Schleife unterstützt.

Operatoren besitzen sprachdefinierte Vorrang- und Assoziativitätsregeln. Verwenden Sie Klammern, um die Berechnungsreihenfolge explizit zu machen:

```VeroScript
int result = (a + b) * c;
bool valid = (value >= minimum) && (value <= maximum);
```

## Arithmetische Operatoren

`+`, `-`, `*`, `/` und `%` führen numerische Operationen aus. `+` kann außerdem Werte desselben Texttyps verketten:

```VeroScript
int total = 10 + 2;
int remainder = total % 3;
string message = "value: " + to_string(total);
```

`string` und `wstring` können nicht direkt miteinander verkettet werden.

## Vergleichs- und logische Operatoren

Vergleichsoperatoren liefern Wahrheitswerte. Der Mitgliedschaftsoperator `in` prüft, ob ein Wert in einem Set (`set`, `multiset`, `ordered_multiset`) enthalten ist oder ob ein Schlüssel in einer Map (`map`, `multimap`, `ordered_map`, `ordered_multimap`) existiert. Gewöhnliche Arrays (`array<T>` und feste Arrays) werden von `in` abgelehnt. Logische Operatoren kombinieren boolesche Ausdrücke:

```VeroScript
bool in_range = value >= 0 && value <= 100;
bool invalid = value < 0 || value > 100;
bool enabled = !disabled;
bool has_key = "timeout" in settings;
```

Da Gleichheits- (`==`, `!=`) und Vergleichsoperatoren (`<`, `>`, `<=`, `>=`) dieselbe linksassoziative Vorrangstufe teilen, klammern Sie gemischte Vergleiche explizit: `1 < 2 == true` wird als `(1 < 2) == true` ausgewertet (`true`, und Editoren geben einen Gruppierungshinweis aus), während `true == 1 < 2` als `(true == 1) < 2` geparst wird und ein Kompilierzeit-Typfehler ist; schreiben Sie stattdessen `true == (1 < 2)`.

## Zuweisungsoperatoren

`=` führt eine gewöhnliche Zuweisung aus. Verbundzuweisungen kombinieren eine Operation mit einer Zuweisung:

```VeroScript
value = 10;
value += 2;
value *= 3;
```

Beide Seiten einer Zuweisung müssen die Konvertierungsregeln der Sprache erfüllen. Eine Zuweisung ändert den statischen Typ der linken Variable nicht. Verbundzuweisungen (`+=`, `-=` usw.) sowie Präfix-/Postfix-`++`/`--` konvertieren den aktualisierten Wert und schreiben ihn im deklarierten Typ des Ziel-Speicherplatzes zurück (beispielsweise behalten `int8`- oder `uint16`-Speicherplätze ihre deklarierte Skalarbreite und Vorzeichenbehaftetheit, statt den Speicherplatz zu erweitern).

## Zugriffsoperatoren

Der Indizierungsoperator `[]` greift auf ein Array- oder Containerelement zu. `.` und `::` sind entsprechend der Entität auf der linken Seite strikt getrennt:

- Verwenden Sie `.` für Wert- und Instanzausdrücke: Instanzfelder, Instanzmethoden und statische Member, auf die über eine Instanz zugegriffen wird (`obj.static_member`).
- Verwenden Sie `::` für Gültigkeitsbereichs- und Typ-Entitäten: Namensräume (`std::print`, `Math::add`), statische Member auf einem Typ (`Counter::total`), verschachtelte Typen, Aufzählungswerte (`Color::Red`), `Super::member` und explizite Aufrufe von Vorfahrenmethoden (`obj.Base::value()`).

```VeroScript
int first = values[0];
point.x = 10;
Color color = Color::Red;
```

Die Verwendung von `.` auf einem Namensraum, Typ, einer Aufzählung oder `Super` (wie `std.print`, `Color.Red`, `Counter.total` oder `Super.value()`) oder die Verwendung von `::` auf einem gewöhnlichen Instanzausdruck (wie `point::x`) ist ein Kompilierfehler. Ein führendes `::` beginnt die Suche im globalen Stamm-Gültigkeitsbereich (zum Beispiel `::std::print` oder `::Math::add`) und fällt nicht auf den aktuellen Namensraum, lokale Aliase oder `using namespace`-Direktiven zurück.

## Operatorüberladung

Benutzerdefinierte Typen können Operatormethoden deklarieren, damit der Typ an ausgewählten Operationen teilnimmt. Eine Überladung muss die Parameter- und Rückgabetyp-Regeln des Compilers erfüllen; überladen Sie einen Operator nicht mit einer für den Typ überraschenden Bedeutung.

Ein Member-Operator verwendet das aktuelle Objekt als impliziten linken Operanden. Eine Nicht-Member-Operatorfunktion kann ihre Operanden explizit deklarieren:

```VeroScript
class Vec
{
public:
	int x;

	Vec(int value)
	{
		x = value;
	}

	Vec operator+(Vec other)
	{
		return Vec(x + other.x);
	}

	void operator+=(Vec other)
	{
		x = x + other.x;
	}

	bool operator==(Vec other)
	{
		return x == other.x;
	}

	int operator[](int index)
	{
		return x + index;
	}
};

Vec operator+(int value, Vec vector)
{
	return Vec(value + vector.x);
}

Vec sum = Vec(3) + Vec(4);
Vec shifted = 1 + Vec(2);
int item = sum[0];
```

Operatorüberladungen können binäre und unäre Operationen, Verbundzuweisungen, Indizierung und Funktionsaufrufsyntax abdecken. Ein Typ kann auch einen Konvertierungsoperator wie `bool operator bool()` deklarieren, damit ein Objekt explizit in einen Wahrheitswert konvertiert werden kann:

```VeroScript
class Token
{
public:
	int value = 42;
	bool operator bool()
	{
		return value != 0;
	}
};

int main()
{
	Token token = Token();
	bool available = token;
	print(available);
	return 0;
}
```

Eingebaute boolesche `&&` und `||` bleiben stets kurzschließend; benutzerdefinierte Überladungen ersetzen sie nicht. Ein benutzerdefinierter Operatorkandidat wird nur in Betracht gezogen, wenn mindestens ein Operand zu einem überladbaren Benutzer- oder Host-Typ gehört, sodass ein Operator, der die Konvertierung zweier primitiver Operanden erfordern würde, nicht ausgewählt wird.

Einige Vergleichsformen können gespiegeltes Verhalten aus einem deklarierten Basisoperator ableiten, etwa mithilfe von `operator<` für die umgekehrte Richtung. Deklarieren Sie bevorzugt Operatoren, die die Semantik des Typs direkt ausdrücken, und halten Sie überladene Operatoren im Einklang mit ihrer vertrauten Bedeutung.

## Referenzen in Operatorüberladungen

Operator-Operanden und gewöhnliche Aufrufe binden Referenzparameter beide automatisch: `a + b` und `a[i]` verwenden nicht die Funktionsaufruf-Argumentmarkierung `&x` (die ausschließlich für Funktions-, Methoden- und Konstruktoraufrufe gilt, nicht für Operatorausdrücke). `T&` akzeptiert beschreibbaren Speicher desselben kanonischen Typs (nach Alias-Normalisierung); es lehnt konstante Objekte, temporäre Werte und numerische Konvertierungen ab. `const T&` akzeptiert schreibgeschützten Speicher sowie konvertierte temporäre Werte.

Wenn Überladungskandidaten denselben exakten Operandentyp an einer einzelnen Parameter-/Operandenposition haben, wird ein Wertkandidat gegenüber einem Referenzkandidaten bevorzugt (und zwischen `T&` und `const T&` allein bevorzugt ein veränderbarer L-Wert `T&`, während ein schreibgeschützter L-Wert `const T&` bevorzugt). Wenn mehrere Operanden jeweils einen anderen Kandidaten begünstigen (beispielsweise ist ein Kandidat beim linken Operanden besser und ein anderer beim rechten Operanden), dominiert keiner der Kandidaten und der Compiler lehnt den Ausdruck als echt mehrdeutig ab.

Ein Operator, der `T&` zurückgibt, kann als Zuweisungsziel oder lokaler Alias verwendet werden. Ein `const T&`-Ergebnis ist schreibgeschützt. Konstantheit des Empfängers und Member-Zugriffsbeschränkungen gelten auch für überladene Operatoren. Lebensdauerprüfungen für Referenzrückgaben gelten weiterhin; `return this` verweist auf das aktuelle Objekt-Handle.

Präfix-Inkrement/-Dekrement verwendet keine expliziten Memberparameter; Postfix verwendet ein per Wert übergebenes `int`-Tag. Eine freie Präfix-Überladung nimmt den Operanden entgegen, eine freie Postfix-Überladung den Operanden plus das Tag. Eine explizite Überladung legt ihren Rückgabewert fest: Eine `void`-Verbundzuweisung kann nicht als Objektwert verwendet werden, und ein Nicht-`void`-Ergebnis wird nicht automatisch an das Ziel zurückzugewiesen.

`operator()` akzeptiert Standardargumente und die typisierten variadischen Parameter der Sprache. Andere Operatoren können beides nicht verwenden. Member-`operator=` nimmt einen Parameter entgegen; freies `operator=` wird abgelehnt. Deklarationsinitialisierung behält ihr bestehendes Initialisierungsverhalten bei.

Nur `operator()` und `operator[]` dürfen als `static` deklariert werden. Geerbte Operatoren verwenden die generischen Argumente ihres deklarierenden Typs. Statische Felder und globale Namensraumvariablen können Referenzparameter binden; ein Feld einer temporären Struktur kann keine veränderbare Referenz binden.

Diese Regeln erweitern das bestehende Operatormodell von VeroScript. Freies `operator[]`/`operator()`, gespiegelte Vergleiche und synthetisierte Verbundzuweisungen bleiben Spracherweiterungen. Klassen-Handles und Strukturwerte behalten die VeroScript-Semantik bei; dies ist keine vollständige C++-Unterstützung für Zeiger, R-Wert-Referenzen oder Move-Semantik.

Die Beispiele in diesem Abschnitt richten sich an die VM-, Mixed- und JIT-Ausführungsbackends. Quellcode-AOT-Exporter haben separate Fähigkeitsgrenzen: Die neuen Referenz-Operator-Kombinationen, Zuweisungsüberladungen, Postfix-Tags sowie aufrufbare Standard-/Restparameter werden noch nicht exportiert und ausdrücklich abgelehnt.

```VeroScript
class Cell
{
public:
	int value = 0;
	int& operator[](int index)
	{
		return value;
	}
	const int& operator[](int index) const { return value; }
	void operator()(int& target, const int& delta = 1) const { target += delta; }
	Cell& operator=(const int& next)
	{
		value = next;
		return this;
	}
	Cell& operator++()
	{
		value++;
		return this;
	}
	Cell operator++(int tag)
	{
		Cell old = Cell();
		old.value = value;
		value++;
		return old;
	}
};

void main()
{
	Cell cell = Cell();
	cell[0] = 3;
	cell[0] += 2;
	int number = 4;
	cell(number);             // number == 5
	cell(number, 2);          // number == 7
	print((cell++).value);    // 5
	print((++cell).value);    // 7
	(cell = 9)[0] = 10;
	const Cell view = cell;
	print(view[0]);           // 10
}
```

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/language-basics/operators.md) · [de-DE](operators.md) · [es-ES](../../es-ES/language-basics/operators.md) · [fr-FR](../../fr-FR/language-basics/operators.md) · [it-IT](../../it-IT/language-basics/operators.md) · [ja-JP](../../ja-JP/language-basics/operators.md) · [ko-KR](../../ko-KR/language-basics/operators.md) · [pt-BR](../../pt-BR/language-basics/operators.md) · [ru-RU](../../ru-RU/language-basics/operators.md) · [zh-CN](../../zh-CN/language-basics/operators.md) · [zh-TW](../../zh-TW/language-basics/operators.md)
