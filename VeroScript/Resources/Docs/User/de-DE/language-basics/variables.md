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

## `auto`-Variablen

`auto` leitet den Typ aus dem Initialisierer ab:

```VeroScript
auto answer = 42;
auto text = "hello";
```

Eine `auto`-Variable muss initialisiert werden. Nach der Ableitung bleibt sie eine statisch typisierte Variable und kann später keinen anderen Typ zugewiesen bekommen.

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
