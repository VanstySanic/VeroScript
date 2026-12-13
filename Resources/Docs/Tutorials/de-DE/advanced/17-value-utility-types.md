# 17: Optionale Werte, schwache Referenzen und geteilte Struct-Handles

Dieses Tutorial erstellt ein kleines Beispiel zum Teilen von Zustand mit den vom Compiler bereitgestellten Hilfstypen von VeroScript. Sie lernen, wann `optional<T>`, `weak<T>`, `handle<T>` und `pair<T, U>` eingesetzt werden und wie sich ihre Wert- und Eigentumsregeln unterscheiden.

`shared<T>` ist die empfohlene Schreibweise für `handle<T>`; beide Namen bezeichnen exakt denselben Typ, einschließlich innerhalb von Containern, generischen Funktionen und `weak<T>`. `std::shared<T>` und `std::handle<T>` nutzen dieselbe Identität. Explizites `shared<T>()` konstruiert einen Nicht-Null-Wrapper; das Zuweisen von `nullptr` leert ein Handle. Bei einer Struct-Nutzlast kopiert die Konstruktion den Wert in den Wrapper, während das Kopieren eines geteilten Handles die Identität bewahrt. `weak<shared<T>>` beobachtet den Wrapper; `lock()` liefert ein starkes Handle auf dasselbe Objekt oder `nullptr` nach Ablauf. Prüfen Sie das Ergebnis von `lock()`, bevor Sie auf `.value` zugreifen. Die Schreibweise `shared` ist ein reservierter integrierter Typalias, kein Syntaxschlüsselwort. Wie bei den bestehenden weichen Generics-Regeln liefert ein benutzerdeklariertes `handle<T>` mit passender Stelligkeit den Typ hinter beiden Schreibweisen.

## Ziel

Am Ende sollten Sie in der Lage sein:

- ein möglicherweise fehlendes Ergebnis ohne Sentinel-Wert darzustellen;
- eine Klasse zu beobachten, ohne sie am Leben zu halten;
- eine Struct-Nutzlast über ein Klassen-Handle zu teilen;
- Map-Eintrags-Schnappschüsse von beschreibbaren Eintragsansichten zu unterscheiden.

Die vollständige Referenz finden Sie unter [Wert-Hilfstypen](../../../../../VeroScript/Resources/Docs/User/de-DE/language-basics/value-utility-types.md). Prüfen Sie jedes Beispiel vor der Ausführung mit `--check`.

## Schritt 1: Ein optionales Ergebnis darstellen

Verwenden Sie `optional<T>()` für ein leeres Ergebnis und `optional<T>(value)` für ein Ergebnis mit Wert. Prüfen Sie `has_value()`, bevor Sie `get()` aufrufen:

```VeroScript
optional<int> find_score(bool available)
{
	if (available)
	{
		return optional<int>(95);
	}
	return optional<int>();
}

int main()
{
	optional<int> missing = find_score(false);
	print(missing.value_or(0));

	optional<int> found = find_score(true);
	if (found.has_value())
	{
		print(found.get());
	}

	return 0;
}
```

`value_or` eignet sich, wenn ein Standardwert genügt. `get()` eignet sich nach einer expliziten Zustandsprüfung; der Aufruf auf einem leeren Optional schlägt per `assert` fehl. `try_cast<T>` nutzt dasselbe Ergebnismuster für fehlbare Konvertierungen.

## Schritt 2: Eine Klasse beobachten, ohne sie zu besitzen

Eine Klassenvariable ist ein starkes Handle. Ein `weak<T>`-Wert beobachtet dieses Objekt, hält es aber nicht am Leben:

```VeroScript
class Session
{
public:
	int id = 0;
};

int main()
{
	Session owner = Session();
	owner.id = 42;

	weak<Session> watcher = weak<Session>(owner);
	if (!watcher.expired())
	{
		Session locked = watcher.lock();
		print(locked.id);
	}

	owner = nullptr;
	print(watcher.expired());
	return 0;
}
```

`lock()` liefert ein starkes Handle, solange das Objekt lebt, und andernfalls ein Null-Handle. Prüfen Sie stets `expired()` oder das Ergebnis von `lock()`, bevor Sie auf Member zugreifen. Das Kopieren eines `weak`-Werts erzeugt eine weitere Beobachtung; das Zurücksetzen einer Kopie setzt eine andere nicht zurück.

## Schritt 3: Eine Struct-Nutzlast teilen

Eine Struct-Zuweisung kopiert normalerweise einen Wert. Wenn mehrere Programmteile eine gemeinsame Struct-Nutzlast verändern müssen, legen Sie sie in ein `handle<T>`:

```VeroScript
struct Point
{
	int x = 0;
	int y = 0;
};

void move_right(handle<Point> point)
{
	point.value.x += 1;
}

int main()
{
	shared<Point> first = shared<Point>(Point());
	handle<Point> second = first;

	first.value.x = 10;
	move_right(second);
	print(first.value.x);
	print(second.value.x);

	return 0;
}
```

Die Zuweisung eines `handle<T>` an ein anderes kopiert das Klassen-Handle, sodass beide Variablen dasselbe `value` sehen. `handle<T>(source)` kopiert stattdessen die Nutzlast in ein neues geteiltes Objekt. Das Zuweisen von `nullptr` leert das Handle. Das vollständige Beispiel ist [examples/handle_struct.vs](../../../../../VeroScript/Resources/Scripts/examples/handle_struct.vs).

## Schritt 4: Eine `pair`-Ansicht wählen

Map-APIs verwenden `pair<K, V>`. Das Ergebnis von `entries()` ist ein Array aus Wert-Schnappschüssen, sodass das Ändern eines Schnappschusses die Map nicht verändert. Direktes Iterieren über die Map mit `pair<K, V>&` liefert eine beschreibbare Eintragsansicht:

```VeroScript
int main()
{
	ordered_map<string, int> scores = ordered_map<string, int>();
	scores["alice"] = 95;
	scores["bob"] = 88;

	for (pair<string, int> snapshot : scores.entries())
	{
		print("{} -> {}", snapshot.first, snapshot.second);
	}

	for (pair<string, int>& entry : scores)
	{
		entry.second += 1;
	}

	for (auto& [key, value] : scores)
	{
		print("{} -> {}", key, value);
	}

	return 0;
}
```

Verwenden Sie `m.entries()`, wenn Sie eine Sammlung unabhängiger Eintragswerte benötigen. Verwenden Sie direkte Map-Iteration, wenn Sie Änderungen direkt in einen Eintrag schreiben müssen. Das vollständige Beispiel ist [examples/pair_map.vs](../../../../../VeroScript/Resources/Scripts/examples/pair_map.vs).

## Übungen

1. Ändern Sie `find_score` so, dass statt einer Ganzzahl eine `optional<string>`-Nachricht zurückgegeben wird.
2. Ergänzen Sie einen zweiten `weak<Session>`-Beobachter und prüfen Sie, dass das Zurücksetzen des einen den anderen nicht zurücksetzt.
3. Fügen Sie dem `handle<Point>`-Beispiel eine Funktion für `y`-Bewegungen hinzu und rufen Sie sie über das zweite Handle auf.
4. Ergänzen Sie eine `map<string, Point>` und aktualisieren Sie ein verschachteltes Feld über `pair<string, Point>&`.

## Merkpunkte

- `optional<T>` stellt einen leeren oder vorhandenen Wert dar und ist ein Werttyp.
- `weak<T>` beobachtet eine Klasse, ohne deren Lebensdauer zu verlängern.
- `handle<T>` teilt ein Klassenobjekt, dessen öffentliches Feld `value` die Nutzlast enthält.
- `pair<K, V>` aus `entries()` ist ein Wert-Schnappschuss; eine `pair`-Referenz aus direkter Map-Iteration schreibt direkt durch.

Weiter: [Den Standardnamensraum `std` verwenden](14-standard-namespace.md).

<!-- docs-navigation -->

---

[Tutorials](../index.md)

Sprache: [en-US](../../en-US/advanced/17-value-utility-types.md) · [de-DE](17-value-utility-types.md) · [es-ES](../../es-ES/advanced/17-value-utility-types.md) · [fr-FR](../../fr-FR/advanced/17-value-utility-types.md) · [it-IT](../../it-IT/advanced/17-value-utility-types.md) · [ja-JP](../../ja-JP/advanced/17-value-utility-types.md) · [ko-KR](../../ko-KR/advanced/17-value-utility-types.md) · [pt-BR](../../pt-BR/advanced/17-value-utility-types.md) · [ru-RU](../../ru-RU/advanced/17-value-utility-types.md) · [zh-CN](../../zh-CN/advanced/17-value-utility-types.md) · [zh-TW](../../zh-TW/advanced/17-value-utility-types.md)
