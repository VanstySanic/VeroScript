# Python-Host-Bindings

Eigene Host-Objekt-`Value`-Instanzen und ihre Subtypprüfungen bleiben auch nach
dem Schließen der ursprünglichen `Session` sicher. Die Typauflösung verwendet
schwache Python-Klassenreferenzen. Werte mit Klon-, Gleichheits- oder
Hash-Protokollen behalten den Callback-Graphen, der für die Nutzung dieser
Protokolle — einschließlich als Map-/Set-Schlüssel — erforderlich ist, bis der
letzte zugehörige Wert freigegeben wird. Werte ohne diese Protokolle halten
weder unbeteiligte Klassen noch den Callback-Graphen der Session fest.

Registrieren Sie Host-Funktionen und -Klassen, bevor Sie Quelltext laden, der
auf sie verweist. Der Python-Adapter liefert stets eine explizite
VeroScript-Signatur; Callback-Annotationen allein definieren nicht den für das
Skript sichtbaren Typ.

## Typisierte Funktionen

```Python
from veroscript import HostParameter, Session, Value

with Session() as session:
	session.register_function(
		"py_add",
		lambda left, right: left + right,
		return_type="int",
		parameters=("int", "int"),
		documentation="Adds two integers.",
	)

	@session.host_function(
		"py_bump",
		parameters=(HostParameter("int", by_ref=True),),
	)
	def py_bump(value: Value) -> None:
		value.value += 1
```

Skalare Parameter werden in gewöhnliche Python-Werte konvertiert. Ein
veränderlicher `ref`-Parameter wird als `Value` übergeben, und das Zuweisen von
`.value` schreibt in das Skript zurück. `HostParameter` trägt außerdem einen
optionalen Namen und eine Dokumentation; `const_ref` legt eine schreibgeschützte
Referenz offen.

Die deklarierten Typnamen müssen gültige VeroScript-/Interop-Namen sein.
Verwenden Sie bei Bedarf rekursive Container- oder Funktionssignaturen, zum
Beispiel `array<int>`, `map<string, int>` oder `fn(int)->int` gemäß dem
Binding-Vertrag. Ein Host-Callback muss einen Wert zurückgeben, der mit seinem
deklarierten Rückgabetyp kompatibel ist.

## Python-gestützte Klassen

```Python
class Counter:
	def __init__(self, initial: int) -> None:
		self.value = initial

	def add(self, delta: int) -> int:
		self.value += delta
		return self.value

with Session() as session:
	counter = session.register_class("Counter", Counter)
	counter.constructor(parameters=("int",))
	counter.method("Add", "add", return_type="int", parameters=("int",))
```

`register_class` erstellt eine Host-Klassenbeschreibung. `HostClass` stellt
`constructor(...)`, `method(...)`, `static_method(...)`, `property(...)` und
`field(...)` für Konstruktoren, Instanz-/Static-Methoden,
Python-Property-Deskriptoren und gewöhnliche Attribute bereit.
Host-Klassenmember verwenden derzeit explizit beschriebene Signaturen.
Signaturen von Host-Funktionen und -Membern können Skalare, registrierte
Host-Objekte, `enum<Name>` sowie verschachtelte Container-Schreibweisen wie
`array<int>` und `map<string,PythonObject>` verwenden; nicht-skalare
Callback-Werte werden durch `Value` dargestellt. Host-Klassenmember akzeptieren
derzeit Wertparameter (`by-value`), während freie Funktionen zusätzlich
veränderliche skalare `ref`-Parameter und schreibgeschützte
`const_ref`-Parameter unterstützen.

`field(...)` legt ein gewöhnliches Instanzattribut standardmäßig über einen
Live-Getter und einen beschreibbaren Setter offen. Übergeben Sie
`writable=False` für schreibgeschützten Zugriff. `property(...)` ist für
Python-`property`-Deskriptoren gedacht und folgt dem Getter-/Setter-Vertrag des
Deskriptors.

`register_struct(...)` beschreibt einen Python-gestützten Typ mit Wertsemantik.
Registrieren Sie mit `protocol(...)` einen Klon-Callback, wann immer VeroScript
den Wert kopieren darf; ein als Map- oder Set-Schlüssel verwendeter Wert
benötigt außerdem Gleichheits- und Hash-Callbacks. Verwenden Sie
`register_enum(...)` für ein `IntEnum`- oder `IntFlag`-Host-Enum; ein einfaches
`enum.Enum` wird abgelehnt. Generische Host-Klassen- und Struct-Vorlagen werden
mit `register_generic_class(...)` oder `register_generic_struct(...)`
registriert und müssen vor dem Laden abhängigen Quelltexts explizit mit
`instantiate(...)` instanziiert werden. Für eine vererbbare Host-Klasse
übergeben Sie `inheritable=True` an `register_class(...)` und stellen über
`protocol(...)` eine `subclass_factory` bereit, wenn Skript-Unterklassen
verwaltete Instanzen erzeugen müssen.

Host-Objekte werden über den Interop-Wertvertrag referenzgezählt. Das
Python-Objekt bleibt verwurzelt, solange ein nativer Wert dessen Host-Payload
festhält.

Wird ein registrierter Host-Basistyp in einer Signatur verwendet, kann eine
verwaltete Instanz eines registrierten kompatiblen Subtyps über dieselbe
Host-Objekt-Grenze übergeben werden. Die Laufzeit nutzt bei der Typvalidierung
die registrierte Subtypbeziehung; sie leitet keine Kompatibilität aus einer
unbeteiligten Python-Klasse ab.

## Serialisierungs- und Mutations-Callbacks

Externe Serialisierung wird vor dem Laden von Quelltext registriert:

```Python
session.register_serializer(
	"Counter",
	1,
	lambda type_name, version, fields: str(fields["value"]).encode(),
	lambda data, version: {"value": int(data)},
)
```

Der Serialisierer erhält den modulqualifizierten Typnamen, die Mutationsversion
und das Feld-Mapping. Der Deserialisierer gibt Feldnamen zurück, die auf skalare
Python-Werte oder explizite `Value`-Objekte abgebildet sind. `serialize_object`
und `deserialize_object` führen die entsprechenden Operationen auf einer Instanz
aus.

`apply_class_defaults(instance)` wendet registrierte Klassenstandardwerte nach
dem Erzeugen oder Laden eines Objekts an. `set_mutation_callback` beobachtet
Feldschreibvorgänge und Containermutationen. Eine Callback-Ausnahme wird
gemeldet, nachdem die native Operation zurückgekehrt ist; sie macht eine bereits
erfolgte Mutation nicht rückgängig.

## Metadaten und Instanz-Interception

`register_annotation(...)` registriert ein Annotationsvokabular und dessen
zulässige Argumente. `register_type_alias(...)` registriert einen konkreten oder
generischen Typalias. Diese Deklarationen beeinflussen den Host-Vertrag und die
Reflection-Metadaten; sie leiten keine Callback-Signatur aus einer
Python-Typannotation ab.

Annotationsnamen werden standardmäßig exakt verglichen. Verwenden Sie
`register_annotation("@GuiWidget", case_sensitive=False)`, um die
ASCII-Groß-/Kleinschreibung in Prozessor-Abonnements und Skript-Reflection zu
ignorieren und gleichzeitig die Schreibweise aus dem Quelltext beizubehalten.
Argumentnamen und Metadatenschlüssel bleiben exakt. Überlappende Namensregeln
lösen `Error` aus und lassen die bestehende Registrierung unverändert. Diese
Registrierung installiert keinen Kompilierzeit-Prozessor.

`set_instance_call_interceptor(...)` erhält einen aufgelösten Instanzaufruf über
einen `InterceptContext`. Geben Sie `InterceptResult.UNHANDLED` zurück, um die
normale Implementierung zu verwenden, rufen Sie `context.proceed()` höchstens
einmal auf und geben Sie `InterceptResult.HANDLED` zurück, um mit diesem
Ergebnis fortzufahren, oder geben Sie `(InterceptResult.HANDLED, replacement)`
zurück, um das Ergebnis zu ersetzen. Geben Sie `InterceptResult.FAILED` zurück,
wenn der Aufruf fehlschlagen muss. Der Kontext ist nur gültig, während der
Interceptor-Callback läuft. Vertrauenswürdiger Host-Code kann
`call_method_bypassing_interceptor(...)` verwenden, wenn die Interception
übersprungen werden muss.

## Grenzen von Bindings und Callbacks

Die Session behält registrierte Callbacks, bis sie geschlossen wird.
Callback-Ausnahmen werden in `CallbackError` übersetzt und nicht über die native
ABI abgewickelt. Skript-Callbacks können auf Worker-Threads laufen; schützen Sie
gemeinsam genutzten Python-Zustand. Ein Worker-Callback darf keine auf den
Erstellerthread beschränkten Methoden von `Session` oder beibehaltenen Callables
aufrufen. Generische Host-Typen müssen instanziiert werden, bevor Quelltext
geladen wird, der sie nennt, und Host-Structs müssen die für ihre Wert- und
Schlüsselsemantik erforderlichen Protokolle bereitstellen.

<!-- docs-navigation -->

---

[Benutzerdokumentation](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../en-US/host-bindings.md) · [de-DE](host-bindings.md) · [es-ES](../es-ES/host-bindings.md) · [fr-FR](../fr-FR/host-bindings.md) · [it-IT](../it-IT/host-bindings.md) · [ja-JP](../ja-JP/host-bindings.md) · [ko-KR](../ko-KR/host-bindings.md) · [pt-BR](../pt-BR/host-bindings.md) · [ru-RU](../ru-RU/host-bindings.md) · [zh-CN](../zh-CN/host-bindings.md) · [zh-TW](../zh-TW/host-bindings.md)
