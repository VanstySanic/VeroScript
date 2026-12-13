# C#-Werte und Besitzmodell

`VeroScriptValue` besitzt ein eigenständiges Interop-Wert-Handle; es ist kein untergeordnetes Objekt einer Sitzung. Geben Sie eigene Werte nach der Verwendung frei; `Clone()` erstellt ein weiteres eigenes Handle gemäß der Laufzeit-Klonsemantik, ohne eine tiefe Kopie zuzusichern. `Reset()` ersetzt den aktuellen Wert durch einen leeren Wert. Instanzen sind nicht sicher für nebenläufige Mutation oder Freigabe.

## Modulabhängige Nutzlasten

Ein eigenes Handle macht seine Nutzlast nicht unabhängig von einer Sitzung. Skriptobjekte und -funktionen sowie veränderliche Container mit Modulwert-Slots bleiben auf den Erstellungs-Thread der Sitzung beschränkt und werden unzugänglich, sobald diese geschlossen wird, selbst wenn sie leer sind. Vom Host erstellter Speicher mit solchen Slots bindet sich bei der ersten Verwendung durch eine Sitzung; bestehende gemeinsame Aliase folgen dieser Zugehörigkeit. `Clone()` hebt diese Einschränkungen nicht auf. VM-Worker-Callbacks dürfen nur unabhängige eigene Werte exportieren; leere Container mit Variant-/Funktions-Slots können nicht in externen eigenen Speicher geklont werden. Private entliehene Callback-Rückgaben können Werte weiterhin innerhalb des Workers weiterleiten. Geben Sie eigene Handles nach der Verwendung frei, auch nachdem ihre Sitzung geschlossen wurde.

## Skalare Werte

Die Wert-API hält numerische Breiten getrennt:

| Set-Methode | Get-Methode | Skripttyp |
| --- | --- | --- |
| `Set(sbyte)` | `GetInt8()` | `int8` |
| `Set(byte)` | `GetUInt8()` | `uint8` |
| `Set(short)` | `GetInt16()` | `int16` |
| `Set(ushort)` | `GetUInt16()` | `uint16` |
| `Set(int)` | `GetInt32()` | `int32` |
| `Set(uint)` | `GetUInt32()` | `uint32` |
| `Set(long)` | `GetInt64()` | `int64` |
| `Set(ulong)` | `GetUInt64()` | `uint64` |
| `Set(float)` | `GetFloat()` | `float` |
| `Set(double)` | `GetDouble()` | `double` |
| `Set(bool)` | `GetBool()` | `bool` |
| `SetString` | `GetString` | `string` |
| `SetWideString` | `GetWideString` | `wstring` |

`SetEnum(typeName, value)` und `GetEnum()` verarbeiten typisierte Enum-Werte. `Kind` und `TypeName` beschreiben die aktuelle Wertdarstellung.

`SetNull()` erzeugt den Skriptwert `nullptr`. `IsNull` prüft ausschließlich auf diesen Wert; nach `Reset()` ist `Kind` gleich `Invalid` und `IsNull` gleich `false`. Der Zugriff auf einen freigegebenen Wrapper wirft `ObjectDisposedException`. Typisierte native Aufrufe können einen Null-Host-Objektwert auf die deklarierte nullable Host-Referenz normalisieren; die empfangende API entscheidet weiterhin anhand ihrer Signatur, ob `null` zulässig ist.

Verwenden Sie `Set(VeroScriptValue)`, wenn Sie einen vollständigen Laufzeitwert statt eines Skalars zuweisen. Dadurch bleibt die Laufzeit-Identitätssemantik von Containern, Host-Objekten, Callables und Kanälen erhalten. Das Ziel muss beschreibbar sein; schreibgeschützte entliehene Werte können nicht als Ziel verwendet werden.

## Container

Verwenden Sie `SetArray`, `SetSequence`, `SetMap`, `SetSet` und `SetChannel` mit expliziten Typnamen. `VeroScriptValueKind` unterscheidet `Array`, `Queue`, `PriorityQueue`, `Stack`, `Deque`, `Map`, `OrderedMap`, `MultiMap`, `OrderedMultiMap`, `Set`, `MultiSet`, `OrderedMultiSet`, `Channel`, native Arrays und weitere Laufzeitwerte. Die artbewussten Überladungen `SetSequence(kind, ...)`, `SetMap(kind, ...)` und `SetSet(kind, ...)` wählen den exakten Laufzeit-Container aus. `SetMap(kind, ...)` akzeptiert `Map`, `OrderedMap`, `MultiMap` oder `OrderedMultiMap`; `SetSet(kind, ...)` akzeptiert `Set`, `MultiSet` oder `OrderedMultiSet`.

Gewöhnliche Maps ersetzen einen wiederholten Schlüssel, während Multi-Maps jede Schlüssel-/Wertzuordnung bewahren. Gewöhnliche Sets entfernen wiederholte Elemente, während Multi-Sets ihre Vielfachheit bewahren. Eine Priority-Queue normalisiert ihre Eingabe gemäß dem Laufzeitvertrag für Priority-Queues; ihre `top`- und `pop`-Operationen liefern zuerst das Element mit der höchsten Priorität.

`SequenceCount` und `GetSequenceElement` greifen auf Sequenzwerte zu. `MapCount` und `TryGetMapValue` lesen Maps. `SetCount` und `SetContains` fragen Sets ab. `EnumerateMap` und `EnumerateSet` besuchen schreibgeschützte Schnappschüsse, wenn die geladene Laufzeit `VeroScriptCapabilities.ContainerEnumeration` ankündigt.

```CSharp
using var key = new VeroScriptValue();
key.SetString("answer");
using var number = new VeroScriptValue();
number.Set(42);
using var map = new VeroScriptValue();
map.SetMap("string", "int", [key], [number]);

map.EnumerateMap((entryKey, entryValue) =>
{
	Console.WriteLine(entryKey.GetString());
	Console.WriteLine(entryValue.GetInt32());
});
```

Die Schlüssel- und Wertparameter eines Aufzählungs-Callbacks sind `VeroScriptBorrowedValue`-Instanzen. Sie laufen ab, sobald dieser Callback-Aufruf zurückkehrt; rufen Sie innerhalb des Callbacks `Clone()` auf, wenn ein Wert beibehalten werden muss.

Kanäle stellen `ChannelSend`, `ChannelTrySend`, `ChannelSendFor`, `ChannelReceive`, `ChannelTryReceive`, `ChannelReceiveFor` und `ChannelClose` bereit. `ChannelTrySend` gibt `bool` zurück; `ChannelSendFor` akzeptiert ein Timeout in Millisekunden. Die nicht blockierenden und zeitbegrenzten Empfangsmethoden geben einen eigenen Wert oder `null` zurück. `ChannelCount`, `ChannelCapacity` und `IsChannelClosed` melden den Kanalzustand. Ein blockierender Empfang folgt dem Laufzeit-Kanalvertrag und sollte nicht verwendet werden, solange der Erstellungs-Thread reaktionsfähig bleiben muss. Kanaloperationen werden durch die Laufzeit synchronisiert und können auf mehreren Threads laufen, solange der Wrapper ein Kanal bleibt; setzen, ersetzen oder geben Sie ihn nicht nebenläufig zurück oder frei.

## Host-Objekte

`SetHostObject(typeId, typeName, managedObject)` verankert eine verwaltete Nutzlast, solange der native Wert sie behält. Die Überladung mit `Func<string, bool> isType` kann kompatible Host-Untertypen bei Überladungs- und Typprüfungen melden. `GetHostObject()` gibt `VeroScriptHostObjectInfo` zurück; `GetHostObject<T>()` prüft den verwalteten Typ.

## Entliehene Werte und Callables

`VeroScriptBorrowedValue` ist nur für den aktuellen Callback-Bereich gültig. Es wird für native Callback-Rückgabewerte, Callback-Argumente, Mutationsereignisse, Containeraufzählung und Referenzbesucher verwendet. Speichern Sie es niemals; klonen Sie es, wenn der Wert den Callback überdauern muss.

`VeroScriptCallable` ist eine eigene beibehaltene Skriptfunktion oder ein Closure. Geben Sie es nach der Verwendung frei. Der Aufruf ist synchronisiert, doch der Aufruf ausschließlich auf dem Erstellungs-Thread ist der Standard; aktivieren Sie Thread-übergreifende Aufrufe nur dann, wenn das Callable und der gesamte zugehörige Host-Zustand dafür sicher sind. Bei `RetainCallable(..., ownerThreadOnly: false)` muss der Host den Aufruf mit jeder anderen Operation auf der zugehörigen Sitzung serialisieren; die interne Sperre des Callables schützt nicht die gesamte Sitzung.

## Thread-Zugehörigkeit von Callbacks

Verwenden Sie entliehene Kontexte und Werte ausschließlich auf dem Thread, auf dem ihr aktueller Callback läuft. Dies umfasst native Funktionen, Interceptoren, generische Factories, Serialisierung, Mutationen sowie Container- und Referenzbesucher. Der Zugriff von einem fremden Thread wirft `VeroScriptException` mit `WrongThread`; der Zugriff nach Rückkehr des Callbacks wirft `InvalidOperationException`. Klonen Sie eine zulässige unabhängige Nutzlast auf dem Callback-Thread, bevor Sie sie auf einen anderen Thread übertragen; das Klonen löst modulabhängige Nutzlasten nicht von ihrer Sitzung.

## Exakte numerische APIs

C# behält Core-`bigint`-/`rational`-Ergebnisse als opake `VeroScriptValue`-Host-Werte bei. `VeroScriptCapabilities.Numerics` meldet die native Funktion; es fügt keine automatische `System.Numerics.BigInteger`-Konvertierung und keinen öffentlichen verwalteten Numerikdienst hinzu. Verwenden Sie für diese Integration typisierte Skriptfunktionen oder die öffentliche native C-ABI.

<a id="managed-call-lifetime"></a>

## Lebensdauer verwalteter Aufrufe

Native Operationen behalten die verwalteten Wert- und Paket-Wrapper bei, die ihre Handles liefern, bis der Aufruf und das Kopieren der zurückgegebenen nativen Ansicht abgeschlossen sind. Dies umfasst Werte, die von einem `IReadOnlyList<VeroScriptValue>`-Indexer erzeugt werden, sowie Empfänger blockierender Kanaloperationen oder Besucher. Die beibehaltenen Wrapper sind Schnappschüsse: Das Ersetzen eines Argumentarray-Slots während eines Callbacks leitet das native `ref`/`out`-Zurückschreiben nicht auf den Ersatz um. Diese Lebensdauergarantien erlauben weder nebenläufige explizite Freigabe noch verlängern sie entliehene Callback-Bereiche.

<!-- docs-navigation -->

---

[Benutzerdokumentation](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../en-US/values.md) · [de-DE](values.md) · [es-ES](../es-ES/values.md) · [fr-FR](../fr-FR/values.md) · [it-IT](../it-IT/values.md) · [ja-JP](../ja-JP/values.md) · [ko-KR](../ko-KR/values.md) · [pt-BR](../pt-BR/values.md) · [ru-RU](../ru-RU/values.md) · [zh-CN](../zh-CN/values.md) · [zh-TW](../zh-TW/values.md)
