# Nebenläufigkeitsmodul

Moduldatei: `concurrent.vs`

Importieren mit:

```VeroScript
import "concurrent.vs";
```

## Kanäle

`channel<T>` ist ein gemeinsam genutzter Container für die Kommunikation zwischen Tasks. Die Standardbibliothek stellt generische Operationen für jeden übertragbaren Kanalelementtyp bereit:

| Funktion | Beschreibung |
| --- | --- |
| `std::concurrent::channel_send<T>(channel<T> ch, T value)` | Sendet einen Wert an einen Kanal. |
| `std::concurrent::channel_recv<T>(channel<T> ch)` | Empfängt einen Wert aus einem Kanal. |
| `std::concurrent::channel_close<T>(channel<T> ch)` | Schließt einen Kanal. |
| `std::concurrent::make_channel<T>(int64 capacity = 0)` | Erstellt einen unbegrenzten (`0`) oder einen begrenzten Kanal. |
| `ch.try_send(value)` / `ch.send_for(value, timeout_ms)` | Sendet ohne Blockieren oder mit Zeitlimit; gibt `false` zurück, wenn nicht gesendet werden kann. |
| `ch.try_recv()` / `ch.recv_for(timeout_ms)` | Gibt `optional<T>` zurück; leer bedeutet leerer Kanal, Zeitüberschreitung oder geschlossener Kanal. |
| `ch.pending()` / `ch.capacity()` / `ch.is_closed()` | Warteschlangentiefe und Kapazität geben nicht-negatives `int64` zurück (`0` bedeutet unbegrenzt); der Schließzustand gibt `bool` zurück. |

Die kürzeren Formen `send`, `recv` und `close` unterstützen sowohl Namespace-Aufrufe als auch Erweiterungssyntax: `ch.send(value)`, `ch.recv()` und `ch.close()`. `T` darf jeder kanalunterstützte Skalar (vorzeichenbehaftete/vorzeichenlose Ganzzahlbreiten, `float`, `double`, `bool`, `string` oder `wstring`) oder ein weiterer `channel<U>` sein. Verschachtelte Kanäle übergeben synchronisierte Fähigkeiten sicher zwischen isolierten Workern, ohne gewöhnliche veränderliche Objekte zu teilen. Das Empfangen aus einem offenen Kanal kann warten; setzen Sie Operationen, die ein gültiges Senden oder Empfangen erfordern, nach dem Schließen eines Kanals nicht fort.

Kanalwerte verwenden Shared-Handle-Semantik.

## Isolierte Tasks

<a id="task-initialization"></a>

In Top-Level-`--eval`-Code und während der globalen Initialisierung einer Worker-VM melden `spawn` und `spawn_task<T>` eine Diagnose, bevor ein weiterer Thread gestartet wird. Dies gilt für benannte und aufrufbare Ziele, einschließlich Starts aus Funktionen, die von einem Initialisierer aufgerufen werden. Worker initialisieren dennoch ihre eigenen Globals. Starten Sie Tasks aus `main` oder aus Code, der nach der Initialisierung aufgerufen wird, um das erneute Betreten eines globalen Initialisierers in einem Worker zu vermeiden.

`std::concurrent::spawn` startet einen isolierten Task und gibt eine Task-ID zurück. Der Worker-Einstiegspunkt muss zum Kanaltyp passen:

```VeroScript
import "concurrent.vs";

void worker(channel<int> ch)
{
	int value = ch.recv();
	ch.send(value + 1);
}

int main()
{
	channel<int> ch = channel<int>();
	int task_id = std::concurrent::spawn("worker", ch);
	ch.send(41);
	std::concurrent::join_task(task_id);
	int result = ch.recv();
	print(result);
	return 0;
}
```

`std::concurrent::join_task` wartet auf den Abschluss eines Tasks. Tasks sollten unterstützte Werte über Kanäle austauschen, statt gewöhnliche lokale Skriptvariablen direkt zu teilen.

`std::concurrent::spawn<T>` akzeptiert jeden unterstützten `channel<T>`, sofern der benannte Worker exakt die passende Einstiegssignatur besitzt:

```text
int std::concurrent::spawn<T>(string name, channel<T> ch);
```

## Typisierte Task-Ergebnisse

`std::concurrent::spawn_task<T>` gibt ein `task<T>` für Worker zurück, die genau ein Ergebnis über einen Ergebniskanal veröffentlichen:

```VeroScript
import "concurrent.vs";

void compute(channel<int> output)
{
	output.send(42);
}

int main()
{
	std::task<int> result = std::concurrent::spawn_task<int>("compute");
	int value = result.await();
	print(value);
	return 0;
}
```

Ein Zeichenketten-Einstieg benennt einen Worker mit der exakten Signatur `void compute(channel<T> output)`. Senden Sie vor der Rückkehr genau ein Ergebnis. Fehlende oder zusätzliche Ergebnisse sind nach Abschluss Fehler; ein vor dem Abschluss blockierter Worker benötigt weiterhin kooperative Abbruchsteuerung.

`task<T>` stellt diese Member für jeden unterstützten übertragbaren Kanaltyp bereit:

| Member | Beschreibung |
| --- | --- |
| `valid()` | Prüft, ob der Task noch aktiv ist. |
| `done()` | Prüft auf Abschluss ohne zu warten. |
| `await()` | Wartet auf den Task, empfängt ein Ergebnis und markiert ihn als inaktiv. |
| `await_for(timeout_ms)` | Nur eine Zeitüberschreitung beim Warten auf Abschluss gibt ein leeres `optional` zurück und hält den Task aktiv. Der Abschluss muss genau ein Ergebnis liefern; ein Fehlschlag ist ein Fehler. |
| `cancel()` | Bricht den Task kooperativ ab und schließt seinen Ergebniskanal. Die VM behält den Worker, bis er beendet ist. |

Kooperativer Abbruch beendet oder trennt einen Thread nicht zwangsweise. Ein mit `std::concurrent::spawn_task<T>` verwendeter Worker sollte das Schließen des Kanals beobachten und sich beenden; das Herunterfahren von VM/Sitzung wartet auf Worker, die einen Abbruch ignorieren, damit die Lebensdauer von Host-Callbacks sicher bleibt.

`task_group<T>` sammelt homogene Tasks und bietet `add`, `await_all` und `cancel_all`. Die entsprechenden freien Hilfsfunktionen sind `std::concurrent::when_all` und `std::concurrent::cancel_all`.

Die gewöhnliche VM-Ausführung verwendet eine isolierte Worker-VM pro Task. Dadurch werden weder eine einzelne Sitzung noch beliebige Skriptobjekte nebenläufig veränderlich. Kanäle akzeptieren bewusst nur übertragbare skalare Werte und Kanal-Handles. Das C++-AOT-Backend bewahrt die öffentliche API mithilfe nativer Threads und synchronisierter Kanäle.

## Aufrufbare Task-Einstiegspunkte

Nach dem Import von `concurrent.vs` kann eine aufgelöste Skriptfunktion, eine statische Methode oder ein Funktionswert (einschließlich eines Lambdas) direkt an `std::concurrent::spawn` oder `std::concurrent::spawn_task<T>` übergeben werden. Argumente dürfen unterschiedliche Typen haben und werden einmal von links nach rechts ausgewertet. Die festen Parameter des Callables und das Ergebnis `T` müssen nach regulärer Argumentkonvertierung exakt übereinstimmen. `std::concurrent::spawn` erfordert das Ergebnis `void`; `std::concurrent::spawn_task<T>` erfordert ein übertragbares Ergebnis `T`.

```VeroScript
import "concurrent.vs";

int twice(int value)
{
	return value * 2;
}

int main()
{
	std::task<int> work = std::concurrent::spawn_task<int>(twice, 21);
	int factor = 3;
	std::task<int> captured = std::concurrent::spawn_task<int>(
		[factor](int value) -> int => value * factor, 7);
	print(work.await());
	print(captured.await());
	return 0;
}
```

Argumente und Lambda-Captures dürfen übertragbare Skalare, Zeichenketten oder Kanal-Handles sein. Referenz- und `this`-Captures, Instanzmethoden, veränderliche Objekte, Arrays, `ref`-Parameter und Referenzrückgaben können die Worker-Grenze nicht überschreiten. Der Worker erhält eine isolierte VM und einen Eingabe-Snapshot. `await()` bleibt ein blockierendes Warten; es ist kein `async`-Schlüsselwort der Sprache. Ein aufrufbarer Worker kann nach `std::concurrent::cancel_task(id)` oder `task<T>.cancel()` den Zustand über `std::concurrent::cancel_requested()` abfragen. Ein Abbruch stoppt den Worker niemals zwangsweise. Die C++-, Python- und C#-AOT-Transpiler lehnen aufrufbare Einstiegspunkte derzeit zur Kompilierzeit ab; Zeichenketten-Einstiegspunkte bleiben entsprechend der bestehenden Unterstützung des jeweiligen Backends verfügbar.

## Synchronisationsfähigkeiten

`std::concurrent::mutex` und `std::concurrent::counting_semaphore` sind explizite Aliase synchronisierter Kanal-Handles. Sie können daher über einen verschachtelten Kanal versendet und von mehreren isolierten Worker-VMs genutzt werden.

| Funktion | Beschreibung |
| --- | --- |
| `std::concurrent::make_mutex()` | Erstellt einen entsperrten, nicht rekursiven Mutex. |
| `std::concurrent::mutex_lock`, `std::concurrent::mutex_try_lock`, `std::concurrent::mutex_lock_for`, `std::concurrent::mutex_unlock` | Sperrt oder entsperrt einen Mutex. Doppeltes Entsperren ist ein Laufzeitfehler. |
| `std::concurrent::make_semaphore(initial, maximum)` | Erstellt ein begrenztes zählendes Semaphor. |
| `std::concurrent::semaphore_acquire`, `std::concurrent::semaphore_try_acquire`, `std::concurrent::semaphore_acquire_for` | Belegt eine Genehmigung. |
| `std::concurrent::semaphore_release(value)` | Gibt eine Genehmigung frei; das Überschreiten des Maximums ist ein Laufzeitfehler. |

Für gemeinsam genutzten übertragbaren Zustand erstellt `std::concurrent::make_synchronized<T>(initial)` eine Kanalzelle mit Kapazität eins. `std::concurrent::synchronized_load`, `std::concurrent::synchronized_store`, `std::concurrent::synchronized_exchange` und `std::concurrent::synchronized_fetch_add` führen darauf serialisierte Operationen aus. Dies sind portable sperrbasierte Operationen; sie beanspruchen nicht die sperrfreien Garantien eines Hardware-`atomic<T>`.

## Abbruchanforderungen für Tasks

`std::concurrent::cancel_task(int id)` fordert den kooperativen Abbruch einer gültigen Task-ID an, ohne sie zu verbrauchen; `std::concurrent::join_task(id)` kann danach weiterhin warten. Eine ungültige ID ist ein Laufzeitfehler. `std::concurrent::cancel_requested()` ist nach der Anforderung innerhalb dieses Workers `true` und außerhalb eines Workers `false`. Ein Worker sollte dies rund um begrenzte Wartezeiten abfragen; es unterbricht keine blockierte Operation und beendet den Thread nicht. `task<T>.cancel()` schließt außerdem seinen Ergebniskanal.

`pending(ch)`, `capacity(ch)` und `task_group<T>.size()` geben ein nicht-negatives `int64` zurück. `std::concurrent::make_channel<T>` akzeptiert eine `int64`-Kapazität: `0` steht für unbegrenzt, positive Werte wählen einen begrenzten Kanal. Negative oder nicht darstellbare Kapazitäten sind Fehler; die tatsächliche Allokation unterliegt weiterhin Host-Limits. Task-IDs behalten den Typ `int`.

- [Grundlagen der Standardbibliothek](foundation.md)

<a id="concurrency-aot-boundary"></a>

Eigenständige AOT-Grenze: `task<T>`, `task_group`, `when_all` sowie `mutex`/`semaphore`/`synchronized` erfordern nun Core-Capability-Identitäts-, Eigentums- und Verbrauchsprüfungen, einschließlich `spawn_task` mit einem Zeichenketten-Einstieg. Eigenständiges C++-/Python-/C#-AOT lehnt diese Operationen vor der Ausgabeerzeugung ab; führen Sie sie über Core VM/Mixed/JIT aus. Bestehende Pfade für gewöhnliche Kanäle, Zeichenketten-`spawn` und `join` bleiben in C++/Python verfügbar.

Wenn eine besitzende Core-VM endet, unterbricht sie Core-Kanalwartezeiten in ihren eigenen Workern, bevor sie auf diese wartet (`join`). Das bestehende Schließen von Direktargument-Kanälen gilt weiterhin; die Herunterfahrbenachrichtigung schließt keine anderen Kanäle. Expliziter Abbruch bleibt kooperativ, abgetrennte Worker bleiben unabhängig, und blockierende Host-Callbacks erfordern die Kooperation des Hosts.

<a id="host-driven-coroutines"></a>

## Unterbrechen einer Host-gesteuerten Coroutine

In einer Coroutine-fähigen C++-Sitzung parkt `yield;` den Aufruf ohne Wert und `yield expression;` parkt ihn mit dem ausgewerteten Wert. `await taskExpression` wertet ein `task<T>` aus `concurrent.vs` einmal aus. Ist der Task noch ausstehend, kehrt die Kontrolle zum Host zurück. Nach der Fortsetzung liefert `await` sein Ergebnis. Gewöhnliches `task.await()` wartet synchron. Verwenden Sie einen fortsetzbaren Host. Globale, Feld- und lokal-statische Initialisierer, Konstruktoren, Destruktoren, `finally`-Blöcke und `constexpr`-Funktionen können nicht unterbrechen.

[Einrichtung der C++-Sitzung](../../../../../../Extensions/Language/Cpp/Resources/Docs/User/de-DE/embedding.md#host-driven-coroutines)

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/standard-library/concurrent.md) · [de-DE](concurrent.md) · [es-ES](../../es-ES/standard-library/concurrent.md) · [fr-FR](../../fr-FR/standard-library/concurrent.md) · [it-IT](../../it-IT/standard-library/concurrent.md) · [ja-JP](../../ja-JP/standard-library/concurrent.md) · [ko-KR](../../ko-KR/standard-library/concurrent.md) · [pt-BR](../../pt-BR/standard-library/concurrent.md) · [ru-RU](../../ru-RU/standard-library/concurrent.md) · [zh-CN](../../zh-CN/standard-library/concurrent.md) · [zh-TW](../../zh-TW/standard-library/concurrent.md)
