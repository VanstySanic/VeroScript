# 06: Referenzen, Referenzrückgaben und Lambda-Captures

Dieses Tutorial erklärt anhand mehrerer kleiner ausführbarer Programme den Unterschied zwischen einem Alias auf einen bestehenden Wert und einer Closure, die äußeren Zustand teilt. Referenzen sind nützlich, um ein vorhandenes Objekt oder Element direkt an Ort und Stelle zu verändern; Lambda-Captures bestimmen, wie eine Closure eine umschließende Bindung speichert.

## Schritt 1: Einen lokalen Referenz-Alias erstellen

```VeroScript
int main()
{
	int score = 40;
	int& alias = score;
	alias += 2;

	print("score={}, alias={}", score, alias);
	return 0;
}
```

`alias` ist keine zweite Ganzzahl. Es ist ein Referenz-Alias auf `score`, sodass Schreibvorgänge über `alias` direkt `score` verändern. Eine Referenz kann nach der Initialisierung nicht an eine andere Ganzzahl neu gebunden werden; verwenden Sie eine gewöhnliche Variable, wenn Sie einen unabhängigen Wert benötigen.

## Schritt 2: Eine Referenz an eine Funktion übergeben

```VeroScript
void add_one(int& value)
{
	value += 1;
}

int main()
{
	int value = 40;
	add_one(&value);
	print(value);
	return 0;
}
```

`int&` deklariert einen beschreibbaren Referenzparameter. Der Aufruf verwendet `&value`, um die Aliasing-Operation explizit zu machen. Für schreibgeschützten Zugriff verwenden Sie `const int&`; dies vermeidet eine Kopie und verhindert zugleich, dass die Funktion das Objekt über diese Referenz verändert.

## Schritt 3: Eine beschreibbare Referenz zurückgeben

Eine Referenz kann auch Rückgabewert einer Funktion sein, doch das zurückgegebene Objekt muss nach Ende des Aufrufs weiterhin existieren:

```VeroScript
int counter = 1;

int& counter_ref()
{
	return counter;
}

int main()
{
	counter_ref() += 4;
	int& alias = counter_ref();
	alias += 1;
	print(counter);
	return 0;
}
```

Dies gibt die globale Variable `counter` zurück, sodass der Aufrufer sie über das Ergebnis weiter verändern kann. Geben Sie niemals eine Referenz auf eine gewöhnliche lokale Variable zurück: Diese lokale Variable hat ihren Gültigkeitsbereich beim Verlassen der Funktion beendet. Containerelemente und Objektmember können ebenfalls per Referenz zurückgegeben werden, solange ihr Eigentümer gültig bleibt.

## Schritt 4: Einen Container über Referenziteration verändern

```VeroScript
int main()
{
	array<int> values = array<int>();
	values.push(1);
	values.push(2);

	for (int& value : values)
	{
		value += 10;
	}

	print(values[0]);
	print(values[1]);
	return 0;
}
```

`for (int& value : values)` macht `value` zu einem Alias auf jedes Array-Element, sodass Zuweisungen in der Schleife in das Array zurückgeschrieben werden. Ohne `&` erhält die Schleifenvariable eine Wertkopie, und Änderungen werden nicht zurückgeschrieben. Die Übergabe eines Elements per Index nutzt dieselbe explizite Form, etwa `add_one(&values[0])`.

## Schritt 5: Ein Lambda äußeren Zustand erfassen lassen

```VeroScript
function() -> int make_counter()
{
	int running = 40;
	return [&]() -> int
	{
		running++;
		return running;
	};
}

int main()
{
	function() -> int next = make_counter();
	print(next());
	print(next());
	return 0;
}
```

`[&]` erfasst verwendete umschließende lokale Variablen per Referenz. VeroScript hebt eine erfasste lokale Bindung in sicheren geteilten Speicher, sodass `next` auch nach der Rückkehr von `make_counter` sicher auf `running` zugreifen und es verändern kann.

Wenn nur eine Variable geteilt verändert werden soll, schreiben Sie `[&running]`. Für eine gemischte Richtlinie verwenden Sie `[=, &running]`, sodass andere Variablen per Wert und nur `running` per Referenz erfasst werden.

## Schritt 6: Den Empfänger einer Memberfunktion erfassen

Die Erfassung des Empfängers folgt der Semantik des jeweiligen Typs:

```VeroScript
class Counter
{
public:
	int value;

	function() -> int getter()
	{
		return function() -> int => value;
	}
};

struct Snapshot
{
	int value;

	function() -> int getter()
	{
		return function() -> int => value;
	}
};

int main()
{
	Counter counter = Counter();
	counter.value = 1;
	function() -> int live = counter.getter();
	counter.value = 2;

	Snapshot snapshot = Snapshot();
	snapshot.value = 3;
	function() -> int copied = snapshot.getter();
	snapshot.value = 4;

	print(live());
	print(copied());
	return 0;
}
```

Die Klassen-Closure behält das Objekt und gibt `2` aus; die Struct-Closure behält einen Wert-Schnappschuss und gibt `3` aus. Ein captureloses Lambda `[]` kann nicht auf `this` zugreifen.

## Zwischen den Varianten wählen

- Verwenden Sie einen gewöhnlichen Wert oder eine Wert-Erfassung, wenn Sie eine unabhängige Kopie benötigen.
- Verwenden Sie einen beschreibbaren Referenzparameter, wenn eine Funktion einen dem Aufrufer gehörenden Wert verändern muss.
- Verwenden Sie eine Referenz-Schleifenvariable, wenn eine Schleife Containerelemente direkt aktualisieren soll.
- Verwenden Sie eine Referenz-Erfassung, wenn eine zurückgegebene Closure weiterhin veränderlichen äußeren Zustand teilen soll.
- Ziehen Sie `const T&` für schreibgeschützten Zugriff ohne Kopieren großer Objekte in Betracht, solange das referenzierte Objekt lange genug lebt.

## Übungen

1. Schreiben Sie `swap_values(int& left, int& right)` und rufen Sie es mit `swap_values(&a, &b)` auf.
2. Verwenden Sie eine Referenz-Bereichsschleife über `array<int>`, um jedes Element mit `2` zu multiplizieren.
3. Fügen Sie `make_counter` ein per Wert erfasstes `step` hinzu und setzen Sie die Richtlinie `[=, &running]` um.
4. Versuchen Sie, eine Referenz auf eine gewöhnliche lokale Variable zurückzugeben, lesen Sie die `--check`-Diagnose und ändern Sie die Rückgabe auf eine globale Variable oder ein weiterhin gültiges Member.
5. Ändern Sie das Feld von `Counter` nach dem Erstellen der Closure und vergleichen Sie das Ergebnis mit dem der Struct.

Vollständige Regeln finden Sie unter [Referenzen und Referenzsemantik](../../../../../VeroScript/Resources/Docs/User/de-DE/language-basics/references.md) sowie [Lambdas und Funktionswerte](../../../../../VeroScript/Resources/Docs/User/de-DE/language-basics/lambdas.md). Ausführbare Beispiele sind [`examples/ref_foreach.vs`](../../../../../VeroScript/Resources/Scripts/examples/ref_foreach.vs), [`examples/reference_returns.vs`](../../../../../VeroScript/Resources/Scripts/examples/reference_returns.vs) und [`examples/lambda.vs`](../../../../../VeroScript/Resources/Scripts/examples/lambda.vs).

Weiter: [Module, Importe und der Präprozessor](07-modules-and-preprocessor.md).

<!-- docs-navigation -->

---

[Tutorials](../index.md)

Sprache: [en-US](../../en-US/language/06-references-and-captures.md) · [de-DE](06-references-and-captures.md) · [es-ES](../../es-ES/language/06-references-and-captures.md) · [fr-FR](../../fr-FR/language/06-references-and-captures.md) · [it-IT](../../it-IT/language/06-references-and-captures.md) · [ja-JP](../../ja-JP/language/06-references-and-captures.md) · [ko-KR](../../ko-KR/language/06-references-and-captures.md) · [pt-BR](../../pt-BR/language/06-references-and-captures.md) · [ru-RU](../../ru-RU/language/06-references-and-captures.md) · [zh-CN](../../zh-CN/language/06-references-and-captures.md) · [zh-TW](../../zh-TW/language/06-references-and-captures.md)
