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

## Rückgabetyp-Ableitung und nachgestellte Rückgabetypen

Freie Funktionen, statische Methoden, nicht-virtuelle Methoden und generische Funktionen können ihren Rückgabetyp mit `auto`, `auto&`, `const auto&` oder `decltype(auto)` ableiten oder einen expliziten nachgestellten Rückgabetyp mit `auto name(...) -> ReturnType` deklarieren:

```VeroScript
auto scale(int x) -> double
{
	return x * 1.5;
}

auto double_it(int x)
{
	return x * 2;
}

int GlobalCounter = 1;
decltype(auto) counter_ref()
{
	return (GlobalCounter);
}

int main()
{
	assert(double_it(3) == 6);
	assert(scale(2) == 3.0);
	counter_ref() = 9;
	assert(GlobalCounter == 9);
	return 0;
}
```

- Gewöhnliches `auto` entfernt Referenzen und Top-Level-`const`; `decltype(auto)` bewahrt den exakten Typ (einschließlich Referenzeigenschaft) des Rückgabeausdrucks und erzwingt weiterhin Lebensdauerprüfungen für Referenzrückgaben.
- Alle erreichbaren `return`-Anweisungen müssen exakt denselben Typ liefern; leere Rümpfe oder bloßes `return` leiten `void` ab.
- Bloße geschweifte Listen (`return {3, 4};`), bloßes `null`/`nullptr`, `-> auto`, `auto main(...)`, virtuelle/Schnittstellen-Methoden sowie native Deklarationen können keine Rückgabetyp-Ableitung verwenden.

## Verkürzte generische Parameter

Gewöhnliche freie Funktionen und nicht-virtuelle Methoden dürfen `auto`-, `auto&`- oder `const auto&`-Parameter als Kurzform für Template-Parameter verwenden:

```VeroScript
auto add_any(auto a, auto b)
{
	return a + b;
}

void bump_any(auto& value)
{
	value += 1;
}

int main()
{
	int n = 2;
	bump_any(n);
	assert(add_any(n, 4) == 7);
	assert(add_any(1, 2.5) == 3.5);
	return 0;
}
```

Jeder `auto`-Parameter führt einen unabhängigen Template-Parameter ein. `auto...`, verschachtelte Platzhalter wie `array<auto>` sowie verkürzte `auto`-Parameter an virtuellen Methoden, `main` oder Konstruktoren werden nicht unterstützt.

## Typisierte variadische Parameter vs. Parameterpakete

Eine Funktion kann `T... name` verwenden, um eine homogene Folge von Argumenten mit einem gemeinsamen Elementtyp zu deklarieren:

```VeroScript
void print_all(string... values)
{
	for (string value : values)
	{
		print(value);
	}
}
```

Innerhalb der Funktion verhält sich ein homogener typisierter variadischer Parameter (`T... name`) wie ein `array<T>` (daher werden `values...` und `sizeof...(values)` darauf abgelehnt). Er muss der letzte Parameter sein, kann keinen Standardwert besitzen und darf keine Referenz sein (`T&...` ist ausschließlich Template-Parameterpaketen vorbehalten). Für heterogene elementweise Parameterpakete (`template<typename... Ts> void f(Ts... args)`) und Fold-Ausdrücke siehe [Generics](generics.md).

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
