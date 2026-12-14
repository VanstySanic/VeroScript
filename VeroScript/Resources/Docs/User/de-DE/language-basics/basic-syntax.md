# Grundlegende Syntax

Diese Seite beschreibt die grundlegende Struktur einer VeroScript-Quelldatei, einschließlich Anweisungen, Blöcken, Bezeichnern und Schlüsselwörtern.

## Quelldateien

VeroScript-Quelldateien verwenden die Dateiendung `.vs`. Eine Quelldatei kann globale Variablen, Funktionen, Strukturen, Klassen, Schnittstellen, Aufzählungen, Namensräume und Moduldeklarationen enthalten.

Ein Anwendungsskript stellt normalerweise einen Einstiegspunkt `main` bereit; ein Bibliotheksmodul kann Typen und Funktionen exportieren, ohne eine Einstiegsfunktion zu definieren. `main` darf `int` oder `void` zurückgeben; `int` wird empfohlen, wenn der Exit-Code des Prozesses explizit sein soll.

```VeroScript
int global_value = 1;

int add(int left, int right)
{
	return left + right;
}

int main()
{
	print(add(global_value, 2));
	return 0;
}
```

## Empfohlener Quellcodestil

VeroScript-Beispiele in der Dokumentation verwenden ein Tabulatorzeichen pro Einrückungsebene, öffnende geschweifte Klammern in einer eigenen Zeile, eine gewöhnliche Anweisung pro Zeile sowie ein abschließendes Semikolon nach `class`-, `struct`-, `interface`- und `enum`-Deklarationen. Die Sprache akzeptiert einige verkürzte Formen ohne abschließendes Semikolon, dokumentierter Code sollte jedoch die vollständige Form bevorzugen. Eigenständige Beispieldateien folgen dem im README der Beispiele beschriebenen Formatierungsstil.

## Anweisungen und Semikolons

Gewöhnliche Anweisungen enden mit einem Semikolon:

```VeroScript
int value = 1;
value = value + 1;
print(value);
```

Funktionsdeklarationen, Typdeklarationen und Kontrollflussanweisungen verwenden geschweifte Klammern für zusammengesetzte Anweisungen. Leerzeichen und Zeilenumbrüche ändern die Bedeutung einer Anweisung normalerweise nicht.

```VeroScript
if (value > 0)
{
	print("positive");
}
```

## Bezeichner

Bezeichner benennen Variablen, Funktionen, Typen, Felder, Namensräume und Modulmitglieder. Ein Bezeichner darf ASCII-Buchstaben, Ziffern und Unterstriche enthalten, darf jedoch nicht mit einer Ziffer beginnen:

```VeroScript
int item_count = 3;
string display_name = "VeroScript";
```

Bezeichner unterscheiden zwischen Groß- und Kleinschreibung. `item_count`, `ItemCount` und `itemCount` sind unterschiedliche Namen.

## Schlüsselwörter

Schlüsselwörter haben sprachdefinierte Bedeutungen und können nicht als gewöhnliche Bezeichner verwendet werden. Die Menge der Schlüsselwörter umfasst:

```text
void bool char short int long float double string wstring
int8 uint8 int16 uint16 int32 uint32 int64 uint64
unsigned auto channel array map multimap set multiset
queue priority_queue stack ordered_map ordered_multimap deque ordered_multiset
fn function
if else while do for switch case default return break continue fallthrough goto
try catch finally throw struct class interface enum
import export using typedef namespace friend
new delete this const constexpr static explicit
public protected private virtual override final
where operator template in
true false null nullptr
```

`null` und `nullptr` sind reservierte Literale mit identischer Null-Handle-Semantik. `concept`, `requires` und `mutable` sind kontextabhängige Schlüsselwörter: Sie haben eine sprachdefinierte Bedeutung in Concept-Deklarationen, Template-Einschränkungen bzw. Felddeklarationen, bleiben aber anderswo als gewöhnliche Bezeichner verwendbar. Das frühere Schlüsselwort `ref` wurde in 0.7.1 zugunsten von `T&` und `&x` entfernt.

Die Schlüsselwortmenge ist Teil der Sprachgrammatik. Ein neues Schlüsselwort kann einen zuvor gültigen Bezeichner unzulässig machen; Bibliothekscode sollte daher Schlüsselwörter als öffentliche Namen vermeiden.

`do` ist nun für `do ... while` reserviert; älterer Quellcode, der `do` als Bezeichner verwendet hat, muss umbenannt werden.

## Gleichartige Deklarationsgruppen und Raw-Strings

Deklarationen auf oberster Ebene, in Namensräumen und in lokalen Blöcken können mehrere Variablen einführen, wenn sie einen vollständigen führenden Typ und dieselben an dieser Stelle gültigen `const`- / `&`-Qualifizierer teilen. Initialisierer werden von links nach rechts ausgewertet und Namen werden von links nach rechts sichtbar:

```VeroScript
const int first = 1, second = first + 1;
for (int index = 0, end = 3; index < end; index++)
{
	print(index);
}
```

Jeder Eintrag behält seinen eigenen Initialisierer und die üblichen Deklarationsprüfungen. Gleichartige `auto`-Deklarationsgruppen (beispielsweise `auto a = 1, b = a + 1;` oder `auto x(1), y{2}, z = x + y;`) werden unterstützt, wenn jeder Eintrag denselben kanonischen Typ ableitet; heterogene `auto`-Gruppen (wie `auto a = 1, b = 2.0;`), fehlende Initialisierer, gemischte Referenzqualifizierer und das Mischen von Structured Bindings in einer Gruppe werden abgelehnt. Ein nachgestelltes Array-Suffix pro Name ist kein Weg, gemischte Formen zu deklarieren; setzen Sie stattdessen eine gemeinsame Array-Größe in das Typ-Präfix.

UTF-8-Raw-Strings verwenden die feste Form `r"..."`. Sie bewahren Backslashes und Zeilenumbrüche ohne Escape-Verarbeitung:

```VeroScript
string path = r"C:\tools\new";
string text = r"first line
second line";
```

Das erste folgende `"` schließt das Literal, sodass Rohtext kein Anführungszeichen enthalten kann. Es gibt keine breiten Raw-Strings, keine benutzerdefinierten Begrenzer und keine Zeichenketten-Interpolation.

## Beibehaltene gleichwertige Syntaxformen

VeroScript behält bewusst eine kleine Menge gleichwertiger Quellcode-Schreibweisen bei, die auf identische Semantik und Laufzeittypen abgebildet werden:

| Gleichwertige Formen | Hinweise |
| --- | --- |
| `typedef` und `using` | Beide deklarieren gewöhnliche, generische und exportierte Typaliase, ohne einen zweiten Laufzeittyp zu erzeugen. |
| `function` und `fn` | Gleichwertige Schreibweisen für Funktionstypen; austauschbar über Werte, Closures, Delegates und Überladungen hinweg. |
| `handle<T>` und `shared<T>` | Gleichwertige Standard-Schreibweisen für gemeinsam genutzte Box-Handles bei Bindung an den Standard-Wrapper-Typ. |
| `null` und `nullptr` | Gleichwertige Null-Handle-Literale. |
| `int main()` und `void main()` | Beide sind gültige Einstiegspunkte; `int main()` gibt implizit `0` zurück, wenn die Ausführung das Ende ohne explizites `return` erreicht. |
| `template<T>` und nachgestelltes `<T>` | Gleichwertige Template-Parameterköpfe für Funktionen, Methoden, Klassen, Strukturen, Schnittstellen und Concepts. |
| `where` | Beibehalten für Schnittstellen-Konformitätseinschränkungen (`where T : IReader`), neben nachgestellten `requires (...)`- und `concept`-Einschränkungen. |

## Bewusste Syntaxgrenzen

VeroScript lehnt eine alleinstehende leere Anweisung `;` ab; verwenden Sie `{}` für einen absichtlich leeren Rumpf. Es unterstützt keine allgemeinen Komma-Ausdrücke, keine benannten Argumente wie `f(value: 1)`, keine C++-Layout-Operatoren wie `sizeof` und `alignof`, keine verschachtelten mehrstufigen Structured Bindings, kein `-> auto`, keine `auto...`-Parameterpakete, kein `array<auto>` und keine verkürzten `auto`-Parameter an virtuellen Methoden, `main` oder Konstruktoren. Verwenden Sie an diesen Stellen explizite Typen, einstufige Structured Bindings sowie Sprach- und Container-APIs.

## Sicherheitsgrenzen des Parsers

Der Parser akzeptiert bis zu 256 verschachtelte Ausdrucksebenen, unäre Ausdrucksebenen und Präprozessor-`#if`-Ausdrucksebenen. Die Anweisungsverschachtelung ist auf 32 Ebenen begrenzt, und eine Ausdruckskette darf höchstens 256 Glieder enthalten. Wird ein Limit überschritten, schlägt die Kompilierung mit einer Diagnose wie `expression nested too deeply`, `statement nested too deeply`, `#if expression nested too deeply` oder `expression chain is too long` fehl. Diese Grenzen schützen den Compiler vor pathologischer Eingabe; vereinfachen oder teilen Sie tief generierte Ausdrücke und Kontrollflussblöcke bei Bedarf auf.

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/language-basics/basic-syntax.md) · [de-DE](basic-syntax.md) · [es-ES](../../es-ES/language-basics/basic-syntax.md) · [fr-FR](../../fr-FR/language-basics/basic-syntax.md) · [it-IT](../../it-IT/language-basics/basic-syntax.md) · [ja-JP](../../ja-JP/language-basics/basic-syntax.md) · [ko-KR](../../ko-KR/language-basics/basic-syntax.md) · [pt-BR](../../pt-BR/language-basics/basic-syntax.md) · [ru-RU](../../ru-RU/language-basics/basic-syntax.md) · [zh-CN](../../zh-CN/language-basics/basic-syntax.md) · [zh-TW](../../zh-TW/language-basics/basic-syntax.md)
