# Arrays

VeroScript kennt zwei Array-Formen: das dynamische Array `array<T>` und das native Array fester Größe `T[N]`. Beide unterstützen Indizierung und Bereichsiteration, sind jedoch unterschiedliche Typen mit unterschiedlicher Laufzeitsemantik.

## Dynamische Arrays

`array<T>` ist ein dynamischer Container, der über einen Elementtyp `T` parametrisiert ist:

```VeroScript
array<int> values = array<int>();
values.push(10);
values.push(20);

print(values[0]);
print(len(values));
```

Initialisierung mit geschweiften Klammern (sowohl Kopierlisten- als auch direkte geschweifte Formen, strikt von links nach rechts ausgewertet) wird ebenfalls unterstützt; geklammerte Mehrelementformen wie `array<int> a(3, 4);` werden abgelehnt:

```VeroScript
array<int> values{1, 2, 3};
```

Häufige Operationen umfassen:

| Operation | Beschreibung |
| --- | --- |
| `values[index]` | Ein Element an einem Index lesen oder ändern |
| `values.push(value)` | Ein Element anhängen und das Array zurückgeben |
| `values.remove(value)` | Das erste gleiche Element entfernen und zurückgeben, ob es entfernt wurde |
| `values.remove_at(index)` | Das Element an einem Index entfernen |
| `values.clear()` | Das Array leeren und das Array zurückgeben |
| `values.reserve(count)` | Kapazität reservieren und das Array zurückgeben |
| `values.capacity()` | Die aktuelle Kapazität zurückgeben |
| `len(values)` | Die Anzahl der Elemente zurückgeben |

Jedes in ein `array<T>` eingefügte Element muss mit `T` übereinstimmen. Strukturen und native Arrays werden beim Einfügen nach Wertsemantik kopiert; Klassen und andere Handle-Typen behalten ihre Handle-Semantik.

Dynamische Arrays werden über ein gemeinsam genutztes Container-Handle gespeichert. Wenn Sie eine `array<T>`-Variable einer anderen zuweisen, verweisen beide Variablen auf dasselbe dynamische Array. Erzeugen Sie ein eigenständiges Array und kopieren Sie dessen Elemente, wenn eine unabhängige Kopie benötigt wird.

## Native Arrays fester Größe

Ein natives Array gibt seine Länge hinter dem Elementtyp an und unterstützt sowohl `= {...}` als auch direkte geschweifte Initialisierung (`int numbers[3]{10, 20, 30};`) sowie einstufige Structured Bindings (`auto [a, b, c] = numbers;`):

```VeroScript
int numbers[3]{10, 20, 30};
```

Die Länge ist Teil des Typs. `int[3]`, `int[4]` und `array<int>` sind unterschiedliche Typen. Native Arrays können Strukturfelder und mehrdimensional sein:

```VeroScript
struct GridRow
{
	int cells[3] = {1, 2, 3};
};

int matrix[2][3] = {
	{1, 2, 3},
	{4, 5, 6}
};
```

Ein mehrdimensionales natives Array besteht aus verschachtelten nativen Arrays. `len(matrix)` gibt die Länge der ersten Dimension zurück, und `len(matrix[0])` gibt die Länge der zweiten Dimension zurück.

Ein nativer Array-Typ darf höchstens 64 Dimensionen haben. Jede Dimension darf höchstens 65.536 Elemente enthalten, und das flache Produkt aller Dimensionen darf höchstens 1.048.576 Elemente umfassen. Quellcode, der eines dieser Limits überschreitet, wird bei der Kompilierung abgelehnt.

## Indizierung

Array-Indizes beginnen bei `0`:

```VeroScript
array<string> names = array<string>{"Ada", "Linus"};
string first = names[0];
names[1] = "Grace";
```

Das Ergebnis eines Indizierungsausdrucks hat den Elementtyp. Nicht-ganzzahlige Indizes (wie `string`, `bool` oder `double`) werden zur Kompilierzeit abgelehnt; ein ganzzahliger Index außerhalb des gültigen Bereichs des aktuellen Arrays verursacht einen Laufzeitfehler.

## Bereichsiteration

Verwenden Sie `for` mit einem Doppelpunkt, um über ein Array zu iterieren. Eine reguläre Schleifenvariable erhält den Elementwert:

```VeroScript
array<int> values = array<int>{1, 2, 3};
for (int value : values)
{
	print(value);
}
```

Verwenden Sie eine Referenz-Schleifenvariable, um die ursprünglichen Elemente zu ändern:

```VeroScript
for (int& value : values)
{
	value += 1;
}
```

Bei einem Array aus Strukturen schreibt das Ändern einer per Wert übergebenen Schleifenvariable nicht in das Array zurück. Verwenden Sie `T&`, um das ursprüngliche Element zu ändern. Sowohl dynamische als auch native Arrays unterstützen Referenziteration.

## Wahl der Array-Form

Verwenden Sie `T[N]`, wenn die Länge feststeht und Teil des Datenlayouts ist. Verwenden Sie `array<T>`, wenn sich die Länge zur Laufzeit ändert oder wenn Operationen wie `push` und `remove_at` benötigt werden. Verwenden Sie `array<T>`, wenn ein veränderbarer Container zwischen Funktionen geteilt werden soll, und ein natives Array, wenn ein Wert mit festem Layout benötigt wird.

`len(values)` und `values.capacity()` geben nicht-negative `int64`-Werte zurück. Lineare Indizes, `remove_at(index)` und `reserve(count)` akzeptieren `int64`; Indizes müssen `0 <= index < len(values)` erfüllen und Reservierungsanzahlen müssen nicht-negativ sein und auf die Host-Plattform passen. Allokationslimits gelten weiterhin. Die geprüften Konvertierungsregeln sind unter [Eingebaute Funktionen](../standard-library/builtins.md) beschrieben.

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/language-basics/arrays.md) · [de-DE](arrays.md) · [es-ES](../../es-ES/language-basics/arrays.md) · [fr-FR](../../fr-FR/language-basics/arrays.md) · [it-IT](../../it-IT/language-basics/arrays.md) · [ja-JP](../../ja-JP/language-basics/arrays.md) · [ko-KR](../../ko-KR/language-basics/arrays.md) · [pt-BR](../../pt-BR/language-basics/arrays.md) · [ru-RU](../../ru-RU/language-basics/arrays.md) · [zh-CN](../../zh-CN/language-basics/arrays.md) · [zh-TW](../../zh-TW/language-basics/arrays.md)
