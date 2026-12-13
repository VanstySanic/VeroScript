# Python-Werte und Container

`Value` ist die Python-Grenze für einen explizit typisierten VeroScript-Wert.
Verwenden Sie ihn, wenn eine Skript-API eine feste numerische Breite, einen
Containertyp, ein veränderliches Referenzargument, ein Objekt-Handle oder einen
Wert erfordert, der nicht aus dem Python-Laufzeittyp abgeleitet werden soll.

Jedes `Value` besitzt sein natives Handle. Session-Operationen und beibehaltene
Callables hängen zusätzlich von der Lebensdauer der Session ab. Eigene
Host-Objekt-Werte und ihre Protokolle bleiben auch nach dem Schließen der
ursprünglichen Session nutzbar; siehe [Host-Bindings](host-bindings.md).

## Skalare

```Python
from veroscript import Value

count = Value(4, "int32")
count.value = 5
assert count.value == 5

wide = Value(2.5, "double")
text = Value("hello", "string")
```

Die Eigenschaften `kind`, `type_name` und `value` legen die aktuelle Darstellung
des Werts offen. Verwenden Sie `clone()`, um ein weiteres eigenes `Value`-Handle
zu erhalten. Es folgt der Laufzeit-Klonsemantik und garantiert keine tiefe Kopie.
Numerische Typen wie `int8`, `uint16`, `int64`, `float` und `double` bleiben an
der Interop-Grenze unterscheidbar.

`Value(None)` erzeugt einen VeroScript-`null`-Wert, und das Zuweisen von `None`
an einen Wert, dessen deklarierter Typ nicht nullable ist, löst `TypeError` aus.
Ein `null`-Wert ist nicht dasselbe wie ein ungültiges oder leeres Handle.

## Typisierte Container

Container-Factories erfordern Element- bzw. Schlüssel-/Werttypen. Dadurch sind
leere Container eindeutig und es entfällt das Python-seitige Raten von Typen:

```Python
numbers = Value.array("int", [1, 2, 3])
lookup = Value.map("string", "int", {"one": 1})
ordered = Value.map("string", "int", {"first": 1}, ordered=True)
unique = Value.set("int", [1, 1, 2])
pending = Value.queue("string", ["a"])
urgent = Value.priority_queue("int", [3, 1, 2])
history = Value.stack("int", [1, 2])
window = Value.deque("double", [1.0, 2.0])
channel = Value.channel("int")
```

Die unterstützten Factories sind `array`, `map`, `set`, `queue`,
`priority_queue`, `stack`, `deque` und `channel`. `len`, Iteration, Indizierung,
`get`, `contains`, `keys`, `values` und `items` stellen schreibgeschütztes
Python-Containerverhalten bereit. Die gewöhnlichen `map`- und `set`-Factories
verwenden Eindeutigkeitssemantik für Schlüssel bzw. Elemente; nutzen Sie die
VeroScript-Laufzeit oder ein Host-Binding, wenn eine Multi-Map oder ein
Multi-Set benötigt wird. `to_python()` konvertiert einen Wert in gewöhnliche
Python-Daten, sofern der Typ diese Konvertierung unterstützt.

Map- und Set-Iteration liefert eigene Snapshots. Skalare werden zu gewöhnlichen
Python-Werten; andere Elemente besitzen unabhängige eigene `Value`-Handles. Die
Reihenfolge einer gewöhnlichen Map oder eines Sets ist nicht festgelegt; eine
geordnete Map bewahrt die Reihenfolge der ersten Einfügung. Die aktuelle
Python-Wertoberfläche bietet absichtlich keine Durchschreib-Mutation von
Containerelementen; mutieren Sie über eine VeroScript-Funktion oder einen
Host-Callback.

Kanäle verwenden `send(value)`, `try_send(value)`, `send_for(value, timeout_ms)`,
`receive()`, `try_receive()`, `receive_for(timeout_ms)` und `close_channel()`.
`try_send` und `send_for` geben `bool` zurück; die nicht blockierenden und
zeitbegrenzten Empfangsmethoden geben einen Wert oder `None` zurück. `count`
meldet die aktuelle Anzahl ausstehender Elemente, `channel_capacity` meldet die
konfigurierte Kapazität und `channel_closed` meldet, ob der Kanal geschlossen
ist. Ein blockierender Empfang gibt den GIL frei. Der Elementtyp muss vom
Kanalvertrag der Laufzeit unterstützt werden.

## Veränderliche Referenzen

Deklarieren Sie einen Host-Parameter mit `HostParameter`:

```Python
from veroscript import HostParameter, Session, Value

with Session() as session:
	session.register_function(
		"bump",
		lambda value: setattr(value, "value", value.value + 1),
		parameters=(HostParameter("int", by_ref=True),),
	)
	session.load_source("int main() { int x = 4; bump(x); print(x); return 0; }", "ref.vs")
	value = Value(4, "int32")
	session.call("bump", value)
	assert value.value == 5
```

`by_ref=True` markiert eine veränderliche Skriptreferenz; `const_ref=True`
markiert eine schreibgeschützte Referenz. Ein Parameter kann nicht beide Flags
gleichzeitig setzen. Das Zurückschreiben von Referenzen folgt dem
Core-Laufzeitvertrag und findet nach einem fehlgeschlagenen Aufruf oder einem
expliziten Exit nicht statt.

## Objekte und Callables

`Session.construct` gibt ein `Value` zurück, das ein Skript- oder Host-Objekt
enthält. `get_field`, `set_field` und `call_method` arbeiten auf diesem Wert.
Ein Skript-Funktionswert kann beibehalten werden, solange seine besitzende
Session geöffnet bleibt:

```Python
from veroscript import Session

with Session() as session:
	session.load_source("""
int add(int left, int right) { return left + right; }
function(int, int)->int make_callback() { return add; }
void main() {}
""", "callback.vs")
	function_value = session.call("make_callback")
	with session.retain_callable(function_value) as callback:
		result = callback(20, 22)
		assert result == 42
```

Beibehaltene Callables legen `closed` und `is_valid` offen, sodass ein Host
einen explizit geschlossenen Wrapper von einem Callable unterscheiden kann,
dessen Skriptziel nicht mehr gültig ist. Sie sind standardmäßig auf den
Erstellerthread beschränkt. `weak_this=True` vermeidet es, den Empfänger
festzuhalten, wenn das Callable eine Methode ist; der Aufrufer muss dann jedoch
einen abgelaufenen Empfänger entsprechend dem Laufzeitergebnis behandeln.

## Lebensdauer und Fehler

`Value`-Instanzen besitzen ihre nativen Wert-Handles, die freigegeben werden,
sobald die Python-Objekte zerstört werden. Der Context-Manager steht für
Sessions und beibehaltene Callables zur Verfügung; ein `Value` hat keine
separate öffentliche `close()`-Methode. Ein von einer Session-Operation
zurückgegebener Wert gehört dem Aufrufer. `TypeMismatchError` zeigt an, dass der
Python-Wert oder der deklarierte Typ nicht zum VeroScript-Wertvertrag passt.

Eigene Python-Host-Werte behalten ihre Klon-, Gleichheits- und Hash-Callbacks,
solange sie leben, selbst wenn die Callbacks einen Referenzzyklus bilden oder
die ursprüngliche Session geschlossen wird. Automatische Session-Bereinigung auf
ihrem Erstellerthread bewahrt diese lebenden Protokolle. Verwenden Sie einen
Session-Context-Manager für deterministische Bereinigung; schließen Sie die
Session auf ihrem Erstellerthread, bevor Sie den letzten Wert an einen anderen
Thread übergeben.

`count`, `channel_capacity` und `channel_closed` sind schreibgeschützte
Eigenschaften ohne Klammern. Das folgende vollständige Beispiel läuft ohne
Ausgabe erfolgreich durch.

```Python
from veroscript import Value

channel = Value.channel("int", 1)
assert channel.channel_capacity == 1 and not channel.channel_closed
assert channel.try_send(42)
assert channel.count == 1
assert channel.receive() == 42
channel.close_channel()
assert channel.channel_closed
```

## Exakte Numerik

`RuntimeCapabilities.NUMERICS` zeigt Core-Bigint-/Rational-Unterstützung an.
Diese Werte bleiben opake `Value`-Instanzen mit `kind == "host_object"`;
`NumericKind(value.numeric_kind)` prüft auf `BIGINT`, `RATIONAL` oder `NONE`.
Sie werden ohne automatische Konvertierung in Python-Ganzzahlen oder
-Gleitkommazahlen als `Value` an Skripte und Host-Callbacks übergeben.

`session.numerics.bigint(text)`, `rational(text)` und
`parse(text, NumericKind.BIGINT)` parsen expliziten Text. `to_text(value)`
liefert kanonischen Text. `convert(value, type_name, exact_float=False)` gibt
ein `Value` zurück, das den angeforderten festen Ganzzahl-, `float`- oder
`double`-Typ bewahrt; Überlauf sowie eine ungenaue Konvertierung bei
`exact_float=True` lösen einen Fehler aus.

```Python
from veroscript import Backend, NumericKind, Session

with Session(backend=Backend.VM) as session:
	numerics = session.numerics
	integer = numerics.bigint("18446744073709551615")
	assert integer.numeric_kind == NumericKind.BIGINT
	assert numerics.convert(integer, "uint64").value == 18446744073709551615
	assert numerics.to_text(numerics.rational("6/18")) == "1/3"
```

`Session.set_numeric_limits` akzeptiert die Schlüsselwortargumente
`max_value_bits`, `max_input_bytes`, `max_output_bytes`, `max_scratch_bytes`
und `max_work_units`. Null wählt endliche Core-Standardwerte. Diese
Operationsbudgets begrenzen nicht den gesamten Prozessspeicher. Numerische
Session-Operationen erfordern eine Session im Leerlauf auf ihrem
Erstellerthread. Verwenden Sie innerhalb eines Host-Callbacks
`current_numerics()` für den geliehenen aktiven Kontext; dessen Methoden
schlagen außerhalb eines aktiven Callbacks fehl. Native numerische Operationen
geben den GIL frei. Eigenständige Python-AOT-Ausgabe unterstützt weder Bigint
noch Rational.

## Modulabhängige Werteigentümerschaft

Siehe [Interop-SDK — Modulabhängige Werteigentümerschaft](../../../../../../../VeroScriptInterop/Resources/Docs/User/de-DE/index.md#value-domain-confinement).

<!-- docs-navigation -->

---

[Benutzerdokumentation](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../en-US/values.md) · [de-DE](values.md) · [es-ES](../es-ES/values.md) · [fr-FR](../fr-FR/values.md) · [it-IT](../it-IT/values.md) · [ja-JP](../ja-JP/values.md) · [ko-KR](../ko-KR/values.md) · [pt-BR](../pt-BR/values.md) · [ru-RU](../ru-RU/values.md) · [zh-CN](../zh-CN/values.md) · [zh-TW](../zh-TW/values.md)
