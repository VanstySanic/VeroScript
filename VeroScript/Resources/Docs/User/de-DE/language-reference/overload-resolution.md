# Überladungsauflösung

Wenn sich mehrere Funktionen, Methoden oder Operatoren denselben Namen in einem Gültigkeitsbereich teilen, wählt der Compiler anhand des Aufrufkontexts genau einen aufrufbaren Kandidaten aus.

## Kandidatenfunktionen

Die Überladungsauflösung sammelt zunächst Kandidaten nach Name und Aufrufform und prüft dann:

- ob die Anzahl der Argumente passt;
- ob die Argumenttypen die Konvertierungsregeln der Parameter erfüllen;
- ob Referenzbindungsregeln (`T&`, `const T&` und optionale explizite `&x`-Markierungen) erfüllt sind;
- ob generische Typ-/Wertargumente abgeleitet werden können und alle `where`-, Concept-Kurzform- und nachgestellten `requires`-Constraints gelten;
- ob Standardargumente ausgelassene hintere Positionen füllen können.

Der Rückgabetyp allein reicht normalerweise nicht aus, um gleichnamige Überladungen zu unterscheiden:

```VeroScript
int parse(int value)
{
	return value;
}

string parse(string value)
{
	return value;
}
```

Werden Argumente übergeben, wählt der Compiler den am besten passenden Kandidaten anhand ihrer Typen und verfügbaren Konvertierungen. Passt kein Kandidat oder passen mehrere Kandidaten gleich gut, meldet die Kompilierung eine Diagnose.

Implizite Konvertierungen werden beim Kandidatenabgleich berücksichtigt, darunter kompatible numerische Konvertierungen und nicht mit `explicit` markierte Einzelwert-Konvertierungskonstruktoren. Ein `explicit`-Konstruktor ist kein Kandidat für eine gewöhnliche Zuweisung oder Argumentkonvertierung; fordern Sie ihn durch direkte Konstruktion oder `cast<T>` an. Der Compiler verkettet nicht mehrere benutzerdefinierte Konvertierungen.

## Referenzparameter

Gewöhnliche Aufrufe binden Referenzparameter automatisch; ein explizites `&x`-Argument erfordert einen Referenzparameter und weist Wertparameter oder temporäre Werte ab:

```VeroScript
void update(int& value)
{
	value = value + 1;
}

void update(const int& value)
{
	print(value);
}

int number = 1;
update(number); // selects int& (writable lvalue prefers T& over const T&)
```

Mehrere zulässige Überladungen werden paarweise per Pareto-Dominanz verglichen: Ein Kandidat gewinnt, wenn er bei keinem Parameter schlechter und bei mindestens einem strikt besser ist:

- **Einzelparameter desselben Typs bevorzugt Wertübergabe**: Wenn `f(T)` und `f(T&)` (oder `f(const T&)`) bei einem einzelnen Parameter gleichermaßen exakt passen, wählt `f(x)` die Wertüberladung `f(T)` (und ein temporärer Wert bevorzugt entsprechend `f(T)` gegenüber `f(const T&)`); schreiben Sie `f(&x)`, um `f(T&)` auszuwählen. Sind nur `f(T&)` und `f(const T&)` zulässig, bevorzugt ein veränderbarer L-Wert `f(T&)` und ein schreibgeschützter L-Wert `f(const T&)`. Beide schlagen implizite numerische Konvertierungen (so gewinnt etwa `f(int&)` gegen `f(double)` für eine `int`-Variable `a`; schreiben Sie `f(cast<double>(a))`, um `f(double)` zu wählen).
- **Echte Mehrparameter-Mehrdeutigkeit**: Begünstigen verschiedene Parameter unterschiedliche Kandidaten (beispielsweise `f(int, int&)` gegen `f(int&, int)` beim Aufruf `f(a, b)`), dominiert keiner der Kandidaten über alle Parameter hinweg und der Aufruf wird als echt mehrdeutig abgelehnt; disambiguieren Sie mit `f(a, &b)` oder `f(&a, b)`.
- **Aufrufstellen-`&x` gilt nicht für Operatoren**: Explizites `&x` ist ausschließlich eine Aufrufargument-Markierung für Funktionen, Methoden und Konstruktoren, niemals für Operatorausdrücke (`a + b`, `a[i]`).

## Generische Überladungen

Ein generischer Kandidat ist nur zulässig, wenn seine Typargumente bestimmt werden können, seine Constraints gelten und seine Parameter die Argumente annehmen können:

```VeroScript
T identity<T>(T value)
{
	return value;
}

int number = identity(42);
string text = identity<string>("text");
```

Geben Sie explizite Typargumente an oder passen Sie die Parameter an, wenn die Typableitung mehrdeutig ist.

## Operatorüberladungen

Operatorüberladungen folgen denselben Pareto-Regeln für den Kandidatenabgleich (einschließlich Wertpräferenz bei einem einzelnen Operanden gegenüber echter Mehrdeutigkeit bei mehreren Operanden, wenn Operanden verschiedene Kandidaten begünstigen), jedoch ohne die Aufrufstellen-Markierung `&x`. Ein Member-Operator schließt das implizite aktuelle Objekt ein, während ein Nicht-Member-Operator explizite Operanden verwendet; seine Parameter- und Rückgabetypen müssen den Implementierungsregeln des Operators genügen. Siehe [Operatoren](../language-basics/operators.md) für Deklarationen.

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/language-reference/overload-resolution.md) · [de-DE](overload-resolution.md) · [es-ES](../../es-ES/language-reference/overload-resolution.md) · [fr-FR](../../fr-FR/language-reference/overload-resolution.md) · [it-IT](../../it-IT/language-reference/overload-resolution.md) · [ja-JP](../../ja-JP/language-reference/overload-resolution.md) · [ko-KR](../../ko-KR/language-reference/overload-resolution.md) · [pt-BR](../../pt-BR/language-reference/overload-resolution.md) · [ru-RU](../../ru-RU/language-reference/overload-resolution.md) · [zh-CN](../../zh-CN/language-reference/overload-resolution.md) · [zh-TW](../../zh-TW/language-reference/overload-resolution.md)
