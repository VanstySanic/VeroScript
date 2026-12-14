# Interop SDK

## Kompatibilität der JIT-Statistiken

Setzen Sie `struct_size` auf `sizeof(vs_interop_jit_stats)`, bevor Sie `vs_interop_session_get_last_jit_stats` aufrufen. Zu kurze Puffer und Größe null werden abgelehnt. `native_typed_loop_executions` zählt Aufrufe nativer typisierter Schleifen-Kernel, einschließlich solcher, die nach Meldung eines im Quellcode sichtbaren Laufzeitfehlers enden. Es handelt sich nicht um einen Erfolgszähler.

`native_leaf_executions`, `native_cfg_executions`, `bridge_executions`, `linear_executions` und `vm_trampoline_executions` zählen tatsächliche gewöhnliche ausführbare Einstiege, einschließlich solcher, die durch Fehler oder Kontrollflusswechsel beendet werden. Die entsprechenden `*_entries`-Felder zählen kompilierte Artefakte. Dies sind Zähler für die letzte Ausführung; ein warmer Cache-Treffer kann ohne Kompilierung ausgeführt werden. `scalar_native_fast_path_calls` zählt native Fast-Path-Aufrufe des Hosts. Direkte Aufrufe und Aufrufe typisierter Schleifen sind verschachtelte Ereignisse und dürfen nicht als unabhängige Funktionsaufrufe addiert werden.

Die C-API stellt aggregierte Statistiken bereit. Optionale funktionsbezogene Diagnose-Snapshots, Fallback-Gründe und Zeitmessungen sind derzeit über Core/C++ verfügbar; die C-JIT-Richtlinie aktiviert diese Erfassung nicht.

`VeroScriptInterop` ist eine sprachneutrale Prozess-ABI für C, Python, C#, Rust und andere Adapter. Sie stellt VeroScript-Sessions, Werte, Aufrufe, Bindings und Pakete bereit, ohne von C++-Objektlayouts oder STL-Typen abzuhängen. Beginnen Sie für eine direkte C++-Einbettung mit [Host-Integration](../../../../../Extensions/Language/Cpp/Resources/Docs/User/de-DE/embedding.md); für eine sprachübergreifende oder stabile Grenze dynamischer Bibliotheken verwenden Sie das hier beschriebene SDK.

Funktionssignaturen, Strukturlayouts, Konstanten und Funktionsverfügbarkeit werden durch den ausgelieferten öffentlichen Header definiert. Diese Seite erläutert die Verträge und Verwendungsmuster; die vollständige Deklarationsliste entnehmen Sie diesem Header.

## ABI und Installation

Das SDK liefert einen öffentlichen Header `VeroScriptInterop.h`, der in C11 und C++17 gültig ist:

```c
#define VS_INTEROP_ABI_VERSION UINT32_C(0x00000102)
```

Dieses Release etabliert ABI 0.1.2 als vollständige Basislinie. Die oberen 16 Bit kodieren die Major-Version, die nächsten 8 Bit die Minor-Version und die untersten 8 Bit die Patch-Version. Bindings verlangen eine exakte Versionsübereinstimmung. Deskriptor- und Ausgabestrukturen beginnen mit `struct_size`; künftige kompatible Revisionen hängen Felder am Ende an. Feste Zeichenkettenansichten und Schlüssel-Wert-Paare besitzen absichtlich kein `struct_size`, da ihr Layout durch den Header festgelegt ist.

Das SDK-Paket enthält die Laufzeitbibliothek, den C11-Header und das CMake-Import-Target. Ein Adapter benötigt weder VeroScript-C++-Header noch eine STL-ABI.

```cmake
find_package(VeroScriptInterop CONFIG REQUIRED)
target_link_libraries(MyAdapter PRIVATE VeroScript::VeroScriptInterop)
```

Stellen Sie unter Windows die Laufzeit-DLLs des SDKs, Lokalisierungsressourcen und Laufzeit-Lizenzhinweise neben Ihrer ausführbaren Host-Datei bereit. Behalten Sie diese Dateien bei der Weitergabe der Anwendung bei; das alleinige Kopieren von `VeroScriptInterop.dll` lässt erforderliche Laufzeitabhängigkeiten aus. Beziehen Sie Integrationsbeispiele separat über die Dokumentations- und Quellverweise.

## Opakes Objektmodell

Die Schnittstelle verwendet opake Handles. Adapter dürfen deren Layout nicht inspizieren und modulverwalteten Speicher nicht mit dem System-Allokator freigeben.

| Handle | Zweck |
| --- | --- |
| `vs_interop_session` | Isolierte Lade-, Kompilier-, Ausführungs- und Aufruf-Session. |
| `vs_interop_value` | Skript-Skalar, Objekt, Container, Funktion oder Host-Objektwert. |
| `vs_interop_callable` | Skript-Callable, das über den aktuellen nativen Callback hinaus beibehalten wird. |
| `vs_interop_call_context` | Liest native Callback-Argumente, schreibt Referenzargumente und führt Callback-lokale verschachtelte Aufrufe aus. |
| `vs_interop_buffer` | Modulverwalteter Fehlertext, Paketbytes oder Serialisierungsausgabe; Freigabe mit `vs_interop_buffer_destroy`. |
| `vs_interop_package` | Validiertes `.vsapp`- bzw. `.vslib`-Paket im Speicher. |
| `vs_interop_intercept_context` | Empfänger, aufgelöstes Ziel und Argumente für einen Instanz-Interzeptor. |
| `vs_interop_generic_type_context` | Definiert einen konkreten generischen Host-Werttyp, Member und Protokolle. |
| `vs_interop_external_serialize_context` / `deserialize_context` | Kontexte für externe Objektserialisierungs- und -deserialisierungs-Callbacks. |

Der kleinste C-Ablauf lautet: Session erstellen, Konfiguration anwenden, Quellcode oder Datei laden, ausführen, Diagnosen lesen und zerstören.

```c
#include "VeroScriptInterop.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

static vs_interop_string_view view(const char* text)
{
	vs_interop_string_view result;
	result.data = text;
	result.size = (uint64_t)strlen(text);
	return result;
}

int main(void)
{
	vs_interop_session* session = NULL;
	vs_interop_session_options options = {0};
	options.struct_size = sizeof(options);

	if (vs_interop_session_create(&options, &session) != VS_INTEROP_STATUS_OK)
	{
		return 1;
	}

	const vs_interop_string_view source = view(
		"int main()\n"
		"{\n"
		"\tprint(\"hello\");\n"
		"\treturn 0;\n"
		"}");
	vs_interop_run_result load = {0};
	load.struct_size = sizeof(load);

	const vs_interop_status load_status = vs_interop_session_load_source(
		session,
		source,
		view("main.vs"),
		&load);

	if (load_status != VS_INTEROP_STATUS_OK || !load.success)
	{
		vs_interop_session_destroy(session);
		return 2;
	}

	vs_interop_run_result run = {0};
	run.struct_size = sizeof(run);
	const vs_interop_status run_status = vs_interop_session_run(
		session,
		VS_INTEROP_RUN_SCRIPT,
		&run);

	const int result = run_status == VS_INTEROP_STATUS_OK && run.success ? 0 : 3;
	vs_interop_session_destroy(session);
	return result;
}
```

Das Skript wird über C-Zeichenketten-Escaping übergeben. Echte Skripte sollten der Projektkonvention folgen: Tab-Einrückung, geschweifte Klammern auf eigenen Zeilen und ein `int main`-Einstiegspunkt.

## Status, Diagnosen und Exit-Semantik

Alle Aufrufe geben explizite `vs_interop_status`-Werte zurück. Häufige Statuswerte sind:

| Konstante | Bedeutung |
| --- | --- |
| `VS_INTEROP_STATUS_OK` | Der Aufruf wurde abgeschlossen. |
| `VS_INTEROP_STATUS_INVALID_ARGUMENT` | Ein Handle, Zeiger, eine Zeichenkettenansicht oder ein Array-Argument ist ungültig. |
| `VS_INTEROP_STATUS_WRONG_THREAD` | Eine Thread-Regel für eine Session oder ein Objekt wurde verletzt. |
| `VS_INTEROP_STATUS_ENGINE_ERROR` | Laden oder Ausführung ist fehlgeschlagen. |
| `VS_INTEROP_STATUS_TYPE_MISMATCH` | Eine Wertart oder ein Host-Typ stimmt nicht überein. |
| `VS_INTEROP_STATUS_CALLBACK_ERROR` | Ein Host-Callback hat einen Fehler gemeldet. |
| `VS_INTEROP_STATUS_UNSUPPORTED` | Der aktuelle Build stellt diese Fähigkeit nicht bereit. |
| `VS_INTEROP_STATUS_OUT_OF_MEMORY` / `BUFFER_TOO_SMALL` / `INTERNAL_ERROR` | Ressourcen-, Ausgabepuffer- oder interner Fehler. |

`vs_interop_run_result` enthält `struct_size`, `success`, `exit_requested`, `exit_code` und `diagnostic_count`:

- `success` meldet normale Kompilierung/Ausführung, nicht ob `exit_code` null ist;
- ein erfolgreiches `int main` kann einen Exitcode ungleich null zurückgeben;
- `exit_requested` wird nur durch ein explizites `exit(n)` gesetzt, einschließlich `exit(0)`;
- eine normale Rückkehr aus `int main` setzt `exit_requested` nicht;
- bei einem Fehler ist `exit_code` ein Engine- oder API-Fehlercode statt eines normalen Skript-Exitcodes.

Verwenden Sie `vs_interop_session_diagnostic_count` und `vs_interop_session_get_diagnostic`, um Diagnosen zu lesen. Jede Diagnose enthält `message`, `message_id`, `file_label`, `line` und `column`; Argumente lassen sich über die Funktionen für Diagnoseargumente und `format_diagnostic` lesen und formatieren. Zurückgegebene Zeichenkettenansichten besitzen die für die jeweilige Session-Operation dokumentierte Lebensdauer.

## Lokalisierung

Die Interop-Lokalisierung wird vom Core als ein prozessweiter Zustand verwaltet, und die Lokalisierungsoperationen selbst sind threadsicher. Sie ist keine unabhängige Einstellung pro `vs_interop_session`. Eine Sprachänderung wirkt sich auf Diagnosen aus, die danach vom Core formatiert werden, einschließlich `vs_interop_session_format_diagnostic`.

| Funktion | Zweck |
| --- | --- |
| `vs_interop_locale_set_language` | Wählt eine geladene Sprache über ein kanonisches oder normalisierbares BCP-47-Tag aus; liefert bei Erfolg `VS_INTEROP_STATUS_OK`. |
| `vs_interop_locale_get_language` | Gibt das tatsächlich passende kanonische Kultur-Tag zurück, zum Beispiel `en-US` oder `zh-CN`. |
| `vs_interop_locale_translate` | Gibt modulverwalteten UTF-8-Übersetzungstext anhand der geladenen Prozesskataloge zurück; unbekannte englische Meldungen werden unverändert kopiert. Freigabe mit `vs_interop_buffer_destroy`. |
| `vs_interop_locale_get_available_languages` | Gibt einen modulverwalteten UTF-8-JSON-Puffer mit den derzeit geladenen kanonischen Kultur-Tags zurück. |
| `vs_interop_locale_load_catalog_directory` | Validiert und ersetzt den vollständigen prozessweiten Lokalisierungsbaum. |
| `vs_interop_locale_merge_catalog_directory` | Validiert einen Baum und führt ihn in die aktiven Kataloge zusammen; `override_existing != 0` ersetzt bestehende Meldungs-IDs. |

Das Verzeichnis muss das Layout `<culture>/<component>.json` verwenden, wie in [Diagnoselokalisierung](../../../../../VeroScript/Resources/Docs/User/de-DE/localization.md) beschrieben, und eine vollständige `en-US`-Basis enthalten. Schlägt die Katalogvalidierung oder das Laden fehl, geben `load_catalog_directory` und `merge_catalog_directory` `VS_INTEROP_STATUS_ENGINE_ERROR` zurück und schreiben einen modulverwalteten Fehlerpuffer in `out_error`; ungültige Argumente, Allokationsfehler und interne Ausnahmen verwenden ihre jeweiligen Statuswerte. Geben Sie den Fehlerpuffer und den JSON-Puffer der verfügbaren Sprachen mit `vs_interop_buffer_destroy` frei. Die Zeichenkettenansicht aus `vs_interop_locale_get_language` gehört nicht dem Adapter; kopieren Sie sie, wenn sie behalten werden muss.

```c
/* The view(...) helper from the minimal workflow above is reused here. */
int ConfigureLocale(void)
{
	vs_interop_buffer* error = NULL;
	if (vs_interop_locale_load_catalog_directory(
			view("localization"),
			&error) != VS_INTEROP_STATUS_OK)
	{
		if (error != NULL)
		{
			vs_interop_buffer_destroy(error);
		}
		return 1;
	}

	if (vs_interop_locale_set_language(view("zh-CN")) != VS_INTEROP_STATUS_OK)
	{
		return 2;
	}
	return 0;
}
```

`vs_interop_locale_get_available_languages` gibt ein JSON-Array mit den derzeit geladenen kanonischen Kultur-Tags zurück. Ein Adapter sollte dieses Array verwenden, um eine Sprachauswahl zu befüllen, ohne das Host-Dateisystem erneut zu durchsuchen.

Adapter sollten prüfen, dass `vs_interop_get_capabilities()` `VS_INTEROP_CAP_LOCALIZATION` enthält, bevor sie diese optionalen Exporte aufrufen. Kataloge können vor dem Erstellen von Sessions oder während der Laufzeit des Prozesses geladen werden; ein Host, der einen Prozess über mehrere Threads oder Sessions teilt, sollte jedoch festlegen, wann Sprachwechsel zulässig sind, damit ein UI-Batch keine Sprachen mischt.

## Session-Konfiguration

`vs_interop_session_apply_config` akzeptiert `vs_interop_config`:

| Feld | Zweck |
| --- | --- |
| `import_paths` | Gewöhnliche Modulsuchpfade. |
| `implicit_import_paths` | Dateien, die implizit in jedes Quellmodul importiert werden; dies bearbeitet oder re-exportiert keine Quelldeklarationen. |
| `script_args` | Argumente, die an `main(string[] args)` übergeben werden. |
| `defines` | Objektartige Makros oder Definitionen für bedingte Kompilierung. |
| `stdlib_search_paths` | Such-Stammverzeichnisse für die Standardbibliothek. |
| `source_overlays` | Pfad-/Quellcode-Überschreibungen im Speicher. |
| `bytecode_cache_directory`, `use_bytecode_cache` | Speicherort und Schalter für den Bytecode-Cache. |
| `max_call_depth` | Rekursions-/Aufruftiefenlimit pro Lauf; `0` verwendet die Umgebung oder den Standardwert. |
| `max_instructions` | Maximale VM-Instruktionen pro Ausführung; `0` bedeutet unbegrenzt. |
| `timeout_milliseconds` | Echtzeit-Ausführungslimit; `0` bedeutet unbegrenzt. |
| `execution_backend` | `VM = 0`, `Mixed = 1`, `JIT = 2`. |
| `predefined_macros` | Strukturierte funktionsartige Makros mit Name, Parametern, Rumpf, Quellname und Variadic-Flag. |
| `allow_circular_imports` | Ob zyklische Importe erlaubt sind; standardmäßig aktiviert. |
| `allow_project_wide_access` | Ob nicht exportierte Deklarationen projektweit geteilt werden dürfen; standardmäßig deaktiviert. |
| `enable_execution_control` | Installiert das kooperative Abbruch-Token; eine erfolgreiche Konfiguration setzt eine vorherige Abbruchanforderung zurück. |
| `capability_policy_enabled` | Aktiviert die Nebenwirkungsrichtlinie der Standardbibliothek. |
| `allowed_script_capabilities` | Bitmaske aus `FILE_READ`, `FILE_WRITE`, `FILE_DELETE`, `ENVIRONMENT_READ`, `ENVIRONMENT_WRITE`, `CONSOLE_INPUT`, `CONSOLE_OUTPUT`, `TASK_SPAWN` und `PROCESS_DIRECTORY_CHANGE`. Wird nur bei aktivierter Richtlinie verwendet. `chdir` benötigt sowohl `ENVIRONMENT_WRITE` als auch `PROCESS_DIRECTORY_CHANGE`. |

`max_instructions` und `timeout_milliseconds` sind kooperative Limits pro Ausführung; null deaktiviert das jeweilige Limit. Ein Limit ungleich null oder `enable_execution_control` erfordert kooperative Prüfungen auf der VM oder einem geeigneten gesteuerten JIT-Pfad. Gesteuerter Mixed-Modus verwendet standardmäßig die VM; setzen Sie `vs_interop_jit_policy.enable_controlled_mixed` erst nach Vermessung der Ziel-Workload. Explizite JIT-Auswahl ist von diesem Schalter unabhängig. Fragen Sie das Bit `VS_INTEROP_JIT_CAP_CONTROLLED_EXECUTION` des gewählten Backends sowie den Zähler `controlled_native_executions` des letzten Laufs ab; nicht unterstützte oder VM-bevorzugte Einstiege behalten den gesteuerten VM-Fallback bei. `vs_interop_session_request_cancel` ist threadsicher und fordert den Abbruch einer Session mit aktivierter Ausführungssteuerung an. Es gibt `VS_INTEROP_STATUS_INVALID_ARGUMENT` zurück, wenn die Ausführungssteuerung nicht aktiviert ist, und beendet keinen bereits laufenden nativen Callback gewaltsam. Halten Sie die Session am Leben, bis die Anforderung zurückkehrt.

Ist `capability_policy_enabled` ungleich null, werden den Standardbibliotheks-Builtins nur die Bits in `allowed_script_capabilities` gewährt. Host-Callbacks liegen außerhalb dieser Richtlinie und müssen ihre eigene Autorisierung durchsetzen. Prüfen Sie `VS_INTEROP_CAP_EXECUTION_GOVERNANCE`, bevor Sie sich auf diese optionalen Governance-Funktionen verlassen.

`vs_interop_jit_policy` steuert Hotness-Schwellenwerte im Mixed-Backend, maximale Kompilierversuche, Cache-Kapazität und Eager-Compile-Budget. `vs_interop_session_get_last_jit_stats` liefert die Zähler der letzten Ausführung für Kompilierung, Cache, Dispatch, Fallback, Budget-Überspringungen, Fast-Path und `direct_native_calls`. `direct_native_calls` zählt generationsgebundene JIT-Aufrufe, die einen weiteren nativen Einstieg erreichten, ohne die VM-Wertbrücke zu durchlaufen.

### Wiederverwendbarer Session-Code-Cache

Prüfen Sie zunächst `VS_INTEROP_CAP_SESSION_JIT_CACHE`. Diese optionale Fähigkeit stellt `vs_interop_jit_cache_limits` und `vs_interop_jit_cache_stats` sowie die Session-Funktionen zum Setzen/Abfragen von Limits und zum Abfragen von Statistiken bereit. Initialisieren Sie `struct_size` für jede übergebene oder empfangene erweiterbare Struktur. Die Standardlimits betragen 8 MiB nativen Code und 32 MiB gesamte beibehaltene Payload; ein Limit von null deaktiviert die Beibehaltung für diese Ressource. Dieser Cache ist vom Bytecode-Cache getrennt und behält kompilierten Code für geeignete gewöhnliche Run-, EvalOnce- und Funktionsaufrufe bei. Seine Statistiken sind bereinigte kumulative Kontextwerte, keine Live- oder prozessweiten Speichermessungen. Eine Neukonfiguration oder Kontextinvalidierung löscht beibehaltenen Code, während ein Ressourcenlimit sicher auf VM-Ausführung zurückfällt, ohne die Skriptsemantik zu verändern.

Für die Wiederverwendung muss `vs_interop_jit_policy.reuse_session_code` ungleich null sein (Standard). Ein Policy-Budget von null für `max_compile_attempts` oder `max_cached_entries` bedeutet unbegrenzt für diesen Zähler; die Aufbewahrungslimits für nativen Code und Payload gelten weiterhin.

Voraussetzung sind ein effektives Nicht-VM-Backend und eine stabile Binding-Revision. Persistente und Hot-Reload-Sessions können generationsgebundenen Code wiederverwenden. Änderungen an nativen Bindings, Instanz-Interzeptoren oder Mutations-Callbacks machen beibehaltenen Code ungültig. Debugging, beibehaltene Initialisierung und begrenzte Bereinigung nutzen die VM. Gesteuerte Ausführung kann kompatiblen gesteuerten Code samt Governance-Identität über Aufrufe hinweg beibehalten; das Kompilierungskontingent des Kontexts wird dadurch nicht zurückgesetzt.

### Öffentliche Makros und Pakete

`defines` und `predefined_macros` initialisieren jedes Quellmodul. `#define` ist privat; `#export define` veröffentlicht die endgültige Definition des Moduls (die ältere Schreibweise `#define_export` wird in 0.8.1 zur Kompilierzeit abgelehnt). Ein explizites `import` aktiviert öffentliche Makros nach seiner Pfadzeichenkette; `export import` und `#include` re-exportieren sie ebenfalls. `implicit_import_paths` stellt ausschließlich Deklarationen bereit. Diese Regeln gelten auch für `source_overlays`. Öffentliche funktionsartige Makros expandieren in der Umgebung des Aufrufers und erfassen keine privaten Hilfsmakros. Unterschiedliche Ursprünge mit demselben Makronamen stehen im Konflikt; verwenden Sie `#undef`, bevor Sie eines ersetzen. Ein zyklischer Quellabhängigkeitsabschluss mit einem beliebigen `#export define` – selbst einer inaktiven Direktive – wird unabhängig von `allow_circular_imports` abgelehnt.

Über die C-ABI gebaute Bibliothekspakete behalten öffentliche Makros bei beiden Werten von `strip_debug_info` bei. Bedingte Exporte werden zur Build-Zeit festgelegt; Definitionen des Konsumenten werten sie nicht neu aus. Anwendungspakete tragen keine öffentlichen Makros. Bytecode verwendet eine feste Kennung `VSBC` und eine separate Formatversion, die beim Laden exakt übereinstimmen muss; bauen Sie Pakete und Caches mit `VRS\0` / `VRS\1` / `VRS\2` / `VRS\3` / `VRS\4` aus dem Quellcode neu. Die öffentliche C-ABI bleibt 0.1.2. Bauen Sie eigenständige JIT-Backends gegen den aktuellen Core neu; inkompatible Header-Fingerabdrücke oder Layouts werden beim Laden abgelehnt.

## Typen und Werte

`vs_interop_value_create_array` kanonisiert den Elementtyp und prüft jeden Wert. Ein Objektslot akzeptiert ein skriptabgeleitetes Objekt, das die deklarierte Basisklasse oder Schnittstelle implementiert, anhand der eigenen Modulmetadaten des Quellwerts. Container-Deklarationen bleiben invariant: `array<Derived>` wird dadurch nicht zu `array<Base>` zuweisbar, und es werden keine impliziten numerischen oder Container-Konvertierungen hinzugefügt.

`vs_interop_native_type_desc` beschreibt rekursiv Rückgabetypen, Parameter und Container-Typargumente für Host-Funktionen und Member. Zu den öffentlichen nativen Typen gehören:

| Kategorie | Typbezeichner |
| --- | --- |
| Skalare | `VOID`, `BOOL`, `INT32`, `UINT32`, `INT64`, `UINT64`, `FLOAT`, `DOUBLE`, `INT8`, `UINT8`, `INT16`, `UINT16`, `STRING`. |
| Host und Enum | `HOST_OBJECT`, `ENUM`; das Namensfeld trägt einen Host-Typ, Enum-Namen oder eine Funktionssignatur. |
| Container | `ARRAY`, `MAP`, `SET`, `QUEUE`, `STACK`, `ORDERED_MAP`, `DEQUE`, `CHANNEL`, `MULTI_MAP`, `ORDERED_MULTI_MAP`, `PRIORITY_QUEUE`, `MULTI_SET`, `ORDERED_MULTI_SET`. |
| Callable | `FUNCTION`. |

`vs_interop_value_kind` unterscheidet zusätzlich `OBJECT`, `NATIVE_ARRAY`, `WSTRING`, `FUNCTION` und `HOST_OBJECT`. Numerische Werte fester Breite sind eigenständige Arten: `FLOAT` ist binary32, `DOUBLE` ist binary64, und `INT8`/`UINT8`/`INT16`/`UINT16` dürfen von einem Adapter nicht auf `INT32` oder ein vorzeichenloses C-`int` reduziert werden.

Verwenden Sie paarweise `vs_interop_value_set_*`-/`get_*`-Funktionen für Skalare. UTF-8-Text verwendet die längenbegrenzte Struktur `vs_interop_string_view`; Wide-Strings verwenden UTF-16-Code-Units plus explizite Länge. Werte lassen sich erstellen, klonen, zurücksetzen und zerstören. `clone` kopiert die Referenzsemantik des Wert-Wrappers; es führt keine automatische tiefe Kopie einer Container- oder Objekt-Payload durch. Verwenden Sie `vs_interop_value_assign(destination, source)`, um einen vollständigen Laufzeitwert unter Wahrung der Container- und Objektidentitätssemantik in ein beschreibbares Ziel zu kopieren. Die Operation lehnt schreibgeschützte geliehene Ziele ab.

Arrays, Queues, Stacks, Deques, Maps, Sets und Kanäle besitzen eigene Operationen zum Erstellen, Zählen, Lesen, Prüfen auf Enthaltensein, Senden, Empfangen und Schließen. Map- und Set-Schlüssel unterstützen die Schlüsseltypen der Sprache, einschließlich unterstützter Ganzzahlen und Zeichenketten, bereichsgebundener Enums, Host-Werte und Skriptklassenobjekte. Skriptobjekte vergleichen nach Identität. Ein abgeleitetes Objekt kann mit seiner Skript-Basisklasse als deklariertem Schlüsseltyp verwendet werden. Host-Werte verwenden standardmäßig Identität oder ein registriertes Gleichheits- und Hash-Protokoll. Ein fehlender Map-Schlüssel liefert Erfolg mit `out_found == 0` und bewahrt den Ausgabewert. Für Container mit Skript-Struct-Schlüsseln unterstützt C Interop `count` und Aufzählung, während schlüsselbasierte Abfragen (`vs_interop_value_map_get`, `vs_interop_value_set_contains`) und die C-seitige Erstellung (`vs_interop_value_create_map*`, `vs_interop_value_create_set*`) explizit `VS_INTEROP_STATUS_UNSUPPORTED` zurückgeben. Das Empfangen aus einem offenen Kanal kann blockieren. Das Schließen eines Kanals weckt wartende Aufrufe auf.

## Wertarten in der ABI

ABI 0.1.2 umfasst die Wertarten `NULL`, `MULTI_MAP`, `ORDERED_MULTI_MAP`, `PRIORITY_QUEUE`, `MULTI_SET` und `ORDERED_MULTI_SET`. Verwenden Sie `vs_interop_value_set_null` und `vs_interop_value_is_null` für Skript-`null`; null ist eine echte Wertart, kein ungültiges Handle. Typisierte native Aufrufe können einen Null-Host-Objektwert auf die deklarierte nullbare Host-Referenz normalisieren.

`vs_interop_value_create_sequence` akzeptiert neben Arrays, Queues, Stacks und Deques auch `PRIORITY_QUEUE`. Seine Eingabe besitzt eine beliebige Einfügereihenfolge, und die VM normalisiert sie gemäß Priority-Queue-Semantik. Verwenden Sie `vs_interop_value_create_map_kind` für gewöhnliche und Multimap-Varianten; Multimaps behalten jede wiederholte Schlüssel-Wert-Zuordnung bei, während gewöhnliche Maps einen doppelten Schlüssel ersetzen. Verwenden Sie `vs_interop_value_create_set_kind` für gewöhnliche und Multiset-Varianten; Multisets behalten doppelte Elemente bei.

`vs_interop_value_set_host_object_ex` ergänzt einen optionalen Callback `vs_interop_host_object_is_type`. Dieser meldet bei Überladungs- oder Typprüfungen, ob eine Payload mit einem erwarteten Host-Typ kompatibel ist. Er darf keine Ausnahmen werfen, die geliehene Typnamenansicht nicht behalten und die ABI-Grenze nicht mit einer Ausnahme überschreiten. Der ältere Host-Objekt-Konstruktor entspricht der erweiterten Form ohne Subtyp-Callback.

## Native Bindings und Aufrufe

Adapter können Folgendes registrieren:

- `vs_interop_session_register_native` für eine kompakte native Funktion;
- `vs_interop_session_register_host_function` für strukturierte Rückgabetypen, Parameter, Dokumentation, Parameternamen, Annotationen und generische Metadaten;
- `vs_interop_session_register_host_type`, `vs_interop_session_register_host_member` und `vs_interop_session_register_host_protocol` für Enums, Structs, Klassen, Konstruktoren, Methoden, Eigenschaften, Felder, statische Member, Operatoren, Klonen, Gleichheit, Hashing und Unterklassen-Fabriken.

Parameter-Flags sind Bit-Flags: `VS_INTEROP_PARAM_REF = 0x01` und `VS_INTEROP_PARAM_CONST_REF = 0x02`. `const ref` muss das Referenz-Bit enthalten. Host-Callbacks können Argumente lesen, auf veränderbare Argumente zugreifen, `host_this` und die Programmgeneration abrufen sowie über `vs_interop_call_context` einen Callback-lokalen Aufruf einer Skriptfunktion oder eines beibehaltenen Callables durchführen.

Aufrufe von Skriptfunktionen, Methoden, Konstruktoren, Feldern und globalen Variablen verwenden:

| Fähigkeit | Typische Funktionen |
| --- | --- |
| Freie Funktionen und Methoden | `vs_interop_session_call_function`, `vs_interop_session_call_method`. |
| Umgehung von Interzeptoren | `vs_interop_session_call_method_bypassing_interceptor`. |
| Abfragen | `vs_interop_session_has_function`, `vs_interop_session_has_method`. |
| Objekte und Member | `vs_interop_session_construct_object`, `vs_interop_session_get_field`, `vs_interop_session_set_field`, `vs_interop_session_get_global`, `vs_interop_session_set_global`. |
| Beibehaltene Callables | `vs_interop_session_retain_callable`, `vs_interop_callable_invoke`, `vs_interop_callable_destroy`, `vs_interop_callable_is_valid`. |

Argument-Handles müssen beschreibbar sein, da erfolgreiche Aufrufe endgültige `ref`-/`out`-Werte in diese Handles zurückschreiben. Wert- und `const ref`-Argumente werden nicht zurückgeschrieben. Argumente werden vor Ausführung des Skripts validiert, sodass ungültige Argumente nicht erst nach Skript-Nebenwirkungen fehlschlagen. Ein schreibgeschützter Wert, der aus einem nativen Callback-Kontext geliehen wurde, muss geklont werden, bevor er behalten oder an einen verschachtelten Aufruf übergeben wird.

## Reflexion, Interception und Erweiterungspunkte

Sessions können zwei JSON-Ansichten exportieren:

- `vs_interop_session_export_bindings_json` enthält Funktionen, Host-Typen, Member, Container-Metadaten, Parameter-Flags, Parameternamen, Dokumentation und Annotationen für IDE-, LSP- und statische Prüfadapter;
- `vs_interop_session_export_reflection_json` enthält Typen geladener Module, Felder, Methoden, globale Variablen und Deklarationsmetadaten für Laufzeitwerkzeuge.

Ein Annotationsvokabular beschreibt Namen und unterstützte Argumente; Annotationsinstanzen beschreiben, welche Deklarationen diese Annotationen tatsächlich tragen. Es handelt sich um getrennte Datenkonzepte.

Die Session kann außerdem Folgendes registrieren:

- `vs_interop_session_set_instance_call_interceptor` mit Rückgabe `UNHANDLED`, `HANDLED` oder `FAILED`; `proceed` verwendet das bereits aufgelöste Ziel und die gewählte Überladung;
- `vs_interop_session_set_mutation_callback` für Feldschreibvorgänge sowie Hinzufügen, Entfernen, Setzen und Leeren von Containern mit Objekttyp, Feld, Wert und Mutationsgeneration;
- `vs_interop_session_apply_class_defaults` für vom Host bereitgestellte Klassen-Standardwerte;
- `vs_interop_session_register_generic_host_type_template` und `vs_interop_session_instantiate_generic_host_type` für synchron per Callback erzeugte Host-Werttypen;
- `vs_interop_session_register_type_alias` für transparente Host-Aliase;
- `vs_interop_session_register_external_serializer`, `vs_interop_session_serialize_object`, `vs_interop_session_deserialize_object` und `vs_interop_session_enumerate_object_references` für externe Kodierung, Dekodierung und rekursive Referenzaufzählung.

Ein externer Deserialisierer kann benannte Feldzuweisungen zu einer temporären Transaktion hinzufügen, aber nicht direkt auf den Skriptobjektspeicher zugreifen. Unbekannte Host-Paketmetadaten bleiben Byte für Byte erhalten.

## Pakete und Hot Reload

<a id="package-container-format"></a>

Eine `.vslib`-Datei ist ein Core-Bibliotheksabbild. Ein rohes Core-Anwendungsabbild ist die kompilierte Payload innerhalb eines Standard-ZIP-`.vsapp`-Containers. Bei aktivierter Anwendungsunterstützung akzeptieren die Paket-Byte-APIs auch gewöhnliche Anwendungs-ZIPs und Anwendungs-Builds liefern ZIP-Container; ohne sie liefern Anwendungs-Builds rohe Core-Abbilder. Verwenden Sie für explizite Host-Umgebungs-, Signatur- oder Schutzoptionen die Anwendungs-Lade-API. Die kanonischen signierten Bytes eines Pakets sind die ursprünglichen Container-Bytes für einen beibehaltenen Anwendungscontainer oder die kanonischen Core-Bytes für ein Rohabbild. Das Parsen begründet kein Herausgebervertrauen.

Interop kann `.vsapp`- und `.vslib`-Pakete im Speicher lesen, validieren, bauen und ausführen:

- `vs_interop_package_read` führt Core-Format-, Versions- und Strukturvalidierung durch;
- `vs_interop_package_get_kind`, `vs_interop_package_get_name`, `vs_interop_package_get_version`, `vs_interop_package_metadata_count` und `vs_interop_package_get_metadata` lesen Paketinformationen;
- `vs_interop_package_get_canonical_signed_bytes` liefert plattformstabile geliehene Bytes; der Host muss Signaturen vor dem Überschreiten einer Vertrauensgrenze prüfen;
- `vs_interop_session_load_package` lädt ein Anwendungs- oder Bibliothekspaket;
- `vs_interop_session_reload_package` lädt transaktional neu und übernimmt das Modul nur bei Erfolg;
- `vs_interop_session_build_package_file` erstellt Paketbytes im Speicher.

Pakete und Bytecode-Caches aus dem vorherigen Entwicklungslayout verwenden eine ältere Bytecode-Kennung. Bauen Sie sie aus dem Quellcode neu, bevor Sie sie mit der aktuellen Runtime laden; `vs_interop_package_read` lehnt das alte Layout ab.

Aktivieren Sie Quell-Hot-Reload mit `vs_interop_session_set_hot_reload_enabled`. `vs_interop_session_reload` und `vs_interop_session_reload_package` können einen Ersatz für die Initialisierung bei der nächsten Ausführung bereitstellen. Ist `VS_INTEROP_CAP_RELOAD_STATUS` gesetzt, initialisieren Sie `vs_interop_reload_status.struct_size` und fragen Sie `vs_interop_session_get_reload_status` auf dem Ersteller-Thread ab. `PENDING` bedeutet, dass der Kandidat bereitgestellt ist und die vorherige Generation weiterhin aktiv bleibt. `ROLLED_BACK` stellt die vorherige Generation wieder her. `APPLIED_WITH_ERRORS` behält den festgeschriebenen Kandidaten nach einem späteren Ausführungs- oder Bereinigungsfehler bei. `RESET_REQUIRED` erfordert das Leeren der Session und erneutes Laden des Programms. Meldet `vs_interop_session_clear` einen nicht abgeschlossenen Rollback, zerstören und erstellen Sie die Session neu. Verwenden Sie `operation_id`, um Snapshots über den Abschluss hinweg zuzuordnen.

Kompatible globale Variablen, Felder und Objektidentitäten können migriert werden. Inkompatible Typänderungen, aktive Kanäle und erfassende Closures können eine Migration verhindern. Geben Sie besitzende C-Werte, die an das aktuelle Modul gebunden sind, frei, bevor Sie es ersetzen. Native Nebenwirkungen liegen außerhalb der Skripttransaktion.

## Threads, Ausleihe und Zerstörung

Adapter müssen diese Grenzen einhalten:

- Session-Erstellung, gewöhnliche Session-APIs und endgültige Zerstörung sind auf den Ersteller-Thread beschränkt;
- Zerstörung auf dem falschen Thread liefert `VS_INTEROP_STATUS_WRONG_THREAD`, ohne das Handle zu verbrauchen;
- ein beibehaltenes Callable mit `owner_thread_only == 0` darf von einem anderen Thread nur aufgerufen werden, wenn der Host jeden Zugriff auf die Session serialisiert; die Session selbst bleibt nicht threadsicher;
- durch Skriptausführung ausgelöste Callbacks können auf VM-Worker-Threads laufen und sich überlappen; fremde Laufzeiten müssen daher ihre eigene Laufzeitsperre erwerben und gemeinsamen Zustand synchronisieren;
- Callback-Kontexte, Zeichenkettenansichten, Container-Elementansichten und Host-Metadatenargumente sind für die dokumentierte Callback- oder Operationslebensdauer geliehen; kopieren Sie Zeichenketten oder klonen Sie Werte, bevor Sie sie behalten;
- modulverwaltete Zeichenketten, Bytes und Ansichten dürfen nicht vom Adapter freigegeben werden; modulverwaltete `vs_interop_buffer`-Objekte werden ausschließlich mit `vs_interop_buffer_destroy` freigegeben;
- fremde Callbacks dürfen keine Ausnahmen über die C-ABI entrollen; speichern Sie den Fehler im Kontext und geben Sie `VS_INTEROP_CALLBACK_ERROR` zurück;
- Lebensdauern von Werten, Objekten und Containern folgen der VeroScript-Referenzsemantik; das Kopieren einer C-Struktur ist keine tiefe Kopie.

## Fähigkeitsaushandlung und Kompatibilität

`vs_interop_get_capabilities()` meldet optionale Fähigkeitsbits für Pakete, Hot Reload, Host-Bindings, Binding-JSON, Reflexions-JSON, Instanz-Interception, Mutations-Callbacks, Containerwerte, beibehaltene Callables, generische Host-Typen, externe Serialisierung, JIT-Diagnosen, Lokalisierung, getrennte numerische Primitive, Containeraufzählung, Ausführungssteuerung, wiederverwendbares Session-Code-Caching, explizite Backend-Auswahl und einmalige Initialisierung. Prüfen Sie zuerst die ABI und dann die Fähigkeiten, bevor Sie optionale Exporte aufrufen. Die Fähigkeitserkennung ändert `VS_INTEROP_ABI_VERSION` nicht.

`vs_interop_get_capabilities()` kündigt Prozess-API-Funktionen einschließlich `VS_INTEROP_CAP_JIT_BACKEND_SELECTION` an. Sein globales Ergebnis setzt weder `VS_INTEROP_CAP_NATIVE_JIT` noch `VS_INTEROP_CAP_NATIVE_TYPED_LOOPS`: Es gibt kein implizites Backend. Fragen Sie `vs_interop_session_get_jit_backend_info` ab und prüfen Sie `native_code`, `VS_INTEROP_JIT_CAP_NATIVE_CODE` und `VS_INTEROP_JIT_CAP_NATIVE_TYPED_LOOPS` für das gewählte Session-Backend. Die Host-Plattform-Zeichenkette belegt keine native Fähigkeit. Das aktuelle `vs_interop_jit_stats` enthält `cost_model_vm_fallbacks` und `native_typed_loop_executions`.

Kompatibilitätsregeln verändern weder bestehende Signaturen noch Enum-Werte oder veröffentlichte Strukturlayouts. Neue Strukturfelder werden angehängt und über `struct_size` abgesichert. Adapter können `vs_interop_get_runtime_version` und `vs_interop_get_host_platform` für Diagnosen protokollieren, statt Plattformlayouts fest zu kodieren.

Das SDK schreibt keine Python-, C#-, Rust-, Unreal- oder AOT-Richtlinie vor und bündelt diese Laufzeiten nicht. Es baut auf der öffentlichen Einbettungsoberfläche von `VeroScriptCpp` auf, ohne den Sprachkern zu verändern. Browser-sichere In-Memory-Einstiegspunkte finden Sie im [WebAssembly-/WASM-SDK](../../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/de-DE/index.md). Das feldbasierte Binding-Katalogformat ist unter [Host-Bindings](../../../../../Extensions/Language/Cpp/Resources/Docs/User/de-DE/bindings.md) beschrieben.

## Ausführungsmodi

`VS_INTEROP_RUN_EVAL` behält inkrementelle Auswertungssemantik bei. `VS_INTEROP_RUN_EVAL_ONCE`, angekündigt durch `VS_INTEROP_CAP_EVAL_ONCE`, führt den Modulinitialisierer einmalig ohne Aufruf von `main` aus und erlaubt dem gewählten JIT-Backend die Ausführung der Initialisierung. `VS_INTEROP_RUN_SCRIPT` ruft zusätzlich `main` auf. Setzen Sie die Ausführungsrichtlinie separat; ohne ausgewähltes Backend verwendet Mixed die VM, und erzwungenes JIT schlägt vor der Ausführung fehl.

In einer gewöhnlichen Session initialisiert jeder Lauf einen frischen Zustand; EvalOnce bewirkt nicht, dass nachfolgende Läufe die Initialisierung überspringen. Hot-Reload-Sessions behalten initialisierte globale Variablen bei. Beibehaltene Initialisierung nutzt die VM. Geeignete Ausführungen nutzen das gewählte Backend.

## Explizite JIT-Auswahl

Ausführungsrichtlinie und Backend-Auswahl sind getrennt. Ohne installierte Modulumgebung stellt die Runtime kein Standardmodul bereit: Mixed nutzt ohne ausgewähltes Backend die VM; erzwungenes JIT schlägt vor der Ausführung fehl. Wählen Sie eine unabhängig installierte, kompatible Bibliotheksdatei oder ein Verzeichnis mit `vs_interop_session_set_jit_backend` aus, während die Session auf ihrem Eigentümer-Thread inaktiv ist. `vs_interop_session_set_jit_backend(session, (vs_interop_string_view){NULL, 0})` deaktiviert die Auswahl. Eine fehlgeschlagene Ersetzung behält das vorherige Backend bei. Verwenden Sie `vs_interop_session_get_jit_backend` / `vs_interop_session_get_jit_backend_info` für die tatsächlich gewählte Identität und nativen Fähigkeiten; `backend-services` allein ist der Core-Dienstvertrag. Debugging, beibehaltene Initialisierung und begrenzte Bereinigung nutzen die VM. Gesteuerter Mixed-Modus nutzt standardmäßig die VM, sofern `enable_controlled_mixed` nicht aktiviert ist; explizites JIT ist von diesem Schalter unabhängig. Geeignete gesteuerte Einstiege können JIT nutzen, während nicht unterstützte oder VM-bevorzugte Einstiege unter Beibehaltung der Prüfungen auf die VM zurückfallen. Datei-/Verzeichniserkennung und ABI-Regeln sind im JIT-Leitfaden beschrieben.

Initialisieren Sie `struct_size` der Info-Struktur vor der Abfrage. Ihre Textansichten sind von der gewählten Fabrik geliehen; kopieren Sie sie, bevor Sie die Backend-Auswahl ändern oder die Session zerstören.

[JIT](../../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/User/de-DE/index.md)

## Verwalteter Speicher

Host-API: `vs_interop_memory_*` / `vs_interop_session_set_memory_limits`. Siehe die [`std::memory`](../../../../../VeroScript/Resources/Docs/User/de-DE/standard-library/memory.md)-Referenz für Eigentum, Kontingente, Ablauf von Ansichten und Leases.

Erkennen Sie diese additive Erweiterung über `VS_INTEROP_CAP_MEMORY`; bestehende Layouts und ABI-Version bleiben unverändert. Übergeben Sie exakt einen Kontext: entweder eine inaktive `session` auf dem Eigentümer-Thread oder `call` während seines nativen Callbacks. Wiedereintritt in die Session liefert `BUSY`; Callback-Operationen nutzen die Governance-Prüfungen der aktiven VM. Initialisieren Sie `struct_size` für Limits, Statistiken und Leases. Kontingente von null sind unbegrenzt. Anwenden der Konfiguration, Run und Clear behalten die Abrechnung für vom Host gehaltene Bereiche bei.

`from_array` erfordert uint8-Elemente; `to_array` und Speicher-`clone` kopieren Bytes unabhängig. Adressabfragen erfordern `VS_INTEROP_SCRIPT_CAP_MEMORY_ADDRESS`, wenn die Richtlinie aktiviert ist; Objekt-IDs und begrenzter Bytezugriff nicht. Ein Schreib-Lease schließt konkurrierenden Bytezugriff aus; alle Leases verhindern Größenänderungen und Invalidierung, und ein Lese-Lease schließt Byte-Mutationen aus. Synchronisieren Sie native Arbeit, bevor Sie das Token exakt einmal freigeben. Die Freigabe ist threadsicher und bleibt auch nach Zerstörung der Session gültig. Eine erfolgreiche externe Registrierung übernimmt `owner`; dessen Callback läuft einmal auf dem abschließend freigebenden Thread. Bei einem Fehler bleibt der Host für den Eigentümer verantwortlich. Halten Sie dessen Callback-Code und Benutzerdaten bis zur endgültigen Freigabe am Leben.

## Kompilierannotationen und Diagnoseschweregrad

Prüfen Sie `vs_interop_get_compile_capabilities()` auf `VS_INTEROP_COMPILE_CAP_ANNOTATION_PROCESSING`. Native C++-Hosts erstellen einen opaken Dienst mit `CreateAnnotationProcessingService` aus `VeroScriptInteropAnnotation.h` und einer eingefrorenen Registry, unter Verwendung des passenden Core SDKs und der passenden nativen Compiler-/STL-ABI. C11-Hosts übergeben ausschließlich das opake Handle. `vs_interop_annotation_service_retain` liefert ein weiteres besitzendes Handle; geben Sie jedes mit `vs_interop_annotation_service_release` frei. Hängen Sie den Dienst auf dem inaktiven Ersteller-Thread mit `vs_interop_session_set_annotation_service` an. Die Session kopiert die Konfiguration, sodass Aufrufer-Handles sofort freigegeben werden können; normales ApplyConfig behält sie bei, und NULL entfernt sie explizit. Konfigurationsänderungen aus Kompilier- oder Dienstfreigabe-Callbacks werden abgelehnt. Halten Sie nativen Code und Callback-Daten am Leben, bis alle Handles und verbundenen Sessions den Dienst freigegeben haben. Handles sind prozesslokal und nicht serialisierbar.

Das bestehende Diagnoselayout und C ABI 0.1.2 bleiben stabil. Fragen Sie den Schweregrad mit `vs_interop_session_get_diagnostic_severity` ab: `VS_INTEROP_DIAGNOSTIC_SEVERITY_ERROR`, `WARNING`, `INFORMATION` und `HINT` verwenden die Werte 0, 1, 2 bzw. 3 mit demselben Präfix. Ungültige Abfragen oder Abfragen von fremden Threads lassen die Ausgabe unverändert. Hinweise können eine erfolgreiche Kompilierung begleiten; prüfen Sie Ergebnisstatus und Erfolgs-Flag. Der Last-Error-Text wählt den Primärfehler aus, wenn Hinweise einem Fehler vorausgehen.

## variant

<a id="exported-value-lifetime"></a>

Exportierte skripteigene Werte werden als Session-Roots registriert. Lesen und verwenden Sie sie auf dem Ersteller-Thread. Das Freigeben eines Wrappers auf einem anderen Thread stellt die Bereinigung für einen Eigentümer-Safe-Point in die Warteschlange. Geben Sie alle besitzenden Snapshots frei, bevor Sie ein Modul ersetzen, neu laden oder leeren; das Schließen der Session macht modulabhängige Wrapper ungültig und führt die Sprachbereinigung aus. Unabhängige primitive Boxen bleiben nach dem Schließen nutzbar. Es erfolgt keine implizite Abbildung aus C#-`object`/`dynamic` oder beliebigen Python-Objekten.

`VS_INTEROP_VALUE_VARIANT = 33`; `VS_INTEROP_NATIVE_VARIANT = 29`; `VS_INTEROP_CAP_VARIANT = 0x01000000`.

```c
vs_interop_value_set_variant_empty(box);
vs_interop_value_set_variant(session, box, type_name, payload);
vs_interop_variant_has_value(box, &present);
vs_interop_variant_get_type_name(box, &type_name);
vs_interop_variant_get(box, output);
```

Ein bekanntes `variant`-Ziel verpackt einen konkreten Wert implizit. Das Lesen nutzt explizites `cast<T>` oder `try_cast<T>`; `variant_is<T>` prüft den exakt gespeicherten Typ ohne Konvertierung. `optional<T>` und `try_cast<T>` sind Core-Builtins und erfordern keinen Import von `core.vs`. `cast<T>` auf einem leeren `variant` schlägt fehl; `try_cast<T>` auf einem leeren `variant` oder bei gewöhnlicher Typabweichung liefert ein leeres `optional`. Kopierfehler, Abbruch und Limits bleiben Fehler.

Werte bleiben `HOST_OBJECT`; `numeric_kind` liefert 0 für sonstige/nicht verfügbar, 1 für bigint, 2 für rational und gibt 0 für geschlossene oder auf fremden Threads liegende skripteigene Werte zurück. Prüfen Sie `VS_INTEROP_CAP_NUMERICS`. `numeric_parse`/`to_text`/`convert` nehmen exakt einen Kontext entgegen: eine inaktive Session auf dem Eigentümer-Thread oder den geliehenen aktiven nativen Aufrufkontext. Text hat eine explizite UTF-8-Länge; `to_text` schreibt einen Zeichenkettenwert. `convert` zielt auf `VS_INTEROP_NATIVE_*`-Tags für Ganzzahlen fester Breite sowie Float/Double ab, `exact_float` ist 0 oder 1, und Fehler bewahren die Ausgaben. Initialisieren Sie `numeric_limits.struct_size` und `reserved=0`; Nullfelder wählen endliche Core-Standardwerte, keine Prozess-Heap-Obergrenze.

`vs_interop_session_set_numeric_limits`
`vs_interop_value_numeric_kind`
`vs_interop_numeric_parse`
`vs_interop_numeric_to_text`
`vs_interop_numeric_convert`

## Eigentum modulabhängiger Werte

<a id="value-domain-confinement"></a>

Der Besitz eines Wert-Handles löst die Payload nicht von ihrer Session. Skriptobjekte, Funktionen und Container mit Modulwert-Slots sind auf den Ersteller-Thread der Session beschränkt und werden bei deren Schließung unverfügbar – selbst wenn der Container leer ist. Eine Map, deren Schlüsseltyp eine Skriptklasse ist, oder ein Set, dessen Elementtyp eine Skriptklasse ist, folgt derselben Regel. In C erstellte Container binden sich bei der ersten Verwendung durch eine Session. Aliase und Klone bewahren das Eigentum. VM-Worker-Callbacks können ausschließlich unabhängige besitzende Werte exportieren. Dies schließt Container mit Skriptobjektschlüsseln oder Variant-/Funktionsslots aus, einschließlich leerer Container. Geben Sie besitzende Handles nach Verwendung frei, auch nach dem Schließen der Session.

Bei Maps und Sets, einschließlich geordneter und Multi-Varianten, vergleicht ein aktiver Skriptobjektschlüssel nach Identität. Der deklarierte Schlüssel- oder Set-Elementtyp muss die Skriptklasse des Objekts oder eine ihrer Skript-Basisklassen sein. Zwei Instanzen derselben Klasse mit identischen Feldern sind beispielsweise unterschiedliche Schlüssel.

## Argumente für die Backend-Auswahl einer Session

`vs_interop_session_set_vm_backend` / `vs_interop_session_set_jit_backend`

Diese Session-Setter akzeptieren eine kompatible Datei bzw. ein Verzeichnis oder eine installierte Backend-ID, wenn die bereitgestellte Modulumgebung ihren Resolver liefert. `auto` fordert Umgebungskandidaten an; für VM kann es den beibehaltenen Produkt-Fallback verwenden. `none` oder eine leere native Zeichenkette deaktiviert die Auswahl; `{NULL, 0}` entspricht dieser leeren Anforderung. Bei einer neuen Session erlaubt das Weglassen einer Backend-Einstellung die Umgebungsauswahl; dies unterscheidet sich vom expliziten Löschen dieser Einstellung. Beim Neukonfigurieren einer bestehenden Session bewahrt das Weglassen der VM-Auswahl deren Ausführungsdomäne. Eine fehlgeschlagene explizite Auswahl behält das vorherige Backend bei. Setzen Sie die Auswahl auf dem inaktiven Ersteller-Thread; VM-Änderungen müssen vor der Ausführung erfolgen, da die Domäne nach Clear/Reload eingefroren bleibt. Die JIT-Auswahl bleibt unabhängig von der VM-/Mixed-/JIT-Ausführungsrichtlinie.

Vereinheitlichte Regeln für automatische, explizite und deaktivierte Auswahl sind unter [Auswahl von Dienst-Backends](../../../../../VeroScript/Resources/Docs/User/de-DE/introduction.md#backend-selection) dokumentiert.

`VS_INTEROP_VM_CAP_COROUTINE` in `vs_interop_session_get_vm_backend_info` beschreibt das gewählte VM-Backend. C-Session-Aufrufe bleiben synchron. Verwenden Sie die [C++-Session-API](../../../../../Extensions/Language/Cpp/Resources/Docs/User/de-DE/embedding.md#host-driven-coroutines), um eine fortsetzbare Coroutine zu steuern.

<a id="host-memory-ownership"></a>

## Geteiltes Host-Speichereigentum

Erstellen Sie Puffer, begrenzte Ansichten und Byte-Snapshots über die Session-Speicher-API. Verwenden Sie den Eigentümer-Thread der Session, solange sie inaktiv ist; innerhalb eines registrierten nativen Callbacks verwenden Sie dessen aktiven Speicherkontext. Ein kopiertes Wert-Handle überträgt seine Speicherzugriffsdomäne nicht.

Setzen Sie die Limits vor der Allokation. Null bedeutet unbegrenzt. Das Limit pro Puffer gilt für die Kapazität; das beibehaltene Limit umfasst eigene Kapazität und externe Bytes einschließlich Wachstumsspitzen. Das Senken von Limits unter die aktuell beibehaltene Nutzung schlägt fehl, ohne die Konfiguration zu ändern. Run, Clear und Reload geben vom Host gehaltene Bereiche nicht frei und setzen deren Abrechnung nicht zurück. Dies sind Byte-Speicherkontingente, kein vollständiges Heap-Limit und keine Sandbox.

Ein Schreib-Lease schließt konkurrierenden Bytezugriff aus; alle Leases verhindern Größenänderungen und Invalidierung, und Lese-Leases schließen Schreibvorgänge aus. Schließen Sie native Arbeit ab, bevor Sie ein Lease freigeben. Die Lease-Freigabe kann auf einem anderen Thread laufen und bleibt nach Zerstörung der Session gültig, aber neue Operationen können eine zerstörte Session nicht nutzen. Eine externe Registrierung behält den Eigentümer bei, bis der letzte Alias oder das letzte Lease freigegeben ist; Invalidierung lässt jeden Alias ablaufen. Beobachtungen roher Adressen bewahren kein Eigentum.

Objekt-IDs bewahren die uint64-Identität und verlängern die Objektlebensdauer nicht. Adressabfragen benötigen die Host-Fähigkeit für Speicheradressen, wenn die Richtlinie aktiviert ist. Fragen Sie ursprüngliche Referenzargumente nur während ihres nativen Callbacks ab; Wertkopien besitzen keine ursprüngliche Referenzadresse. Behalten Sie alle Callback-Kontexte innerhalb ihres Callback-Gültigkeitsbereichs.

<!-- docs-navigation -->

---

[Benutzerdokumentation](index.md) · [VeroScript](../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
