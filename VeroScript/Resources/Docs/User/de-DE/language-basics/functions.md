# Funktionen

Eine Funktion ist eine benannte aufrufbare Deklaration mit einer Parameterliste und einem Rückgabetyp. Funktionen können auf Modulebene oder als Member einer Struktur, Klasse oder Schnittstelle definiert werden.

## Funktionsdeklarationen

Eine Funktionsdeklaration enthält einen Rückgabetyp, einen Namen, eine Parameterliste und einen Rumpf:

```VeroScript
int add(int left, int right)
{
	return left + right;
}
```

`void` zeigt an, dass die Funktion keinen Wert zurückgibt:

```VeroScript
void print_message(string message)
{
	print(message);
}
```

## Der Einstiegspunkt `main`

Ein Anwendungseinstiegspunkt darf `int` oder `void` zurückgeben und höchstens einen Parameter vom Typ `string[]` annehmen. Ein `int`-Rückgabewert wird zum Prozess-Exit-Code; `void` wird als `0` behandelt. Der Einstiegsparameter darf kein Referenz-, variadischer oder Standardparameter sein:

```VeroScript
int main(string[] args)
{
	if (len(args) == 0)
	{
		return 2;
	}
	print(args[0]);
	return 0;
}
```

Nur das Einstiegsmodul darf `main` bereitstellen; ein Bibliotheksmodul kann keinen Anwendungseinstiegspunkt definieren.

Wenn `int main` regulär zurückkehrt oder seine schließende geschweifte Klammer ohne explizites `return` erreicht, ist der Ergebniscode der zurückgegebene Wert bzw. `0`. `exit(n)` hat Vorrang vor dem Rückgabewert von `main`, und `exit(0)` hält weiterhin fest, dass das Skript explizit das Beenden angefordert hat. Bei Engine-APIs bedeutet ein `ExitCode` ungleich null für sich genommen nicht, dass die Engine fehlgeschlagen ist; ein Host sollte `bSuccess`, `ExitCode` und `bExitRequested` gemeinsam prüfen.

Parameter und lokale Variablen im Funktionsrumpf folgen den normalen Regeln für Funktions- und Block-Gültigkeitsbereiche.

## Parameter und Rückgabewerte

Argumente werden Parametern in Deklarationsreihenfolge zugeordnet. Ihre Typen müssen die Konvertierungsregeln der Sprache erfüllen:

```VeroScript
double average(double total, int count)
{
	return total / count;
}
```

Der Typ eines `return`-Ausdrucks muss mit dem Rückgabetyp der Funktion kompatibel sein. Eine `void`-Funktion kann `return` ohne Ausdruck verwenden, um die Ausführung vorzeitig zu beenden.

## Standardargumente

Ein Parameter kann einen Standardwert angeben. Lässt der Aufrufer dieses Argument weg, wird der deklarierte Standardausdruck verwendet:

```VeroScript
int clamp(int value, int minimum = 0, int maximum = 100)
{
	if (value < minimum)
	{
		return minimum;
	}
	if (value > maximum)
	{
		return maximum;
	}
	return value;
}

int main()
{
	print(clamp(120));
	print(clamp(-1, -10, 10));
}
```

Standardparameter sollten eine abschließende Folge in der Parameterliste bilden. Platzieren Sie keinen Pflichtparameter hinter einem optionalen Parameter.

## Funktionsüberladung

Mehrere Funktionen mit demselben Namen können im selben Gültigkeitsbereich deklariert werden, wenn sie sich durch ihre Parameterlisten unterscheiden:

```VeroScript
int abs_value(int value)
{
	return value < 0 ? -value : value;
}

double abs_value(double value)
{
	return value < 0.0 ? -value : value;
}
```

Beim Aufruf einer Funktion wählt der Compiler eine Überladung anhand von Name, Argumentanzahl, Argumenttypen und verfügbaren Konvertierungen aus. Passen mehrere Kandidaten gleich gut, schlägt die Kompilierung wegen einer Überladungsmehrdeutigkeit fehl.

## Referenzparameter

Referenzparameter erlauben es einer Funktion, ein Objekt zu ändern, das ihrem Aufrufer gehört, indem ein nachgestelltes `&` verwendet wird (`T&`, `const T&`). Aufrufer übergeben Argumente normalerweise direkt; der Compiler bindet die Referenz automatisch, und `&value` kann explizit geschrieben werden, um Überladungen eindeutig aufzulösen:

```VeroScript
void increment(int& value)
{
	value += 1;
}

int main()
{
	int value = 1;
	increment(value);
}
```

VeroScript besitzt keinen allgemeinen Skript-Zeigertyp, und Referenzen unterstützen keine Zeigerarithmetik. Siehe [Referenzen](references.md) für zweistufiges `const`, explizite Disambiguierung mit `&x` und Überladungsrangfolge.

## Variadische Parameter

Eine Funktion kann `T... name` verwenden, um eine Folge variadischer Argumente mit einem gemeinsamen Elementtyp zu deklarieren:

```VeroScript
void print_all(string... values)
{
	for (string value : values)
	{
		print(value);
	}
}
```

Innerhalb der Funktion verhält sich der variadische Parameter wie ein Array seines Elementtyps. Ein variadischer Parameter muss an letzter Stelle stehen.

## Funktionswerte und Lambdas

Funktionen können als Werte übergeben werden, und Lambdas ermöglichen anonyme Funktionen. Ein Funktionstyp beschreibt seine Parameterliste und seinen Rückgabetyp:

```VeroScript
int apply(function(int) -> int operation, int value)
{
	return operation(value);
}

int main()
{
	function(int) -> int increment = function(int value) -> int => value + 1;
	print(apply(increment, 41));
}
```

`fn` ist eine Kurzschreibweise für `function`. Capture-Regeln für Funktionswerte und Lambdas sowie generische Funktionen und Memberfunktionen werden in eigenen Referenzen behandelt.

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/language-basics/functions.md) · [de-DE](functions.md) · [es-ES](../../es-ES/language-basics/functions.md) · [fr-FR](../../fr-FR/language-basics/functions.md) · [it-IT](../../it-IT/language-basics/functions.md) · [ja-JP](../../ja-JP/language-basics/functions.md) · [ko-KR](../../ko-KR/language-basics/functions.md) · [pt-BR](../../pt-BR/language-basics/functions.md) · [ru-RU](../../ru-RU/language-basics/functions.md) · [zh-CN](../../zh-CN/language-basics/functions.md) · [zh-TW](../../zh-TW/language-basics/functions.md)
