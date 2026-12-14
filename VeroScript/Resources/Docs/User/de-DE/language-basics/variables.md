# Variablen

Eine Variable ist eine benannte Deklaration mit einem Typ, die zur Laufzeit einen Wert speichert. Variablen können auf Modulebene, innerhalb von Funktionen oder Blöcken sowie als Struktur- oder Klassenmember deklariert werden.

## Deklarationen

Eine Variablendeklaration gibt einen Typ, einen Namen und einen Initialisierer an:

```VeroScript
int count = 0;
int limit = 10;
string name = "VeroScript";
```

Variablen auf Modulebene, `const`-Variablen, `auto`-Variablen und Referenzen erfordern bei der Deklaration einen expliziten Initialisierer. Explizit typisierte, veränderbare lokale Variablen dürfen den Initialisierer weglassen (zum Beispiel `int count;`), solange jeder Kontrollflusspfad vor dem ersten Lesen einen Wert zuweist; lokale Container werden bei Deklaration ohne Initialisierer standardkonstruiert. Struktur- und Klassenfelder dürfen einen Initialisierer weglassen und verwenden dann die Feld-Standardregeln ihres Typs.

## Initialisierung

VeroScript unterstützt Konstruktoraufrufe und Initialisierung mit geschweiften Klammern:

```VeroScript
array<int> values = array<int>{1, 2, 3};
map<string, int> counts = map<string, int>();
```

Benutzerdefinierte Typen können durch Aufruf eines Konstruktors initialisiert werden:

```VeroScript
struct Point
{
	int x;
	int y;
};

int main()
{
	Point point = Point();
	point.x = 10;
	point.y = 20;
}
```

## Zuweisung

Nach der Deklaration kann eine Variable mit einem Zuweisungsausdruck geändert werden:

```VeroScript
int value = 1;
value = 2;
value += 3;
```

Beide Seiten einer Zuweisung müssen die Konvertierungsregeln der Sprache erfüllen. Eine Zuweisung ändert den statischen Typ der Variable nicht.

## Lokale und globale Variablen

Eine in einer Funktion oder einem Block deklarierte Variable ist lokal. Eine auf Modulebene deklarierte Variable ist global und kann von Funktionen im selben Modul angesprochen werden:

```VeroScript
int global_count = 0;

void increment()
{
	global_count += 1;
}
```

Der modulübergreifende Zugriff auf eine globale Variable unterliegt den Import- und Exportregeln. Der Gültigkeitsbereich beschreibt, wo ein Name gültig ist; die Sichtbarkeit wird zusätzlich durch Modulgrenzen und Zugriffsspezifizierer bestimmt.

## `auto`, `decltype` und Structured Bindings

`auto` leitet den Typ aus dem Initialisierer ab und unterstützt Kopier- (`=`), direkte geklammerte (`auto a(1)`) sowie einelementige direkte geschweifte (`auto b{1}`) Initialisierung ebenso wie gleichartige Deklarationsgruppen (`auto x(1), y{2}, z = x + y;`):

```VeroScript
int main()
{
	auto a(1);
	auto b{2};
	auto c = a + b;
	auto first = 1, second = first + 1;
	assert(c == 3 && second == 2);
	return 0;
}
```

Eine `auto`-Variable muss initialisiert werden. Leere oder mehrelementige geschweifte Listen (`auto x{}`, `auto x{1, 2}`), Kopierlistenformen (`auto x = {1}`), bloßes `null`/`nullptr` ohne Zieltyp und heterogene `auto`-Gruppen (`auto a = 1, b = 2.0;`) werden abgelehnt. Nach der Ableitung bleibt die Variable statisch typisiert.

### `decltype(expr)` und `decltype(auto)`

- **`decltype(expr)`** liefert den statischen Typ von `expr`, **ohne `expr` auszuwerten** (Nebeneffekte wie `++x` oder Funktionsaufrufe werden nicht ausgeführt). Für einen einfachen Bezeichner oder Feldnamen `x` liefert `decltype(x)` dessen deklarierten Typ; für einen geklammerten L-Wert-Ausdruck `(x)` liefert `decltype((x))` einen Referenztyp (`T&` oder `const T&`).
- **`decltype(auto)`** leitet den exakten Typ seines Initialisierers nach `decltype`-Regeln ab (einschließlich Referenzen und Qualifizierern), anders als gewöhnliches `auto`, das Referenzen und Top-Level-`const` entfernt. Klammern der direkten Initialisierung (`decltype(auto) v(a);`) sind Deklarationsbegrenzer, keine Ausdrucksklammern, sodass `v` eine Wertkopie ableitet, während `decltype(auto) r = (a);` `int&` ableitet:

```VeroScript
int main()
{
	int a = 1;
	auto copy = a;
	decltype(auto) exact_val(a);
	decltype(auto) exact_ref = (a);
	exact_ref = 4;
	assert(copy == 1 && exact_val == 1 && a == 4);
	return 0;
}
```

### Lokale Structured Bindings

Einstufige Structured Bindings entpacken `pair<A, B>`, Arrays fester Größe und qualifizierende Aggregat-Structs in lokale Variablen (`auto [a, b] = ...;` für Wertkopien, `auto& [c, d] = ...;` oder `const auto& [c, d] = ...;` für Referenzen):

```VeroScript
int main()
{
	auto p = pair(1, 2);
	auto [x, y] = p;
	x = 10;
	assert(p.first == 1 && x == 10 && y == 2);

	auto& [rx, ry] = p;
	rx = 7;
	assert(p.first == 7 && ry == 2);
	return 0;
}
```

Der Quellausdruck wird einmal ausgewertet. Verschachtelte mehrstufige Destrukturierung (wie `auto [a, [b, c]] = ...;`) und dynamische Container (`array<T>`) werden nicht unterstützt.

## Definitive Zuweisung, zweistufiges `const` und `null`

- **Definitive Zuweisung**: Explizit typisierte, veränderbare lokale Variablen können ohne Initialisierer deklariert und vor dem ersten Lesen zugewiesen werden. Eine vollständige Kontrollflussgraph-Analyse (CFG) lehnt Lesezugriffe auf jedem Pfad ab, auf dem die Variable nicht definitiv zugewiesen ist – einschließlich Verzweigungen, Schleifen, die nullmal ausgeführt werden können, Ausnahmekanten überladener Operatoren, Reihenfolge typisierter `catch`-Handler, verschachtelter `try`/`finally`-Blöcke und rückwärtsgerichteter `goto`-Ketten. Die erste vollständige Zuweisung an eine verzögert initialisierte lokale Struktur wird als Konstruktion behandelt, während nachfolgende Zuweisungen Zuweisungsoperatoren aufrufen. Siehe [examples/definite_assignment.vs](../../../../Scripts/examples/definite_assignment.vs).
- **Zweistufiges `const` (direkte Handles vs. Wrapper-Typen)**:
  - Für **direkte Klassen- oder Schnittstellen-Handles** (`class C`, `interface I`): `const C` macht das Zielobjekt unveränderlich, erlaubt aber das Umbinden des Handle-Speicherplatzes; `C const` macht den Handle-Speicherplatz nicht umbindbar, während das Zielobjekt veränderbar bleibt; `const C const` macht beides unveränderlich.
  - Für **Wrapper-Werttypen** (`shared<T>`, `handle<T>`, `weak<T>`, `optional<T>`): Das äußere `const` qualifiziert den Wrapper-Speicherplatz selbst, während das innere `const` die Nutzlast qualifiziert. Beispielsweise verhindert `const shared<C>` das Umbinden des Wrapper-Speicherplatzes (die Nutzlast `C` bleibt veränderbar), `shared<const C>` verhindert Änderungen am Ziel über diesen Wrapper (der Wrapper-Speicherplatz kann weiterhin umgebunden werden), und `const shared<const C>` verhindert beides.
  - `readonly<T>` wurde zugunsten von zweistufigem `const` entfernt; der Name bleibt ausschließlich reserviert, um eine Migrationsdiagnose zu melden.

```VeroScript
// Bare class handle:
const Node view = Node();   // target read-only; slot can be rebound
Node const fixed = Node();  // slot fixed; target mutable
const Node const locked = Node(); // both fixed and read-only

// Wrapper value type:
const shared<Node> fixed_wrapper = shared<Node>(Node()); // wrapper slot fixed; target mutable
shared<const Node> readonly_payload = shared<const Node>(Node()); // target read-only; slot rebindable
```

- **Reserviertes `null`**: `null` ist ein reserviertes Null-Handle-Literal, das gleichwertig zu `nullptr` ist und nicht mehr als Bezeichner verwendet werden kann.

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/language-basics/variables.md) · [de-DE](variables.md) · [es-ES](../../es-ES/language-basics/variables.md) · [fr-FR](../../fr-FR/language-basics/variables.md) · [it-IT](../../it-IT/language-basics/variables.md) · [ja-JP](../../ja-JP/language-basics/variables.md) · [ko-KR](../../ko-KR/language-basics/variables.md) · [pt-BR](../../pt-BR/language-basics/variables.md) · [ru-RU](../../ru-RU/language-basics/variables.md) · [zh-CN](../../zh-CN/language-basics/variables.md) · [zh-TW](../../zh-TW/language-basics/variables.md)
