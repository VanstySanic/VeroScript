# Ereignismodul

Moduldatei: `delegate.vs`

Importieren mit:

```VeroScript
import "delegate.vs";
```

Verwenden Sie `std::delegate` und `std::multicast_delegate` in öffentlichen Skripten. Ihre unqualifizierten Schreibweisen bezeichnen dieselben Typen; für beide ist der Import von `delegate.vs` erforderlich. Alle Member verwenden klein geschriebene Namen.

## Unicast-Delegaten

`delegate` speichert einen einzelnen Handler mit bis zu drei Argumenten. Sein erster Typparameter ist der Rückgabetyp, gefolgt von den Aufrufargumenttypen:

```VeroScript
std::delegate<int, int> mitigate = std::delegate<int, int>();
mitigate.bind(function(int value) -> int => value / 2);
int result = mitigate.execute(10);
```

Das Modul stellt `delegate<R>`, `delegate<R, A>`, `delegate<R, A, B>` und `delegate<R, A, B, C>` bereit. Zu den Membern gehören:

| Member | Beschreibung |
| --- | --- |
| `bind(handler)` | Bindet oder ersetzt den Handler. |
| `unbind()` | Entfernt den aktuellen Handler. |
| `is_bound()` | Prüft, ob ein Handler gebunden ist. |
| `execute(...)` | Führt den Handler aus; löst eine Assertion aus, wenn kein Handler gebunden ist. |
| `execute_if_bound(...)` | Führt den Handler nur aus, wenn er gebunden ist, und gibt zurück, ob er ausgeführt wurde. |

`execute_if_bound` meldet, ob eine Ausführung stattgefunden hat; es gibt nicht das Ergebnis des Handlers zurück.

Der Handler-Slot ist privat. `unbind()` löscht die im Delegaten gespeicherte Handler-Referenz; verwenden Sie `is_bound()`, um den Zustand zu prüfen.

## Multicast-Delegaten

`multicast_delegate` speichert eine Liste von `void`-Handlern und unterstützt null bis drei Argumente:

```VeroScript
std::multicast_delegate<int> on_score = std::multicast_delegate<int>();
on_score.add(function(int value) -> void => print(value));
on_score.broadcast(42);
```

Zu den Membern gehören:

| Member | Beschreibung |
| --- | --- |
| `add(handler)` | Fügt einen Handler hinzu. |
| `remove(handler)` | Entfernt einen passenden Handler. |
| `broadcast(...)` | Ruft alle Handler in der Reihenfolge ihrer Registrierung auf. |
| `count()` | Gibt die Anzahl der Handler als nicht-negatives `int64` zurück. |
| `clear()` | Entfernt alle Handler. |

`broadcast` erstellt zunächst einen Snapshot der Handler-Liste, sodass Änderungen während eines Broadcasts die Aufrufmenge dieses Broadcasts nicht verändern.

Das Feld `handlers` von `multicast_delegate` ist im Quellmodul öffentlich. Bevorzugen Sie `add`, `remove` und `clear`, wenn Registrierungsreihenfolge und Snapshot-Semantik erhalten bleiben müssen.

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/standard-library/events.md) · [de-DE](events.md) · [es-ES](../../es-ES/standard-library/events.md) · [fr-FR](../../fr-FR/standard-library/events.md) · [it-IT](../../it-IT/standard-library/events.md) · [ja-JP](../../ja-JP/standard-library/events.md) · [ko-KR](../../ko-KR/standard-library/events.md) · [pt-BR](../../pt-BR/standard-library/events.md) · [ru-RU](../../ru-RU/standard-library/events.md) · [zh-CN](../../zh-CN/standard-library/events.md) · [zh-TW](../../zh-TW/standard-library/events.md)
