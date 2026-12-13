# 03: Werte, Bedingungen und Schleifen

Dieses Tutorial kombiniert Variablen, statische Typen, Verzweigungen und Wiederholungen in einem kleinen Punkterechner. Ziel ist es, ein Problem in Zustand, Entscheidungen und wiederholte Aktionen aufzuteilen.

## Schritt 1: Zustand vorbereiten

```VeroScript
int main()
{
	int total = 0;
	int count = 5;

	for (int i = 1; i <= count; i = i + 1)
	{
		total = total + i;
	}

	print("total={}", total);
	return 0;
}
```

`total` und `count` haben beide den Typ `int`. `i` existiert nur innerhalb der `for`-Schleife; ein lokaler Gültigkeitsbereich verhindert, dass temporärer Zustand in unbeteiligten Code gelangt.

## Schritt 2: Eine Entscheidung hinzufügen

```VeroScript
int main()
{
	int total = 0;
	int count = 5;

	for (int i = 1; i <= count; i = i + 1)
	{
		total = total + i;
	}

	if (total >= 15)
	{
		print("pass: {}", total);
	}
	else
	{
		print("retry: {}", total);
	}
	return 0;
}
```

Die Bedingung von `if` muss einen booleschen Wert liefern. Vergleiche liefern `bool`; verwenden Sie explizite Vergleiche, statt sich darauf zu verlassen, dass eine Ganzzahl als Bedingung behandelt wird.

## Schritt 3: Die Daten in ein Array verschieben

```VeroScript
int main()
{
	int scores[4] = {72, 88, 91, 65};
	int total = 0;

	for (int i = 0; i < len(scores); i = i + 1)
	{
		total = total + scores[i];
	}

	double average = to_double(total) / len(scores);
	print("average={}", average);
	return 0;
}
```

`scores` ist ein natives Array fester Größe. Seine Indizes beginnen bei `0`, und `len(scores)` gibt seine Länge zurück. Verwenden Sie `array<int>`, wenn sich die Anzahl der Elemente zur Laufzeit ändern muss.

## Schritt 4: Dezimalliterale ohne führende Null verwenden

Der Ganzzahlteil eines Gleitkommaliterals kann weggelassen werden, wenn auf `.` unmittelbar eine Dezimalziffer folgt. Das Suffix bestimmt weiterhin den Speichertyp: `.5f` ist ein `float`, während `.5` und `.5e2` `double`-Werte sind.

```VeroScript
int main()
{
	float ratio = .5f;
	double half = .5;
	double fifty = .5e2;

	print("ratio={}, half={}, fifty={}", ratio, half, fifty);
	return 0;
}
```

`0.5f` und `.5f` haben denselben Wert und Typ. Behalten Sie die Dezimalziffer nach dem Punkt bei; ein alleinstehender Punkt `.` dient weiterhin dem Member-Zugriff.

## Schritt 5: Eine Skriptausnahme behandeln

Verwenden Sie `throw` für einen Fehler, den das Skript beschreiben und von dem es sich erholen kann. Der Ausnahmewert kann Funktionsaufrufe überqueren und von einem passenden `catch` behandelt werden. `finally` dient Bereinigungsarbeiten, die unabhängig davon ausgeführt werden müssen, ob die Operation erfolgreich ist oder über eine Ausnahme beendet wird:

```VeroScript
void validate_score(int score)
{
	if (score < 0)
	{
		throw "score must not be negative";
	}
}

int main()
{
	try
	{
		validate_score(-1);
	}
	catch (const string& message)
	{
		print("handled: {}", message);
	}
	finally
	{
		print("cleanup");
	}
	return 0;
}
```

Dies gibt die behandelte Meldung und anschließend `cleanup` aus. Verwenden Sie einen typisierten Handler, wenn der Ausnahmetyp relevant ist; verwenden Sie `catch (...)` nur als letzten Auffangzweig. Ein bloßes `throw;` innerhalb eines Handlers wirft den ursprünglichen Wert erneut.

Ein vollständiges Beispiel für Ausnahmen finden Sie in [`examples/exceptions.vs`](../../../../../VeroScript/Resources/Scripts/examples/exceptions.vs).

## Schritt 6: Eine Invariante mit `assert` prüfen

`assert(condition[, message])` ist eine Laufzeitprüfung. Die Bedingung muss `bool` sein, und die optionale Nachricht muss `string` sein:

```VeroScript
int main()
{
	int total = 15;
	assert(total >= 0, "total must be non-negative");
	print("ready");
	return 0;
}
```

Eine wahre Bedingung setzt die Ausführung ohne Ausgabe fort. Eine falsche Bedingung meldet einen Laufzeitfehler und stoppt die aktuelle Ausführung; es handelt sich nicht um eine Skriptausnahme, sodass `catch (...)` sie nicht abfangen kann.

## Schritt 7: Vor der Zuweisung deklarieren (definite Zuweisung)

Eine explizit typisierte, veränderliche lokale Variable darf ohne Initialisierer deklariert werden, wenn jeder Kontrollflusspfad ihr vor dem ersten Lesezugriff einen Wert zuweist:

```VeroScript
int select_grade(int total)
{
	int tier;
	if (total >= 15)
	{
		tier = 1;
	}
	else
	{
		tier = 2;
	}
	return tier; // valid: both branches assign tier
}
```

Lässt ein Zweig `tier` unzugewiesen (etwa wenn der `else`-Zweig fehlt und `tier` gelesen wird), schlägt die Kompilierung mit einem Fehler zur definiten Zuweisung fehl. Lokale Variablen mit `const`, `auto` sowie Referenzen erfordern bei der Deklaration weiterhin einen Initialisierer. Beispiele zu konstanten Zweigen und Erstzuweisungs-Konstruktion von Structs finden Sie in [`examples/definite_assignment.vs`](../../../../../VeroScript/Resources/Scripts/examples/definite_assignment.vs).

## Die verwendeten Kontrollfluss-Konzepte

- `if` wählt einen Pfad anhand einer Bedingung.
- `for` wiederholt Arbeit mit expliziter Initialisierung, Bedingung und Fortschaltung.
- `try`/`catch` behandelt mit `throw` ausgelöste Skriptwerte, und `finally` führt Bereinigungen aus.
- `assert` prüft eine boolesche Invariante und meldet bei Fehlschlag einen Laufzeitfehler.
- `return` verlässt eine Funktion mit einem Ergebnis; das nächste Tutorial nutzt es intensiv.

## Übungen

1. Berechnen Sie die höchste und die niedrigste Punktzahl.
2. Zählen Sie nur Punktzahlen größer oder gleich `60`.
3. Ersetzen Sie das feste Array durch `array<int>` und verwenden Sie bereichsbasierte Iteration.
4. Ersetzen Sie ein Dezimalliteral wie `0.5` durch `.5` und verwenden Sie anschließend `.5f`, wo ein `float`-Wert erwartet wird.
5. Ergänzen Sie einen typisierten `catch`- und einen `finally`-Block für eine Funktion, die negative Punktzahlen ablehnt.
6. Fügen Sie ein `assert` mit Nachricht für eine Invariante in Ihrer Punkteberechnung hinzu.

Ein vollständiges Array-Beispiel finden Sie in [`examples/arrays.vs`](../../../../../VeroScript/Resources/Scripts/examples/arrays.vs). Die Referenzseiten sind [Variablen](../../../../../VeroScript/Resources/Docs/User/de-DE/language-basics/variables.md), [Kontrollfluss](../../../../../VeroScript/Resources/Docs/User/de-DE/language-basics/control-flow.md) und [Arrays](../../../../../VeroScript/Resources/Docs/User/de-DE/language-basics/arrays.md).

Weiter: [Funktionen und Sammlungen](04-functions-and-collections.md).

<!-- docs-navigation -->

---

[Tutorials](../index.md)

Sprache: [en-US](../../en-US/language/03-values-and-control-flow.md) · [de-DE](03-values-and-control-flow.md) · [es-ES](../../es-ES/language/03-values-and-control-flow.md) · [fr-FR](../../fr-FR/language/03-values-and-control-flow.md) · [it-IT](../../it-IT/language/03-values-and-control-flow.md) · [ja-JP](../../ja-JP/language/03-values-and-control-flow.md) · [ko-KR](../../ko-KR/language/03-values-and-control-flow.md) · [pt-BR](../../pt-BR/language/03-values-and-control-flow.md) · [ru-RU](../../ru-RU/language/03-values-and-control-flow.md) · [zh-CN](../../zh-CN/language/03-values-and-control-flow.md) · [zh-TW](../../zh-TW/language/03-values-and-control-flow.md)
