# Skript-Mapping

`VS::Json::converter<T>` konvertiert Skriptobjekte in einer aktiven VM und erzeugt Eingabe- sowie Ausgabeschemata. Registrieren Sie die native Erweiterung und übergeben Sie anschließend deren Bindings, Prozessoren, Abhängigkeiten und Owner vor der Kompilierung an die Modulumgebung. Der Projekteigentümer deklariert die Provider-Abhängigkeit `json`. Ein Katalog allein kann den Kompilierungsprozessor nicht installieren. Das native C++-Mapping ist unabhängig.

`write(value)` nimmt eine schreibgeschützte Referenz (`const T&`) entgegen. `write_with_options`/`read_with_options`/`try_write`/`try_read` und deren Optionsformen teilen denselben Vertrag: Gewöhnliche Fehler geben `false` mit `VS::Json::error` und unveränderter Ausgabe zurück; Erfolg löscht den Fehler. Abbruch, Zeitüberschreitung und nicht behebbare VM-Fehler beenden die Ausführung weiterhin.

Skalare `bool`-, Ganzzahl-, endliche Gleitkomma- und Zeichenkettenwerte behalten JSON-Typen und geprüfte Bereiche ohne Ganzzahl-zu-`double`-Konvertierung. Enums verwenden Membernamen, optional `JsonName`. Arrays, Deques, Queues, Stacks und Priority Queues nutzen die `values()`-Reihenfolge, Stacks von unten nach oben. Sets lehnen Duplikate ab; Multisets bewahren Mehrfachvorkommen. `map`/`ordered_map` mit Zeichenkettenschlüsseln verwenden Objekte; andere Maps und alle Multimaps erfordern `key_value_pairs`-Arrays. Öffentliche Instanzfelder von Structs und Klassen werden gemappt, Klassen dürfen `null` sein, und `VS::Json::value` bleibt unverändert. Die Reihenfolge von Hash-Containern folgt ihrem Vertrag; verwenden Sie geordnete Container für Einfügereihenfolge. Spezielle Host- oder Funktionstypen benötigen explizite Konverter.

Annotationen: `JsonName(value)` benennt Felder/Enum-Member um; `JsonIgnore` überspringt Eingabe/Ausgabe; `JsonRequired` verlangt Vorhandensein, wobei Nullability separat entschieden wird; `JsonSerializeOnly` lehnt Eingaben ab; `JsonDeserializeOnly` lässt Ausgaben weg; `JsonProperty(name,setter)` fügt einen expliziten parameterlosen `const`-Getter hinzu (kein Setter bedeutet nur Ausgabe); `JsonFactory(type)` verwendet `create(value,context)`; `JsonConverter(type)` wählt einen Adapter aus. Zugängliche geerbte öffentliche Felder werden einbezogen, statische/unzugängliche Felder ausgeschlossen, `const`-Felder sind nur für die Ausgabe bestimmt. Fehlende optionale Felder behalten regulär konstruierte Standardwerte. Doppelte Namen und widersprüchliche Regeln schlagen fehl. Unbekannte Felder schlagen fehl, sofern `set_ignore_unknown(true)` nicht gesetzt ist.

`mapping_options` stellt `ignore_unknown`/`numeric_enums`/`key_value_pairs`/`exact_floating` sowie Setter und `set_limits(depth,nodes)` bereit: Tiefe 1–256, Knoten positiv. Jede Wertekopie-Konfiguration erzeugt einen unabhängigen Konvertierungskontext. `instance_pointer` nutzt JSON-Pointer-Escaping. Klassenzyklen schlagen fehl; geteilte Referenzen in getrennten Zweigen wiederholen Werte. `Decode` committet einen neu konstruierten Wert erst bei Erfolg; Factories, Eigenschaften und Konverter können dennoch externen Zustand verändern.

Adapter implementieren statisches `encode(const Target&, VS::Json::value&, mapping_context)`, `decode(VS::Json::value, Target&, mapping_context)` und `schema(mapping_context)`. `custom_converter<Target,Adapter>` erfordert zusätzlich `create(value,context) -> Target`. Structs ohne Standardkonstruktor benötigen eine Factory/`create`; Klassen dürfen mit `null` beginnen. Verwenden Sie `context.fail`/`fail_range`/`adopt(error)`; `false` ohne Diagnose wird zu `Callback`. Verschachteltes `converter::encode`/`decode`/`schema_nested` teilt den Kontext. Benutzerdefinierte Schemata müssen die tatsächliche Konvertierung beschreiben.

`schema()` liefert das Eingabeschema; `schema_with_options(options,false)` liefert das Ausgabeschema. Erforderliche, ignorierte, unbekannte und verbotene Felder, Ganzzahlbereiche, Elemente, Enums und Nullability folgen der gewählten Richtung. Rekursive Typen verwenden `$defs`, ohne Konstruktoren auszuführen. `schema_nested` cacht nach Typ UND Richtung; das Umschalten von `set_schema_input` kann nicht die falschen Definitionen wiederverwenden.

Automatische Mappings zielen auf Typen ab, die direkt in einem Modul oder Namensraum deklariert sind. Lokale oder verschachtelte Datentypen erhalten keine Modul-Hilfsfunktionen; `JsonFactory`/`JsonConverter` melden dort die Scope-Einschränkung. Verwenden Sie `custom_converter` in einem zulässigen sichtbaren Scope. `JsonPolymorphic` generiert stattdessen statische Methoden in einer Nicht-Template-Tabellenklasse, die lokal oder verschachtelt sein darf. Generierte Deklarationen befolgen Eigentümerschafts-, Sichtbarkeits-, Konstruktions- und Zugriffsregeln. Felder, Aliase, Basen und Adapter werden in ihrem deklarierenden Modul aufgelöst; folgen Sie direkten Importen/Re-Exporten, Template-Stelligkeit/-Standardwerten und Modulpräzedenz. Bewahren Sie Typ- und Wert-Template-Parameter einschließlich Ganzzahl-, `bool`- und Enum-Werten sowie qualifizierter `constexpr`-Ausdrücke. Unterschiedliche geschlossene Typen haben unterschiedliche Schema-Caches; `static constexpr`-Felder bleiben ausgeschlossen.

Bibliotheken, die mit dem JSON-Prozessor gebaut wurden, behalten generierte Konvertierungsmethoden bei. Gewöhnliche `.vslib`-Bibliotheken können Konsumenten-Mappings für zugängliche öffentliche Felder erhalten, vorbehaltlich Konstruktions- und Zugriffsregeln. Sämtliche Generierung unterliegt weiterhin Prozessor-Operationen, Quellbytes und Arbeitsbudgets. Eigenständiges AOT und andere Hosts müssen ihren tatsächlich unterstützten Konvertierungspfad deklarieren; VM-Abdeckung ist keine plattformübergreifende Garantie.

```cpp
Description.Bindings = Registry.GetBindings();
Description.CompileProcessing.Registry = Registry.GetProcessors();
Description.AvailableDependencies = Registry.GetDependencies();
Description.Owners = Registry.GetOwners();
```

```VeroScript
struct Record
{
public:
	@JsonName(value="record_id") @JsonRequired int64 id = 7;
	string name = "default";
	@JsonIgnore int transient = 0;
};

int main()
{
	Record source = Record();
	VS::Json::value document = VS::Json::converter<Record>::write(source);
	Record result = VS::Json::converter<Record>::read(document);
	VS::Json::schema shape = VS::Json::compile_schema(VS::Json::converter<Record>::schema());
	assert(result.id == 7 && shape.is_valid(document));
	return 0;
}
```

```cpp
static bool encode(const Target& input, VS::Json::value& output, VS::Json::mapping_context context);
static bool decode(VS::Json::value input, Target& output, VS::Json::mapping_context context);
static VS::Json::value schema(VS::Json::mapping_context context);
```

<!-- docs-navigation -->

---

[JSON](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../../en-US/Reference/script-mapping.md) · [de-DE](script-mapping.md) · [es-ES](../../es-ES/Reference/script-mapping.md) · [fr-FR](../../fr-FR/Reference/script-mapping.md) · [it-IT](../../it-IT/Reference/script-mapping.md) · [ja-JP](../../ja-JP/Reference/script-mapping.md) · [ko-KR](../../ko-KR/Reference/script-mapping.md) · [pt-BR](../../pt-BR/Reference/script-mapping.md) · [ru-RU](../../ru-RU/Reference/script-mapping.md) · [zh-CN](../../zh-CN/Reference/script-mapping.md) · [zh-TW](../../zh-TW/Reference/script-mapping.md)
