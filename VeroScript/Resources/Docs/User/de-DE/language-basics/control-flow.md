# Kontrollfluss

Kontrollflussanweisungen bestimmen die Reihenfolge, in der Anweisungen ausgeführt werden. VeroScript unterstützt Bedingungen, Schleifen, `switch`, Sprünge und Funktionsrückgaben.

## `if`

`if` wählt anhand einer Bedingung einen Block aus. `else if` und `else` sind optional:

```VeroScript
if (score >= 60)
{
	print("pass");
}
else if (score >= 0)
{
	print("fail");
}
else
{
	print("invalid score");
}
```

Die Bedingung muss ein Ausdruck sein, der nach den booleschen Regeln der Sprache ausgewertet werden kann. Geschweifte Klammern werden auch bei einer einzelnen Anweisung empfohlen, da sie die Zweiggrenze eindeutig machen.

### Bedingungsinitialisierung (`if` / `switch` / `if constexpr`)

`if`, `switch` und `if constexpr` unterstützen eine optionale Initialisiereranweisung vor der Bedingung, getrennt durch `;`:

```VeroScript
int compute(int x)
{
	if (int doubled = x * 2; doubled > 5)
	{
		return doubled;
	}
	else
	{
		return doubled + 1;
	}
}

int main()
{
	assert(compute(3) == 6);
	switch (int code = 2; code)
	{
	case 2:
		{
			assert(code == 2);
			break;
		}
	default:
		{
			assert(false);
			break;
		}
	}
	if constexpr (constexpr int n = 3; n > 0)
	{
		assert(n == 3);
	}
	return 0;
}
```

Der Gültigkeitsbereich des Initialisierers umfasst die Bedingung sowie alle Zweige (`else if`/`else` oder den `switch`-Rumpf) und endet unmittelbar nach der Anweisung. Deklarationen (einschließlich `auto`, Referenzen, gleichartiger Gruppen und Structured Bindings) und Zuweisungen sind zulässig; `if constexpr (init; cond)` erfordert einen Kompilierzeit-`constexpr`-Initialisierer und eine konstante Bedingung. Leere Initialisierer, leere Bedingungen und zusätzliche Semikolons werden abgelehnt.

## `while`

`while` prüft seine Bedingung vor jeder Iteration:

```VeroScript
int count = 3;
while (count > 0)
{
	print(count);
	count -= 1;
}
```

Ist die Bedingung von Anfang an falsch, wird der Schleifenrumpf nicht ausgeführt.

## `do ... while`

`do` führt seinen Rumpf einmal aus, bevor die Bedingung geprüft wird. Das abschließende Semikolon ist erforderlich:

```VeroScript
int count = 0;
do
{
	count += 1;
}
while (count < 3);
```

Die Bedingung muss vom Typ `bool` sein. Ein `continue` im Rumpf springt zur Bedingungsprüfung, während ein `break` die Schleife verlässt.

## `for`

Eine traditionelle `for`-Anweisung besteht aus einem Initialisierer, einer Bedingung und einem Iterationsausdruck:

```VeroScript
for (int i = 0; i < 10; ++i)
{
	print(i);
}
```

Eine im Initialisierer deklarierte Variable gilt im Gültigkeitsbereich der `for`-Anweisung. Bedingung und Iterationsausdruck können weggelassen werden, die Schleife muss jedoch weiterhin eine klare Abbruchbedingung besitzen.

Initialisierer- und Iterationsklausel dürfen jeweils eine kommagetrennte Ausdrucksliste enthalten, die von links nach rechts ausgewertet wird. Dies ist eine Besonderheit der `for`-Klauseln; VeroScript bietet keinen allgemeinen Komma-Operator. Der Initialisierer darf auch eine gleichartige Deklarationsgruppe wie `int index = 0, end = 3` verwenden; ihre Namen werden von links nach rechts sichtbar und gelten im Gültigkeitsbereich der `for`-Anweisung.

## Bereichsbasierte Schleifen

Bereichsbasierte Schleifen verwenden `:`, um über ein Array oder einen Container zu iterieren:

```VeroScript
array<int> values = array<int>{1, 2, 3};
for (int value : values)
{
	print(value);
}
```

Verwenden Sie eine Referenz-Schleifenvariable, um Elemente direkt an Ort und Stelle zu ändern:

```VeroScript
for (int& value : values)
{
	value += 1;
}
```

Map-Container unterstützen ebenfalls Schlüssel/Wert-Schleifenformen; die genauen Formen finden Sie in der Container-Referenz.

## `break` und `continue`

`break` verlässt die nächste umschließende Schleife oder `switch`-Anweisung. `continue` überspringt den Rest der aktuellen Iteration und zielt auf die nächste umschließende Schleife; ein `switch` ist kein Ziel für `continue`:

```VeroScript
for (int value : values)
{
	if (value < 0)
	{
		continue;
	}
	if (value == 100)
	{
		break;
	}
	print(value);
}
```

## `switch`

`switch` wählt einen `case`-Zweig anhand eines Ausdrucks aus. Die aktuelle Implementierung akzeptiert Ganzzahlen, Aufzählungen, Zeichenketten und breite Zeichenketten als `switch`-Werte:

```VeroScript
switch (state)
{
case 0:
	{
		print("off");
		break;
	}
case 1:
	{
		print("on");
		break;
	}
default:
	{
		print("unknown");
		break;
	}
}
```

VeroScript erlaubt kein unmarkiertes Durchfallen (Fallthrough). Verwenden Sie explizit `fallthrough`, wenn die Ausführung im nächsten `case` fortgesetzt werden soll:

```VeroScript
switch (value)
{
case 1:
	{
		print("one");
	}
	fallthrough;
case 2:
	{
		print("one or two");
		break;
	}
default:
	{
		break;
	}
}
```

`fallthrough;` muss die letzte direkte Anweisung seines `case` sein. Wenn Zweiginhalte mit geschweiften Klammern gruppiert werden, platzieren Sie es hinter diesem Block, außerhalb verschachtelter Blöcke, Bedingungen oder Schleifen.

<a id="exceptions"></a>

## Ausnahmen (Exceptions)

VeroScript trennt Skriptausnahmen von Engine- und Laufzeitfehlern. `throw expression;` löst jeden beliebigen Skriptwert außer `void` aus. Eine `try`-Anweisung muss innerhalb einer Funktion stehen und mindestens eine `catch`- oder `finally`-Klausel enthalten:

```VeroScript
int main()
{
	try
	{
		throw "failed";
	}
	catch (const string& message)
	{
		print(message);
	}
	finally
	{
		print("cleanup");
	}
	return 0;
}
```

`catch`-Klauseln werden in Quellcode-Reihenfolge geprüft. Ein typisierter Handler kann als `catch (Type name)`, `catch (const Type& name)` oder `catch (Type& name)` geschrieben werden. Der Bindungsname kann weggelassen werden, wie in `catch (Type)`. `catch (...)` akzeptiert jede Skriptausnahme, hat keine Bindung und muss die letzte `catch`-Klausel sein. Ein typisierter Handler passt auf den Typ des ausgelösten Werts; Klassen- und Schnittstellen-Handler akzeptieren zudem zuweisbare abgeleitete oder implementierende Objekte. Numerische Konvertierungen werden nicht durchgeführt, um ein `catch` passend zu machen.

Eine Wertbindung erzeugt eine Kopie. Eine Referenzbindung beobachtet den ursprünglichen Wert, sodass das Ändern einer beschreibbaren Referenz den weiter propagierbaren Wert beeinflusst. Ein alleinstehendes `throw;` ist nur innerhalb eines `catch`-Handlers gültig und wirft das ursprüngliche Ausnahmeobjekt erneut aus, nicht eine geänderte Wertkopie. Ein ausgelöster Wert propagiert durch Aufrufe hindurch, bis ein passender Handler gefunden wird.

`finally` kann auf die Handler folgen oder ohne `catch` stehen. Es wird ausgeführt, wenn die Steuerung den geschützten `try`- oder `catch`-Block verlässt – einschließlich regulärem Abschluss, `return`, Schleifensprüngen, Propagation von Skriptausnahmen und Propagation von Laufzeitfehlern. Nicht-lokale Sprünge aus `finally` heraus, wie `return`, `goto` oder ein `break`/`continue` auf eine äußere Schleife, werden vom Compiler abgelehnt.

Schleifen und verschachtelte `try`/`catch`-Blöcke innerhalb von `finally` sind erlaubt. Eine dort abgefangene Ausnahme lässt das ausstehende äußere `return` oder die äußere Ausnahme unberührt. Eine nicht abgefangene Skriptausnahme, die `finally` verlässt, ersetzt diesen ausstehenden Kontrollflusswechsel und propagiert zu einem umschließenden Handler. Diese Regeln gelten auch dann, wenn die Bereinigung einen Destruktor aufruft, der erneut Skriptcode ausführt.

Engine- und Laufzeitfehler sind keine Skriptwerte und können von `catch (...)` nicht abgefangen werden. Ein fehlgeschlagenes `assert` gehört zu diesen Laufzeitfehlern; `finally` wird während der Fehlerpropagation dennoch ausgeführt.

## `goto` und Sprungmarken

Eine Sprungmarke (Label) besteht aus einem Namen gefolgt von einem Doppelpunkt. `goto` springt zu dieser Marke:

```VeroScript
int main()
{
	goto done;

	print("not reached");

	done:
	print("done");
}
```

Behalten Sie `goto` lokalem Kontrollfluss vor, der wirklich davon profitiert; übermäßige Sprünge erschweren die Analyse einer Funktion.

## `return`

`return` beendet die aktuelle Funktion. Eine Funktion, die nicht `void` zurückgibt, muss auf jedem erreichbaren regulären Austrittspfad einen mit ihrem deklarierten Typ kompatiblen Wert zurückgeben; der Compiler analysiert Verzweigungen, Schleifen, `switch` (`break` und explizites `fallthrough;`), `goto`-Marken sowie `try`/`catch`/`finally` einheitlich zur Kompilierzeit. `int main()` gibt implizit `0` zurück, wenn der reguläre Ausgang ohne explizites `return` erreichbar ist. Eine `void`-Funktion kann ohne Ausdruck zurückkehren:

```VeroScript
int square(int value)
{
	return value * value;
}

void log_done()
{
	print("done");
	return;
}
```

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/language-basics/control-flow.md) · [de-DE](control-flow.md) · [es-ES](../../es-ES/language-basics/control-flow.md) · [fr-FR](../../fr-FR/language-basics/control-flow.md) · [it-IT](../../it-IT/language-basics/control-flow.md) · [ja-JP](../../ja-JP/language-basics/control-flow.md) · [ko-KR](../../ko-KR/language-basics/control-flow.md) · [pt-BR](../../pt-BR/language-basics/control-flow.md) · [ru-RU](../../ru-RU/language-basics/control-flow.md) · [zh-CN](../../zh-CN/language-basics/control-flow.md) · [zh-TW](../../zh-TW/language-basics/control-flow.md)
