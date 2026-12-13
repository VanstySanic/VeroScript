# 09: Nebenläufigkeit und Ereignisse

Geteilter Zustand ist die Stelle, an der Nebenläufigkeit schwierig wird. Dieses Tutorial sendet einen Wert über einen Kanal, statt eine gewöhnliche lokale Variable zu teilen, und nutzt anschließend ein Multicast-Delegate, um mehrere Handler zu benachrichtigen.

## Schritt 1: Einen Task einen Wert verarbeiten lassen

```VeroScript
import "concurrent.vs";

void worker(channel<int> input)
{
	int value = input.recv();
	input.send(value + 1);
}

int twice(int value)
{
	return value * 2;
}

int main()
{
	channel<int> pipe = channel<int>();
	int task_id = std::concurrent::spawn(worker, pipe);

	pipe.send(41);
	std::concurrent::join_task(task_id);

	int result = pipe.recv();
	assert(result == 42);
	task<int> doubled = std::concurrent::spawn_task<int>(twice, 21);
	assert(doubled.await() == 42);
	print(result);
	return 0;
}
```

Das erste Programm gibt `42` aus.

Der Task empfängt und sendet Werte über `channel<int>`. `std::concurrent::spawn` akzeptiert eine aufgelöste Skriptfunktion, eine statische Methode oder einen Funktionswert und gibt eine Task-ID zurück; `join_task` wartet auf den Abschluss. `spawn_task<T>` akzeptiert dieselben aufrufbaren Formen und liefert über `task<T>.await()` ein typisiertes Ergebnis. Aufrufbare Argumente und Lambda-Captures müssen übertragbare Werte wie Skalare, Zeichenketten oder Kanal-Handles sein; jeder Worker läuft in einer isolierten VM. `send`, `recv` und `close` sind gewöhnliche sichtbare freie Funktionen, die über die einheitliche Erweiterungsaufruf-Syntax von VeroScript aufrufbar sind. Gewöhnliche lokale Variablen ersetzen keinen Kanal zur Task-Kommunikation. Die Unterstützung aufrufbarer Tasks hängt vom Ausführungs-Backend ab; Einzelheiten zu den Grenzen finden Sie in der Nebenläufigkeitsreferenz.

Abbruch erfolgt kooperativ. Ein laufender Worker kann `std::concurrent::cancel_requested()` abfragen, nachdem ein anderer Programmteil `std::concurrent::cancel_task(id)` aufgerufen hat. Die Anforderung unterbricht keine blockierte Operation und erzwingt kein Beenden des Workers; `task<T>.cancel()` schließt zusätzlich den Ergebniskanal dieses Tasks.

## Schritt 2: Ein Ergebnis per Broadcast verteilen

```VeroScript
import "delegate.vs";

int main()
{
	multicast_delegate<int> on_result = multicast_delegate<int>();
	on_result.add(function(int value) -> void => print("log={}", value));
	on_result.add(function(int value) -> void => print("double={}", value * 2));

	on_result.broadcast(21);
	print("listeners={}", on_result.count());
	return 0;
}
```

Das zweite Programm gibt `log=21`, `double=42` und `listeners=2` in getrennten Zeilen aus.

Ein Multicast-Delegate speichert mehrere `void`-Handler. `broadcast` ruft sie in ihrer aktuellen Registrierungsreihenfolge auf – ideal, wenn ein Ergebnis mehrere unabhängige Reaktionen auslösen soll.

## Den passenden Mechanismus wählen

- Funktionsaufruf: Der Aufrufer kennt die Funktion und benötigt ein sofortiges Ergebnis.
- `delegate`: ein einzelner austauschbarer Handler.
- `multicast_delegate`: Benachrichtigung für mehrere Handler.
- `channel<T>`: Austausch von Werten zwischen Tasks.
- `spawn_task<T>`: ein aufrufbarer Task, der ein typisiertes, abwartbares Ergebnis liefert.
- `make_synchronized<T>`, Mutexe und Semaphore: explizite synchronisierte Handles für übertragbaren geteilten Zustand.

Achten Sie auf die Wartereihenfolge. Ein Sender, der auf einen Empfänger wartet, während der Empfänger auf den Sender wartet, ist das häufigste Deadlock-Muster. Entwerfen Sie den Nachrichtenfluss, bevor Sie `spawn` und `join_task` hinzufügen.

## Übungen

1. Ändern Sie `worker`, sodass er zwei Ganzzahlen empfängt und deren Summe zurücksendet.
2. Fügen Sie einen Handler hinzu, der nur ausgibt, wenn das Ergebnis größer als `40` ist.
3. Senden Sie eine Statuszeichenkette über `channel<string>` und schließen Sie den Kanal in der Funktion `main`.

<a id="host-driven-coroutine-example"></a>

### Optionale Übung: Eine Coroutine aus C++ steuern

Bereiten Sie eine frische C++-Session mit einem VM-Backend vor, das Coroutinen unterstützt. Folgen Sie der [C++-Session-Einrichtung](../../../../../Extensions/Language/Cpp/Resources/Docs/User/de-DE/embedding.md#host-driven-coroutines) und speichern Sie diesen Quellcode als `pause.vs`.

```veroscript
int two_steps()
{
	yield false;
	return 42;
}
```

1. Rufen Sie im Eigentümerthread der Session `session.SetCoroutinesEnabled(true)` auf und prüfen Sie, dass `true` zurückgegeben wird. Rufen Sie `session.LoadFile("pause.vs")` auf und prüfen Sie `bSuccess`. Dadurch wird die Funktion geladen, ohne sie auszuführen.
2. Deklarieren Sie `VeroScript::FCoroutineHandle handle` und rufen Sie `session.StartCoroutine("two_steps", {}, handle)` auf. Erwarten Sie `Yielded` und den booleschen Wert `false` aus `Value.Read()` des Ergebnisses.
3. Rufen Sie auf demselben Thread `session.ResumeCoroutine(handle)` auf. Erwarten Sie `Completed` und die Ganzzahl `42`. Setzen Sie beide beibehaltenen Ergebnisse zurück oder geben Sie sie frei, bevor Sie das Programm ersetzen oder die Session zerstören.

Ausführbare Beispiele: [`examples/concurrent_demo.vs`](../../../../../VeroScript/Resources/Scripts/examples/concurrent_demo.vs) und [`examples/delegates.vs`](../../../../../VeroScript/Resources/Scripts/examples/delegates.vs). Die vollständigen Regeln finden Sie unter [Nebenläufigkeit](../../../../../VeroScript/Resources/Docs/User/de-DE/standard-library/concurrent.md) und [Ereignisse](../../../../../VeroScript/Resources/Docs/User/de-DE/standard-library/events.md).

Weiter: [Pakete erstellen und eine Anwendung verteilen](../toolchain/10-packages-and-distribution.md).

<!-- docs-navigation -->

---

[Tutorials](../index.md)

Sprache: [en-US](../../en-US/standard-library/09-concurrency-and-events.md) · [de-DE](09-concurrency-and-events.md) · [es-ES](../../es-ES/standard-library/09-concurrency-and-events.md) · [fr-FR](../../fr-FR/standard-library/09-concurrency-and-events.md) · [it-IT](../../it-IT/standard-library/09-concurrency-and-events.md) · [ja-JP](../../ja-JP/standard-library/09-concurrency-and-events.md) · [ko-KR](../../ko-KR/standard-library/09-concurrency-and-events.md) · [pt-BR](../../pt-BR/standard-library/09-concurrency-and-events.md) · [ru-RU](../../ru-RU/standard-library/09-concurrency-and-events.md) · [zh-CN](../../zh-CN/standard-library/09-concurrency-and-events.md) · [zh-TW](../../zh-TW/standard-library/09-concurrency-and-events.md)
