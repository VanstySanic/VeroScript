# C++-Mapping

Binden Sie `VeroScriptJsonMapping.h` ein und linken Sie `VeroScript::Json`; Core wird nicht benötigt. Registrieren Sie Felder und Eigenschaften explizit mit `TObjectMapping<T>` und rufen Sie `TryEncode`/`TryDecode` auf. Die Ausgabe ändert sich nur bei Erfolg. `Decode` bereitet Konvertierungen vor regulärer Konstruktion und Zuweisung vor; ein Typ ohne Standardkonstruktor kann eine `shared_ptr<T>`-Factory bereitstellen. Nebeneffekte von Konstruktoren, Eigenschaften oder Konvertern außerhalb des Ergebnisses werden nicht zurückgerollt.

Feldnamen erlauben gültiges UTF-8 und NUL; Pfade verwenden RFC-6901-Escaping. Unbekannte Felder schlagen fehl, sofern `bIgnoreUnknownFields` nicht gesetzt ist; `FFieldOptions` steuert Pflichtfeld/Ignorieren/Serialisieren/Deserialisieren. Ein reines Ausgabefeld in der Eingabe schlägt fehl; ignorierte Felder werden übersprungen. Doppelte oder widersprüchliche Richtungen schlagen bei der Registrierung fehl. Fügen Sie Basisfelder explizit hinzu; statische Member und Eigenschaften werden nicht automatisch reflektiert, und nur registrierte `Property`-Zugriffsmethoden werden ausgeführt.

Booleans, Ganzzahlen bis 64 Bit, endliche Gleitkommazahlen und besessene UTF-8-Zeichenketten bewahren ihre JSON-Art. Ganzzahlen laufen nicht über `double`. `bExactFloatingPoint` lehnt Rundung ab; andernfalls ist geprüfte Gleitkommarundung erlaubt. `vector`/`list`/`deque`/feste Arrays werden auf Arrays abgebildet, feste Größen werden geprüft. `set` lehnt Duplikate ab, `multiset` behält sie bei; die Iterationsreihenfolge entspricht dem Vertrag des Containers. Eindeutige Maps mit Zeichenkettenschlüsseln werden standardmäßig auf Objekte abgebildet; andere Maps/Multimaps benötigen `bMapAsPairs`. `optional`/`shared_ptr`/`unique_ptr` akzeptieren `null`, gewöhnliche Werte nicht. Registrierte Enums verwenden Namen, sofern `bEnumsAsNumbers` nicht gesetzt ist, und lehnen weiterhin unregistrierte Werte ab. Nicht unterstützte unregistrierte Typen schlagen fehl, statt leere Objekte auszugeben.

`RegisterConverter<T>` liefert typisierte Encode-, Decode- und Schema-Callbacks. Rekursives `FMappingContext::Encode`/`Decode`/`Schema` teilt Pfad, Budget und Abbruch. Jeder Aufruf friert eine Registry-Momentaufnahme ein; Registry-Kopien teilen den Registrierungszustand, aber ein Ersetzen verändert keinen aktiven Aufruf. Der Konverter-Owner muss Code, Destruktor und RTTI am Leben halten. Zurückgegebene und verschachtelte gemappte `shared_ptr`s behalten das Konverter-Set des Aufrufs einschließlich Kopien und Aliasen auch nach der Zerstörung von Registry oder äußerem Objekt bei. Das Herausbewegen von Objekten per Wert oder die Verwendung eines anderen Kontrollblocks erfordert einen eigenen Code-Owner. Der RTTI-Owner des ersten Typschlüssels bleibt erhalten, bis Registry und Momentaufnahmen verschwunden sind; Callbacks und Factories werden vor den Ownern und außerhalb des Registry-Locks zerstört, auch bei fehlgeschlagener Einfügung.

Zyklen auf dem aktiven Pfad melden `json.cycle`; Mehrfachverwendung in getrennten Zweigen wiederholt Werte ohne Wiederherstellung der Graphidentität. `TryMappingSchema<T>(Input/Output, ...)` verwendet dieselben Felder/Richtungen, `$defs`/`$ref`, Ganzzahlbereiche, Längen und Enums. Ein fehlendes benutzerdefiniertes Schema ist ein Fehler. Konstruktionsinvarianten, benutzerdefinierte Vergleiche, Schlüsseleindeutigkeit bei Paar-Maps und exakte Gleitkommakonvertierung bleiben Prüfungen des Decoders. `FMappingOptions::Limits` und entliehenes `FWork` begrenzen kompakte JSON-Bytes, Tiefe, Knoten, Text und Zahlen. Fehler bewahren den ersten Fehler und Pfad; ein Abbruch committet keine Ausgabe.

```cpp
#include <VeroScriptJsonMapping.h>
using namespace VeroScript::Json;

struct Settings
{
	std::string Name;
	int Port = 8080;
};
FMappingRegistry registry;
FError error;
FFieldOptions required;
required.bRequired = true;
bool registered = TObjectMapping<Settings>("app::Settings")
	.Field("name", &Settings::Name, required)
	.Field("port", &Settings::Port)
	.Register(registry, error);

FJsonValue input;
std::shared_ptr<Settings> settings;
bool decoded = registered && TryParse("{\"name\":\"Vero\"}", input, error)
	&& TryDecode(input, settings, error, registry);
// Successful decoding preserves the constructed default port, 8080.
```

```cpp
FJsonValue input_schema, output_schema;
bool ok = TryMappingSchema<Settings>(EMappingDirection::Input, input_schema, error, registry)
	&& TryMappingSchema<Settings>(EMappingDirection::Output, output_schema, error, registry);
```

<!-- docs-navigation -->

---

[JSON](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../../en-US/Reference/native-mapping.md) · [de-DE](native-mapping.md) · [es-ES](../../es-ES/Reference/native-mapping.md) · [fr-FR](../../fr-FR/Reference/native-mapping.md) · [it-IT](../../it-IT/Reference/native-mapping.md) · [ja-JP](../../ja-JP/Reference/native-mapping.md) · [ko-KR](../../ko-KR/Reference/native-mapping.md) · [pt-BR](../../pt-BR/Reference/native-mapping.md) · [ru-RU](../../ru-RU/Reference/native-mapping.md) · [zh-CN](../../zh-CN/Reference/native-mapping.md) · [zh-TW](../../zh-TW/Reference/native-mapping.md)
