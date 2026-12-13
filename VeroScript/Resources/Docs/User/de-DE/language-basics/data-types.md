# Datentypen

Typen legen fest, wie ein Wert dargestellt wird, welche Operationen auf ihn angewendet werden können und welche Konvertierungen zulässig sind. VeroScript-Typen gliedern sich in eingebaute Typen, Containertypen und benutzerdefinierte Typen.

## Eingebaute Typen

| Kategorie | Typen |
| --- | --- |
| Kein Wert | `void` |
| Wahrheitswert | `bool` |
| Vorzeichenbehaftete Ganzzahlen | `char`, `short`, `int`, `long` |
| Vorzeichenlose Ganzzahlen | `unsigned char`, `unsigned short`, `unsigned int`, `unsigned long` |
| Ganzzahlen fester Breite | `int8`, `uint8`, `int16`, `uint16`, `int32`, `uint32`, `int64`, `uint64` |
| Gleitkommazahlen | `float` (binary32), `double` (binary64) |
| Text | `string`, `wstring` |

`void` darf nur als Funktionsrückgabetyp verwendet werden; es kann nicht für Variablen genutzt werden. Ganzzahlen fester Breite sowie `float`/`double` sind eigenständige Sprachtypen und keine reinen Dokumentationsaliase. Sie sind nützlich für Schnittstellen und Datenstrukturen, die eine explizite Bitbreite oder Gleitkommagenauigkeit erfordern.

Die Wertebereiche der Ganzzahlen fester Breite sind `-128` bis `127` für `int8`, `0` bis `255` für `uint8`, `-32768` bis `32767` für `int16` und `0` bis `65535` für `uint16`; `int32`, `uint32`, `int64` und `uint64` verwenden die entsprechenden vorzeichenbehafteten und vorzeichenlosen 32-Bit- und 64-Bit-Wertebereiche. Ein Literal außerhalb seines Zielbereichs ist ein Fehler; verlassen Sie sich nicht auf Abschneiden.

```VeroScript
int8 signed_byte = -128;
uint8 byte = 255u;
float single = 2.05f;
double precise = 2.05;
```

Ein Gleitkommaliteral mit einem `f`/`F`-Suffix wird als `float` gespeichert; ein Gleitkommaliteral ohne Suffix wird als `double` gespeichert. Ihr Rundungsverhalten kann sich daher unterscheiden.

## Containertypen

Containertypen verwenden Typargumente, um ihre Element- oder Schlüssel/Wert-Typen zu beschreiben:

```VeroScript
array<int> values = array<int>{1, 2, 3};
map<string, int> counts = map<string, int>();
set<string> names = set<string>();
queue<int> pending = queue<int>();
```

VeroScript stellt folgende Containerkategorien bereit:

- Sequenzcontainer: `array`, `deque`.
- Assoziative Container: `map`, `multimap`, `ordered_map`, `ordered_multimap`.
- Mengencontainer: `set`, `multiset`, `ordered_multiset`.
- Adapter: `queue`, `priority_queue`, `stack`.
- Nebenläufige Container: `channel`.

Containeroperationen, Elementsemantik und Nebenläufigkeitsregeln sind in den Referenzen zu Containern und Nebenläufigkeit beschrieben.

## Native Arrays

Native Arrays fester Größe geben ihre Dimensionen hinter dem Elementtyp an:

```VeroScript
int numbers[3] = {10, 20, 30};
int matrix[2][3] = {{1, 2, 3}, {4, 5, 6}};
```

`T[N]` schließt die Länge in den Typ ein, während `array<T>` ein dynamischer Array-Container ist. Beide lassen sich indizieren, sind jedoch unterschiedliche Typen.

## Benutzerdefinierte Typen

Benutzer können neue Typen mit `struct`, `class`, `interface` und `enum` definieren:

```VeroScript
struct Point
{
	int x;
	int y;
};

enum class Color
{
	Red,
	Green,
	Blue
};
```

`struct` besitzt Wertsemantik, während `class` gemeinsame Identität hat. Siehe [Strukturen](structs.md) und [Klassen](classes.md) für Felder, Methoden und Objektsemantik; siehe [Schnittstellen](interfaces.md) und [Aufzählungen](enums.md) für diese Typformen, während Generics separat behandelt werden.

## `auto`

`auto` leitet den Typ einer Variablen aus ihrem Initialisierer ab:

```VeroScript
auto count = 3;
auto values = array<int>{1, 2, 3};
```

Eine `auto`-Deklaration muss einen Initialisierer besitzen. Die Ableitung erfolgt bei der Deklaration; danach besitzt die Variable einen festen statischen Typ.

## Zweistufige `const`-Qualifizierer

`const` gilt direkt für Typen und Speicherplätze (`readonly<T>` wurde in 0.5.1 entfernt). Bei Werttypen sind `const S` und `S const` gleichwertig. Bei Klassen- und Schnittstellen-Handles macht `const C` das Zielobjekt schreibgeschützt, erlaubt aber das Umbinden des Speicherplatzes; `C const` fixiert den Speicherplatz, erlaubt aber Änderungen am Objekt; und `const C const` fixiert beides:

```VeroScript
const int count = 41;
const int& view = count;
print(view);
```

Siehe [Variablen](variables.md) und [Typkonvertierungen](../language-reference/type-conversions.md) für die zweistufigen `const`-Regeln und die Ausnahmeregelung `const_cast<T>` für den äußeren Speicherplatz.

Die eingebauten Typnamen `optional`, `weak`, `shared`, `type`, `field_info`, `method_info`, `module_info`, `function_info`, `global_info` und `enum_member_info` sind reserviert und können von einem Skript nicht neu deklariert werden.

## Vom Compiler bereitgestellte Hilfstypen

VeroScript stellt außerdem `optional<T>`, `weak<T>`, `pair<T, U>` und `shared<T>` / `handle<T>` bereit. Deren Konstruktoren, Zustandsregeln, Besitzverhalten und Map-Eintragssemantik sind unter [Werthilfstypen](value-utility-types.md) dokumentiert.

`pair<T, U>` und `handle<T>` sind weiche generische Built-ins: Eine Benutzerdeklaration mit demselben Namen und derselben generischen Stelligkeit hat Vorrang vor der vom Compiler bereitgestellten Form. Dies unterscheidet sich von den oben aufgeführten hart reservierten Namen.

## Typkonvertierungen

Kompatible numerische Typen können gemäß den Sprachregeln konvertiert werden. `string` und `wstring` können nicht implizit gemischt werden; verwenden Sie die passende explizite Konvertierungsfunktion, um zwischen Texttypen zu wechseln.

Ob eine Konvertierung zulässig ist, hängt vom Quelltyp, Zieltyp und Ausdruckskontext ab. Host-Bindings und generische Schnittstellen sollten möglichst explizite Typen verwenden, statt sich auf implizite Konvertierungen zu verlassen.

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/language-basics/data-types.md) · [de-DE](data-types.md) · [es-ES](../../es-ES/language-basics/data-types.md) · [fr-FR](../../fr-FR/language-basics/data-types.md) · [it-IT](../../it-IT/language-basics/data-types.md) · [ja-JP](../../ja-JP/language-basics/data-types.md) · [ko-KR](../../ko-KR/language-basics/data-types.md) · [pt-BR](../../pt-BR/language-basics/data-types.md) · [ru-RU](../../ru-RU/language-basics/data-types.md) · [zh-CN](../../zh-CN/language-basics/data-types.md) · [zh-TW](../../zh-TW/language-basics/data-types.md)
