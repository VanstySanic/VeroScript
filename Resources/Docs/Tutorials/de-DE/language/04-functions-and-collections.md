# 04: Funktionen und Sammlungen

Wenn `main` größer wird, ist das Auslagern von Code mit klarer Verantwortung meist hilfreicher als das Hinzufügen weiterer Kommentare. Dieses Tutorial schreibt eine Summenfunktion und speichert eine variable Anzahl von Werten in `array<int>`.

## Schritt 1: Eine Summenfunktion schreiben

```VeroScript
int sum(array<int> values)
{
	int result = 0;
	for (int value : values)
	{
		result = result + value;
	}
	return result;
}

int main()
{
	array<int> values = array<int>();
	values.push(10);
	values.push(20);
	values.push(30);

	print("sum={}", sum(values));
	return 0;
}
```

Eine Funktionsdeklaration gibt Rückgabetyp, Namen und Parameter an. `sum` erhält ein `array<int>` und gibt ein `int` zurück.

## Schritt 2: Die Sammlung wachsen lassen

`array<int>()` erstellt ein leeres dynamisches Array, und `push` fügt ein Element am Ende an. Sie können auch geschweifte Initialisierung verwenden:

```VeroScript
int main()
{
	array<int> values = array<int>{10, 20, 30};

	values.push(40);
	for (int& value : values)
	{
		value = value + 1;
	}

	print("size={}", len(values));
	print("first={}", values[0]);
	return 0;
}
```

Die gewöhnliche Bereichsschleife `for (int value : values)` erhält eine Kopie jedes Elements. Durch Hinzufügen von `&` entsteht ein Alias auf das Element, sodass Änderungen in den Container zurückgeschrieben werden.

## Schritt 3: Einen Standardparameter verwenden

```VeroScript
void print_values(array<int> values, string label = "values")
{
	print(label);
	for (int value : values)
	{
		print(value);
	}
}

int main()
{
	array<int> values = array<int>{1, 2, 3};
	print_values(values);
	print_values(values, "numbers");
	return 0;
}
```

Standardparameter ermöglichen es Aufrufern, übliche Einstellungen wegzulassen. Der Standardwert muss mit dem Parametertyp kompatibel sein.

## Den passenden Container wählen

Beginnen Sie mit `array<T>` für geordnete, wachsende Daten. Ziehen Sie `map<K, V>` für Schlüsselsuche und `set<T>` für Eindeutigkeit in Betracht. Führen Sie keinen komplexeren Container ein, bevor das Zugriffsmuster ihn erfordert.

## Übungen

1. Schreiben Sie eine Funktion `average`, die für ein leeres Array `0.0` zurückgibt.
2. Schreiben Sie eine Funktion, die jeden negativen Wert mithilfe einer Alias-Bereichsschleife auf `0` setzt.
3. Speichern Sie Punktzahlen in einer `map<string, int>` und geben Sie die Punktzahl für einen Namen aus.

Siehe [`examples/dynamic_array.vs`](../../../../../VeroScript/Resources/Scripts/examples/dynamic_array.vs) und [`examples/ref_foreach.vs`](../../../../../VeroScript/Resources/Scripts/examples/ref_foreach.vs). Die Seite [Datentypen](../../../../../VeroScript/Resources/Docs/User/de-DE/language-basics/data-types.md) fasst die verfügbaren Container zusammen.

Weiter: [Structs, Klassen und Schnittstellen](05-structs-classes-and-interfaces.md).

<!-- docs-navigation -->

---

[Tutorials](../index.md)

Sprache: [en-US](../../en-US/language/04-functions-and-collections.md) · [de-DE](04-functions-and-collections.md) · [es-ES](../../es-ES/language/04-functions-and-collections.md) · [fr-FR](../../fr-FR/language/04-functions-and-collections.md) · [it-IT](../../it-IT/language/04-functions-and-collections.md) · [ja-JP](../../ja-JP/language/04-functions-and-collections.md) · [ko-KR](../../ko-KR/language/04-functions-and-collections.md) · [pt-BR](../../pt-BR/language/04-functions-and-collections.md) · [ru-RU](../../ru-RU/language/04-functions-and-collections.md) · [zh-CN](../../zh-CN/language/04-functions-and-collections.md) · [zh-TW](../../zh-TW/language/04-functions-and-collections.md)
