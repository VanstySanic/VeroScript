# Python-Laufzeit und statische Werkzeuge

## Statistik für typisierte Schleifen

`native_typed_loop_executions` zählt Aufrufe nativer Kernel für typisierte
Schleifen, einschließlich eines Aufrufs, der nach dem Melden eines im Quelltext
sichtbaren Laufzeitfehlers endet. Es handelt sich um einen
Ausführungs-Beobachtungszähler, nicht um einen Erfolgszähler.

## Laufzeitadapter

`VeroScriptPython` stellt `Session`, `Value`, `Package`, beibehaltene Callables,
`HostParameter`, Host-Funktionen und Host-Klassen über `VeroScriptInterop`
bereit. Sessions und beibehaltene Callables sind wie dokumentiert auf ihren
Erstellerthread beschränkt und müssen explizit geschlossen werden. Native
Operationen geben den GIL frei, wo zulässig; Callbacks fordern ihn erneut an und
können im Zeitverlauf nebenläufig eintreten, sodass Callback-eigener Zustand
extern synchronisiert werden muss.

Die öffentliche Laufzeitoberfläche umfasst außerdem `ExternalReference` und
dessen Referenzart, `GenericHostClass`, `available_languages`, `get_language`,
`set_language` und `merge_catalog_directory`. Die Spracherkennung erfolgt anhand
des bereitgestellten Katalogbaums. Das Zusammenführen von Katalogen validiert
die Basislinie und bewahrt die Trennung zwischen Laufzeitdiagnosen und
UI-Texten des Host-Produkts; Python-Wrapper dürfen API-Namen, Katalogschlüssel
oder Referenzartwerte nicht übersetzen.

`Value` verwendet explizite Elementtypen für Arrays, Maps, geordnete Maps, Sets,
Queues, Stacks und Deques. Die Aufzählung liefert eigene Snapshots. Ausnahmen
in Mutations-Callbacks werden nach der nativen Mutation gemeldet und machen
diese nicht rückgängig. Vorzeichenbehaftetes `char`/`int8` wird als Python-`int`
im Bereich `-128..127` dargestellt. Zeichen-Map-Schlüssel und Set-Elemente
bewahren diese Darstellung in Snapshots, Nachschlagevorgängen und `to_python()`;
Eingaben außerhalb des Bereichs werden abgelehnt, nicht abgeschnitten.

## Statisches Frontend

`VeroScriptPythonFrontend` parst typisierte Python-Deklarationen, ohne
Eingabemodule zu importieren oder auszuführen. Es erfasst Quellbereiche,
Funktionen, Klassen, Enums, Felder, Parameter, Dekoratoren, Dokumentation,
Importe und normalisierte Typannotationen. Nicht unterstützte
Top-Level-Ausführung und nicht unterstützte verschachtelte Anweisungen schlagen
mit strukturierten Diagnosen fehl.

`VeroScriptPythonBindGen` verarbeitet diesen AST und erzeugt
Binding-Catalog-Metadaten, eine API-Referenz pro Eingabe sowie ein
Projektmanifest. `VeroScriptPythonTranspiler` senkt die unterstützte typisierte
Teilmenge nach VeroScript ab, löst bereitgestellte projektrelative Importe auf,
erzeugt Source Maps und validiert den vollständigen generierten Baum.

BindGen und Transpiler lehnen außerdem generierte Namen ab, die keine
ASCII-VeroScript-Bezeichner oder Sprachschlüsselwörter wie `do` sind. Diese
Prüfung greift auch dann, wenn die Compiler-Validierung deaktiviert ist. Der
Transpiler setzt ebenso das 32-stufige Anweisungs-Verschachtelungslimit des
Cores durch und gibt Python-`pass` als gültigen leeren VeroScript-Block aus.
Klassen und Top-Level-Funktionen, deren Namen mit `_` beginnen, werden nicht
exportiert und können von generierten öffentlichen Verträgen nicht referenziert
werden.
Vom Transpiler ausgegebene numerische Konstanten müssen endlich sein und in den
Bereich unsuffigierter vorzeichenbehafteter 32-Bit-Ganzzahlliterale des Cores
passen.
Python-Listen-, Set- und Dictionary-Literale werden nur als Initialisierer
typisierter Deklarationen akzeptiert und entsprechen der
Klammer-Initialisierer-Grammatik des Cores.
`Optional`-Annotationen und Python-Identitätsvergleiche werden abgelehnt, bis
die typisierte Teilmenge über einen Vertrag für nullable Typen verfügt. `None`
wird nur als leeres `return` aus einer `None`-zurückgebenden Funktion oder einem
Konstruktor ausgegeben.
`break` und `continue` erfordern eine umschließende ausgegebene `while`-Schleife.
Unterstützte ganzzahlige `IntEnum`- und `IntFlag`-Ausdrücke werden sicher auf
die vorzeichenbehafteten 64-Bit-Literale gefaltet, die die Core-Enum-Grammatik
verlangt.
`self` wird nur als Empfänger einer Instanzmethode in `this` umgeschrieben;
gewöhnliche Top-Level- und Static-Method-Bezeichner namens `self` bleiben
unverändert.
Funktionen ohne `void`-Rückgabe müssen auf jedem statisch unterstützten Pfad
zurückkehren. Annotierte lokale Variablen müssen direkt im Funktionsrumpf
deklariert werden; Deklarationen innerhalb von `if`- oder `while`-Blöcken werden
abgelehnt, um Geltungsbereichs-Abweichungen zwischen Python und VeroScript zu
verhindern.
Mehrdatei-Projekte lehnen Kollisionen exportierter Modulvariablen mit einer
anderen Modulvariablen oder einem Typ vor der Ausgabe ab, entsprechend dem
Core-Symbolnamensraum.

## Session-Ausführungsvertrag

Die Python-`Session`-Oberfläche spiegelt den nativen Session-Lebenszyklus wider.
Die Laufzeit-Einstiegspunkte sind `load_source`, `load_file`, `load_package`,
`reload_package`, `build_package_file`, `run`, `reload`, `diagnostics` und
`set_input`. `set_hot_reload_enabled` steuert zustandserhaltendes Neuladen,
während `request_cancellation` einen kooperativen Abbruch von einem anderen
Thread aus anfordert; ein aktiver Host-Callback wird dadurch nicht zwangsweise
unterbrochen. `set_jit_policy` und `jit_stats` legen dieselbe adaptive
Backend-Richtlinie und die Statistiken des letzten Laufs wie die Core-VM offen.
`CAPABILITIES` beschreibt Core-Dienste und wird mit `RuntimeCapabilities`
dekodiert. Fragen Sie `session.get_jit_backend_info()` für das ausgewählte
Modul ab: `native_code` meldet native Codeausgabe und `capabilities` ist eine
`JitBackendCapabilities`-Maske. Ihre Flags `NATIVE_CODE`, `PORTABLE_EXECUTION`,
`NATIVE_TYPED_LOOPS` und `DIRECT_SCALAR_CALLS` beschreiben das ausgewählte
Backend unabhängig von `HOST_PLATFORM`. `cost_model_vm_fallbacks` und
`native_typed_loop_executions` melden die entsprechenden Entscheidungen und
Ausführungen des letzten Laufs.

Der Python-Adapter leitet `reuse_session_code`, `enable_controlled_mixed`,
Cache-Limits und Statistiken an die native Session weiter. Pflegen Sie
Eignungs- und Generationsbuchführung in [C++-Session](../../../../../Cpp/Resources/Docs/Developer/de-DE/session.md#session-jit-cache);
die Python-seitige API, Standardwerte und Kontingentbedeutungen werden in
[Python-Session](../../User/de-DE/session.md#session-jit-cache) gepflegt.
Erzwingen Sie im Adapter keine separate Anforderung für von Null verschiedene
Zähler und deaktivieren Sie gesteuerte Wiederverwendung nicht.

## Werte, Aufrufe und Kanäle

`Value.channel` erstellt einen unbegrenzten oder begrenzten Kanal. `send`,
`try_send` und `send_for` sind die blockierenden, nicht blockierenden und
zeitbegrenzten Sendeformen; `receive`, `try_receive` und `receive_for` sind die
entsprechenden Empfangsformen, und `close_channel` schließt den
Synchronisationsendpunkt. Kanalwerte sind der explizite Mechanismus für den
Austausch zwischen Workern; gewöhnliche Skript-Globals bleiben worker-lokal.

Die Session-Aufrufoberfläche umfasst `has_function`, `has_method`, `call`,
`call_method`, `call_method_bypassing_interceptor`, `construct_object`,
`retain_callable`, `get_field`, `set_field`, `get_global`, `set_global` und
`apply_class_defaults`. Das Umgehen eines Einstiegs-Interceptors deaktiviert
keine Interceptoren für verschachtelte Aufrufe aus dem Methodenrumpf.

## Host-Bindings, Reflection und Persistenz

Zu den Registrierungs-Einstiegspunkten gehören `register_function`,
`register_annotation`, `register_type_alias`, `register_generic_host_type`,
`instantiate_generic_host_type`, `register_host_class`, `register_host_enum`,
`register_host_protocol` und `register_host_member`. Reflection- und
Binding-Exporte stehen über `export_reflection_json` und `export_bindings_json`
bereit.

`register_serializer`, `serialize_object`, `deserialize_object` und
`enumerate_object_references` teilen die Interop-Regeln für externe
Serialisierung und geliehene Referenzen. `set_mutation_callback` meldet Feld-
und Containermutationen, und `set_instance_call_interceptor` erhält das
aufgelöste Ziel und kann es fortführen oder behandeln. API-Namen,
JSON-Schlüssel, Typnamen und Diagnosen bleiben exakt und werden nicht
lokalisiert.

## Python-Threading-Grenze

Die blockierenden, zeitbegrenzten und nicht blockierenden Kanaloperationen geben
den Python-GIL frei, während die native Kanaloperation läuft. Dies verhindert,
dass ein wartender Kanal unbeteiligte Python-Threads blockiert, macht jedoch
weder eine `Session` noch ein `Value` allgemein threadsicher.
Session-Operationen behalten ihre nativen Eigentümerthread-Regeln bei.

`request_cancellation` ist die einzige Session-Operation, die ausdrücklich von
einem anderen Python-Thread aus sicher ist. Der Aufrufer muss das
`Session`-Objekt am Leben halten, bis die native Anforderung zurückkehrt.
Ausnahmen nativer Callbacks werden aufgezeichnet und nach der Aufrufgrenze
wieder nach Python konvertiert. Das Mapping der JIT-Statistiken enthält
`direct_native_calls` als separaten Zähler.

<!-- docs-navigation -->

---

[Entwicklerdokumentation](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/de-DE/index.md)

Sprache: [en-US](../en-US/runtime-and-tools.md) · [de-DE](runtime-and-tools.md) · [es-ES](../es-ES/runtime-and-tools.md) · [fr-FR](../fr-FR/runtime-and-tools.md) · [it-IT](../it-IT/runtime-and-tools.md) · [ja-JP](../ja-JP/runtime-and-tools.md) · [ko-KR](../ko-KR/runtime-and-tools.md) · [pt-BR](../pt-BR/runtime-and-tools.md) · [ru-RU](../ru-RU/runtime-and-tools.md) · [zh-CN](../zh-CN/runtime-and-tools.md) · [zh-TW](../zh-TW/runtime-and-tools.md)
