# Python-Sessions und Ausführung

Das Leeren einer Session oder das Deaktivieren von Hot Reload kann
Skript-Destruktoren und Python-Callbacks ausführen. Callback-Ausnahmen werden
sofort als `CallbackError` gemeldet; bereits abgeschlossene Bereinigungen oder
Konfigurationsänderungen bleiben wirksam.

Das Schließen einer aktiven Session während einer laufenden Operation oder eines
Callbacks löst `Error` aus und hält die Session benutzbar. Schließen Sie sie,
nachdem die äußere Operation zurückgekehrt ist. Während der Finalisierung ist
`closed` bereits `True`, und wiederholtes `close()` ist harmlos.

`Session` besitzt eine VeroScript-Compiler-/Laufzeit-Session. Verwenden Sie
einen Context-Manager, damit sie auf dem Thread geschlossen wird, der sie
erstellt hat:

```Python
from veroscript import Backend, Session

with Session(
	backend=Backend.MIXED,
	import_paths=("modules",),
	script_args=("release",),
	use_bytecode_cache=True,
	allow_circular_imports=True,
) as session:
	loaded = session.load_file("main.vs")
	if not loaded.success:
		print(loaded.diagnostics)
	else:
		run = session.run()
```

## Konstruktoroptionen

| Option | Bedeutung |
| --- | --- |
| `backend` | `Backend.VM`, `Backend.MIXED` (Standard) oder `Backend.JIT`. |
| `import_paths` | Zusätzliche Modulsuchpfade. |
| `implicit_import_paths` | Module, die implizit in jeden kompilierten Quelltext importiert werden. |
| `script_args` | Werte, die an `main(string[] args)` übergeben werden. |
| `defines` | Objektartige Makros oder Definitionen für bedingte Kompilierung. |
| `stdlib_search_paths` | Zusätzliche Stammverzeichnisse der Standardbibliothek. |
| `source_overlays` | Zuordnung von virtuellem Pfad zu Quelltext im Arbeitsspeicher. |
| `bytecode_cache_directory` | Cache-Stammverzeichnis bei aktiviertem Bytecode-Caching. |
| `use_bytecode_cache` | Aktiviert Datei-Bytecode-Caching; Standard ist `False` für Python-Einbettung. |
| `max_call_depth` | Aufruftiefenlimit pro Session; `0` verwendet den Laufzeitstandard. |
| `max_instructions` | Maximale VM-Instruktionen pro Ausführung; `0` bedeutet unbegrenzt. |
| `timeout_milliseconds` | Wall-Clock-Ausführungslimit; `0` bedeutet unbegrenzt. |
| `enable_execution_control` | Aktiviert das kooperative Abbruch-Token für die Session. |
| `capability_policy_enabled` | Beschränkt Nebeneffekte der Standardbibliothek auf `allowed_script_capabilities`, wenn aktiviert. |
| `allowed_script_capabilities` | Bitflags für Datei-, Umgebungs-, Konsolen- und Task-Start-Berechtigungen. |
| `allow_circular_imports` | Erlaubt zyklische Importe; Standard in Python ist `False`. |
| `allow_project_wide_access` | Teilt nicht exportierte Deklarationen innerhalb des konfigurierten Projektbereichs. |
| `hot_reload_enabled` | Aktiviert zustandserhaltende Neuladeoperationen; Standard ist `False`. |
| `print_callback` | Empfängt Ausgabezeilen des Skripts. |
| `diagnostic_callback` | Empfängt Diagnosezeilen. |

`load_source` kompiliert Quelltext aus einer Zeichenkette; `load_file` liest
eine Datei; `load_package` lädt ein geparstes `Package`; und `reload_package`
ersetzt das aktuelle Paket. `run(RunMode.SCRIPT)` ruft `main` auf;
`RunMode.EVAL` nutzt den inkrementellen Auswertungspfad.

`clear()` verwirft den geladenen Programmzustand. `set_input(text)` stellt den
Puffer für Eingabefunktionen der Standardbibliothek für die nächste Ausführung
bereit, und `set_hot_reload_enabled(True)` aktiviert zustandserhaltendes
Neuladen von Quelltext nach der Konstruktion.

## Ausführungslimits, Abbruch und Fähigkeiten

`max_instructions` und `timeout_milliseconds` sind kooperative Limits pro
Ausführung. Null deaktiviert das jeweilige Limit. Die VM nutzt Safe Points, um
diese Limits anzuwenden, und kompatible gesteuerte native Einstiegspunkte
wenden dieselbe Steuerung an. Limits und Abbruch greifen bei der nächsten
Prüfung, nachdem ein blockierender nativer Host-Callback zurückgekehrt ist.

Bei `enable_execution_control=True` rufen Sie `request_cancellation()` von einem
beliebigen Python-Thread auf, um den Abbruch der aktiven Ausführung
anzufordern. Die Session muss am Leben bleiben, bis die Anforderung zurückkehrt.
Die Abbruchanforderung bleibt für diese Session gesetzt; erstellen Sie eine neue
`Session`, bevor Sie eine weitere Ausführung starten.

Bei `capability_policy_enabled=True` stehen Nebeneffekten der Standardbibliothek
nur die durch `allowed_script_capabilities` gewährten Bits zur Verfügung:
Lesen/Schreiben/Löschen von Dateien, Lesen/Schreiben der Umgebung,
Konsoleneingabe/-ausgabe, Starten von Tasks und `PROCESS_DIRECTORY_CHANGE`.
`chdir` erfordert sowohl `ENVIRONMENT_WRITE` als auch
`PROCESS_DIRECTORY_CHANGE`. Die Richtlinie deckt Builtins ab; Host-Callbacks
bleiben für ihre eigene Autorisierung verantwortlich. Bei deaktivierter
Richtlinie sind standardmäßig alle diese Builtins erlaubt.

## Ergebnisse und Fehler

`RunResult` enthält:

| Feld | Bedeutung |
| --- | --- |
| `success` | Kompilierung/Ausführung wurde regulär abgeschlossen. Ein Skript-Exit ungleich Null gilt weiterhin als Erfolg. |
| `exit_requested` | Das Skript hat explizit `exit(n)` aufgerufen. |
| `exit_code` | Der Exit-Code von `int main` oder `exit(n)` oder ein Engine-Fehlercode. |
| `diagnostics` | Strukturierte `Diagnostic`-Datensätze mit Nachrichten-ID, Dateibezeichnung, Zeile, Spalte und Argumenten. |

Methoden, die Werte zurückgeben — wie `call` — lösen `VeroScriptError` aus,
wenn das zurückgegebene `RunResult` nicht erfolgreich ist. `Session.call`,
`construct`, `call_method`, `call_method_bypassing_interceptor` sowie der Aufruf
eines `RetainedCallable` lösen außerdem bei explizitem `exit(n)`, einschließlich
`exit(0)`, `VeroScriptError` aus. Lesen Sie den Exit-Code aus
`error.result.exit_code` oder verwenden Sie `RetainedCallable.invoke`, um das
vollständige Ausführungsergebnis zu erhalten. Transport-, Typ-, Thread- oder
Callback-Fehler lösen je nach Fall `Error`, `TypeMismatchError`, `ThreadError`
oder `CallbackError` aus. Prüfen Sie `VeroScriptError.result` für den
strukturierten Fehler.

## Aufrufe und Zustandszugriff

Nach dem Laden eines Moduls kann eine Session Funktionen und Methoden aufrufen,
Objekte konstruieren sowie auf Felder und Globals zugreifen:

```Python
with Session() as session:
	session.load_source("""
struct Counter { int value = 0; }
int Add(int left, int right) { return left + right; }
""", "api.vs")
	assert session.call("Add", 20, 22) == 42
	instance = session.construct("Counter")
	session.set_field(instance, "value", 7)
	assert session.get_field(instance, "value") == 7
```

Verwenden Sie `has_function(name, argument_count)` und `has_method(instance,
name, argument_count)` vor optionalen Aufrufen. Globale Lese- und
Schreibzugriffe erfordern Hot-Reload-Zustandsunterstützung gemäß dem
Core-Laufzeitvertrag.

Die öffentlichen Namen für den Zustandszugriff sind `is_loaded`,
`get_global(name)` und `set_global(name, value)`. `load_source`, `load_file`,
`load_package` und `reload_package` geben ein `RunResult` zurück; `call`,
`construct`, `call_method`, `get_field` und `set_field` lösen `VeroScriptError`
aus, wenn das Operationsergebnis nicht erfolgreich ist. Verwenden Sie `clear()`,
um das geladene Programm zu verwerfen, und `reload()` für zustandserhaltendes
Neuladen von Quelltext.

## Backend und JIT-Richtlinie

`MIXED` ist der normale Ausgangspunkt. Unterstützte Funktionen können
optimierte Ausführung nutzen, während nicht unterstützte Rümpfe auf die VM
zurückfallen. `JIT` fordert sofortige Kompilierung an, ist jedoch kein strikter
Modus ohne Fallback. `VM` arbeitet ausschließlich interpretierend.


Verwenden Sie `JitPolicy` nur dann, wenn der Host Kompilierungsbudgets steuern
muss:

```Python
from veroscript import JitPolicy

session.set_jit_policy(JitPolicy(
	mixed_hot_call_threshold=2,
	max_compile_attempts=256,
	max_cached_entries=256,
	eager_compile_budget=64,
))
stats = session.jit_stats
```

Die Richtlinienfelder steuern die Hotness im Mixed-Modus, Kompilierungsversuche,
Cache-Einträge und sofortige Kompilierung. Statistiken sind Diagnosezähler,
keine Leistungsgarantien. Vergleichen Sie normale Nicht-Debug-Läufe mit festen
Eingaben und berücksichtigen Sie das Aufwärmen; der Bytecode-Cache verändert
die Kompilierungszeit, nicht die Skriptarbeit. Das Mapping `jit_stats` enthält
`direct_native_calls`, das generationsbezogene JIT-Aufrufe zählt, die einen
anderen nativen Einstiegspunkt ohne Umweg über die VM-Wertbrücke erreicht haben.

`jit_stats` ist ein eigener Snapshot des letzten Aufrufs. Tatsächliche
ausführbare Einstiegspunkte werden über `native_leaf_executions`,
`native_cfg_executions`, `bridge_executions`, `linear_executions`,
`vm_trampoline_executions`, `controlled_native_executions` und `aot_executions`
gemeldet, einschließlich Einstiegen, die fehlschlagen oder die Steuerung
übergeben. Kompilierungs- und Cache-Eintragszähler sind getrennt;
`direct_native_calls`, skalare Fast Paths und typisierte Schleifen zählen
verschachtelte Ereignisse und dürfen nicht als eigenständige Funktionseinstiege
addiert werden. VM-Ausführung belässt diese Zähler für ausführbare Einstiege auf
Null. Ein neuer Aufruf setzt sie zurück, selbst wenn kompilierter Code
wiederverwendet wird; `clear()` setzt den Session-Snapshot zurück.
`jit_cache_stats` behält kumulative Kompilierungs- und Ressourcensummen für den
wiederverwendbaren Kontext bei.

### Wiederverwendbarer Session-Code-Cache

<a id="session-jit-cache"></a>

`JitCacheLimits` steuert beibehaltenen Code über geeignete gewöhnliche
`Session.call`- / native `CallFunction`-Aufrufe hinweg; er ist vom
Bytecode-Cache getrennt. `JitPolicy.reuse_session_code` ist standardmäßig
`True`. Null für `max_compile_attempts` oder `max_cached_entries` bedeutet
unbegrenzte Anzahlen, auch im beibehaltenen Kontext. Wiederverwendung erfordert
eine ausgewählte kompatible JIT-Factory und eine wirksame JIT-fähige Richtlinie.
Persistente Sessions und stabile Callbacks können Code wiederverwenden. Native
Binding-Kataloge müssen eine Laufzeitrevision bereitstellen. Gesteuerte native
Ausführung kann einen Kontext mit übereinstimmenden Steuerungsanforderungen
wiederverwenden.

`max_native_bytes` ist standardmäßig 8 MiB und `max_retained_payload_bytes`
32 MiB; Null erlaubt keine Aufbewahrung dieser Ressource. Konfigurieren und
prüfen Sie dies über `session.set_jit_cache_limits(...)`,
`session.jit_cache_limits` und `session.jit_cache_stats`. Statistiken sind
abgeschlossene kumulative Kontextwerte, keine Live- oder prozessweiten
Speichermessungen. Das Ändern von Richtlinie, Limits, Konfiguration, Modul,
Backend oder einer beobachtbaren Host-Grenze macht den Kontext ungültig; ein
Ressourcenlimit wählt einen sicheren Fallback.

Gesteuertes `Backend.MIXED` verwendet standardmäßig die VM.
`session.set_jit_policy(JitPolicy(enable_controlled_mixed=True))` aktiviert
kompatible gesteuerte native Ausführung; explizites `Backend.JIT` ist von diesem
Schalter unabhängig. Nicht unterstützte Einstiegspunkte fallen vor der
Ausführung zurück. Debugging, beibehaltene Initialisierung und begrenzte
Bereinigung verwenden die VM.

## Neuladen und Threading

`Session` ist auf den Erstellerthread beschränkt. Schließen Sie sie auf dem
Erstellerthread. Native Aufrufe geben den GIL nach Möglichkeit frei, aber eine
einzelne `Session` und ein einzelnes `Value` sollten nicht gleichzeitig aus
mehreren Python-Threads verändert werden. Skript-Callbacks können auf
VM-Worker-Threads laufen; synchronisieren Sie daher gemeinsam genutzten
Python-Zustand in Callbacks.

Bei aktiviertem Hot Reload kompiliert `reload()` geänderten Quelltext neu und
versucht, kompatiblen Zustand zu migrieren. Inkompatible Werte können eine
Migration verhindern. Ein Skript-Rollback lässt native Nebeneffekte bestehen.


Prüfen Sie `CAPABILITIES & RuntimeCapabilities.RELOAD_STATUS`, bevor Sie
`session.reload_status` auf dem Erstellerthread lesen. Der zurückgegebene
`ReloadStatus`-Snapshot identifiziert das Neuladen über `operation_id` und
trennt `current_generation` von `committed_generation`. `PENDING` bedeutet,
dass der Kandidat vorbereitet ist und auf die Initialisierung wartet.
`REJECTED` belässt das vorherige Programm im Einsatz, und `ROLLED_BACK`
bedeutet, dass die Wiederherstellung abgeschlossen ist. `APPLIED_WITH_ERRORS`
bedeutet, dass der Kandidat übernommen wurde, bevor Ausführung oder Bereinigung
fehlschlugen. `RESET_REQUIRED` blockiert weitere Ausführungen. Erstellen Sie die
Session neu, falls `clear()` sie nicht zurücksetzen kann. Lebende externe Werte
können das Staging verhindern und dabei den vorherigen Status bewahren.

## VM-Auswahl

Das Standard-Python-Paket enthält die statische Bytecode-VM, sodass gewöhnliche
Sessions keine externe VM-Bibliothek benötigen.
`RuntimeCapabilities.VM_BACKEND_SELECTION` zeigt Unterstützung für die
Auswahl-API an. Verwenden Sie auf dem Erstellerthread der Session im Leerlauf
`set_vm_backend(path)` vor der ersten Ausführung, um eine kompatible VM-Datei
oder ein Verzeichnis zu wählen; `None` oder eine leere Zeichenkette löscht die
Auswahl. Ein fehlgeschlagener Austausch bewahrt die vorherige VM. Die Ausführung
friert die Auswahl ein, auch nach `clear()`; erstellen Sie eine neue Session, um
sie zu ändern. Diese Auswahl ist unabhängig von der Ausführungsrichtlinie
`Backend.VM`, `MIXED` oder `JIT`.

`get_vm_backend_info()` gibt einen eigenen `VmBackendInfo`-Snapshot mit `id`,
`version`, `target`, `library_path`, `capabilities`, `selected` und `frozen`
zurück. Eine statische VM hat einen leeren `library_path`; `selected`
unterscheidet dies von keiner ausgewählten VM. Der Snapshot bleibt nach einem
Austausch oder dem Schließen der Session gültig.

## Explizite JIT-Auswahl

Ausführungsrichtlinie und Backend-Auswahl sind getrennt. Ohne installierte
Modulumgebung liefert Runtime kein Standardmodul: `mixed` verwendet ohne
ausgewähltes Backend die VM; erzwungenes `jit` schlägt vor der Ausführung fehl.
Wählen Sie eine unabhängig installierte, kompatible Bibliotheksdatei oder ein
Verzeichnis mit `Session.set_jit_backend(path)`, während die Session auf ihrem
Eigentümerthread im Leerlauf ist. `set_jit_backend(None)` / `set_jit_backend("")`
deaktiviert die Auswahl. Ein fehlgeschlagener Austausch bewahrt das vorherige
Backend. Verwenden Sie `get_jit_backend()` / `get_jit_backend_info()` für die
tatsächlich ausgewählte Identität und nativen Fähigkeiten; `backend-services`
allein ist der Core-Dienstvertrag. Geeignete Aufrufe in persistenten Sessions
können das ausgewählte Backend verwenden. Datei-/Verzeichniserkennung und
ABI-Regeln sind im JIT-Leitfaden beschrieben.

[JIT](../../../../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/User/de-DE/index.md)

```python
with Session(backend=Backend.MIXED) as session:
	session.set_jit_backend("/absolute/path/to/Jit")
	session.load_source("int main(){ return 0; }")
	result = session.run()
```

## Einmalige Auswertung und Backend-Funktionen

In gewöhnlichen Sessions führt `run(RunMode.EVAL_ONCE)` den Modul-Initialisierer
einmal pro Aufruf aus, ohne `main` aufzurufen, und erlaubt die Kompilierung des
Initialisierers durch das ausgewählte JIT-Backend. `RunMode.EVAL` behält den
inkrementellen Pfad bei; `RunMode.SCRIPT` ruft zusätzlich `main` auf.
`RuntimeCapabilities.EVAL_ONCE` kündigt diesen Modus an. Hot-Reload-Sessions
bewahren initialisierte Globals und nutzen die VM für beibehaltene
Initialisierung.

`get_jit_backend_info()` gibt einen eigenen `JitBackendInfo`-Snapshot zurück.
Sein `capabilities` verwendet `JitBackendCapabilities`: `NATIVE_CODE`,
`PORTABLE_EXECUTION`, `NATIVE_TYPED_LOOPS` und `DIRECT_SCALAR_CALLS`. Verwenden
Sie diesen Snapshot zur Inspektion des ausgewählten Moduls; `CAPABILITIES`
beschreibt Core-Laufzeitdienste. Der Snapshot bleibt nach Backend-Austausch oder
Schließen der Session gültig.

## Kompilierungsdienste und Diagnoseschweregrad

`COMPILE_CAPABILITIES` und `CompileCapabilities.ANNOTATION_PROCESSING`
beschreiben Kompilierungsdienste unabhängig von `CAPABILITIES` und dem
ausgewählten JIT-Backend. `Diagnostic.severity` ist ein
`DiagnosticSeverity`-Wert: `ERROR`, `WARNING`, `INFORMATION` oder `HINT`. Prüfen
Sie `RunResult.success`, um festzustellen, ob die Operation erfolgreich war;
eine nicht leere Diagnoseliste kann nicht-fatale Meldungen enthalten.

`session.set_annotation_processing_service(handle)` bindet ein gültiges opakes
Handle an, das von einer nativen SDK-Erweiterung erstellt wurde, während die
Session im Leerlauf ist. Die Session kopiert dessen Konfiguration, sodass der
Erzeuger anschließend sein eigenes Handle freigeben darf. Halten Sie das native
Prozessormodul und Callback-Daten am Leben, bis der Dienst entfernt oder die
Session geschlossen wird. `None` oder `0` entfernt ihn. Beliebige
Ganzzahladressen sind keine Dienst-Handles. `register_annotation(...)`
deklariert Annotationsvokabular und installiert keinen Kompilierzeit-Prozessor.

## Host-Konsolenintegration

`Session(console_query=..., console_control=..., console_write=...)` akzeptiert
optionale Terminal-Callbacks. Die Abfrage gibt `ConsoleInfo(output_terminal,
color, cursor, clear, width, height)` zurück; Null-Abmessungen bedeuten
unbekannt. Der Controller erhält `ConsoleOperation` und zwei Ganzzahlen:
ANSI-Palette `0..15`/Standard=`-1`, Zeilenmodi nachher/vorher/alle=`0/1/2`,
nullbasierte Spalte/Zeile oder Sichtbarkeit `0/1`. Geben Sie `True` für
synchronen Erfolg zurück. Der Schreib-Callback erhält exakten Text ohne
Zeilenumbruch und gibt `bool` zurück. Das Weglassen behält gepufferte
Print-Callbacks bei. Halten und synchronisieren Sie Callbacks bis zum Schließen
der Session; Python-Callback-Ausnahmen werden als `CallbackError` gemeldet.
Koordinieren Sie vollständige Terminalsequenzen über Tasks hinweg.

## Aufgelöste Modulumgebungen und allgemeine Verarbeitung

`Session(module_environment=handle)` akzeptiert ein opakes Snapshot-Handle, das
mit `VeroScript::Interop::CreateModuleEnvironment` im passenden nativen SDK
erstellt wurde. Die Session behält die unveränderliche Umgebung; der Erzeuger
darf sein Handle nach der Konstruktion freigeben. Die Umgebung definiert
Quell-Eigentümerschaft, exakte Importe, Ressourcen, Kompilierungsdienste und
Ausführungsabhängigkeiten. Sie muss alle erforderlichen stdlib-Stammverzeichnisse
und Eigentümerschaften bereitstellen; Python fügt in diesem Modus kein
paketiertes stdlib-Stammverzeichnis hinzu. Erstellen Sie eine neue Session, um
den Snapshot zu ersetzen. Ein umgebungseigener Binding Catalog lehnt lokale
Registrierung ab; führen Sie Bindings daher vor der Veröffentlichung zusammen.
`None` oder `0` wählt die gewöhnliche Konfiguration; beliebige Adressen sind
ungültig. Fragen Sie `RuntimeCapabilities.MODULE_ENVIRONMENT` für Unterstützung
ab.

`set_compile_processing_service(handle)` bindet einen nativen
SDK-Dienst für allgemeine Verarbeitung mit denselben Leerlauf-,
Erstellerthread- und Lebensdauerregeln wie beim Annotationsdienst an. `None`
oder `0` entfernt ihn. Seine Fähigkeit ist
`CompileCapabilities.GENERAL_PROCESSING`; konfigurieren Sie
Skript-Kompilierungserweiterungen separat mit
`set_script_compile_extensions(...)`.

## Closures und lokaler statischer Speicher

Skript-Funktionswerte unterstützen initialisierte Captures und `mutable`.
`Value.clone()` und `retain_callable()` teilen dieselbe Closure-Umgebung; das
erneute Auswerten des Lambdas erstellt eine separate Umgebung.
Referenz-Captures behalten ihren Speicher nach der Rückkehr der erzeugenden
Skriptfunktion bei. Ein beibehaltenes Callable wird ungültig, wenn seine
Session geschlossen wird.

Lokale `static`-Variablen gehören zu einem Ausführungszustand. Gewöhnliche
`call()`-Operationen erzeugen frische Zustände; `hot_reload_enabled=True`
behält den Zustand zwischen Aufrufen bei. Das Schließen der Session gibt ihren
beibehaltenen statischen Zustand frei. Eigenständiges [Python AOT](aot.md)
lehnt Quell-Lambdas und lokale `static`-Deklarationen ab.

## Argumente für die Session-Backend-Auswahl

`Session.set_vm_backend` / `set_jit_backend`

Diese Session-Setter akzeptieren eine kompatible Datei bzw. ein Verzeichnis oder
eine installierte Backend-ID, wenn die bereitgestellte Modulumgebung ihren
Resolver mitbringt. `auto` fordert Umgebungskandidaten an; für die VM darf der
beibehaltene Produkt-Fallback genutzt werden. `none` oder eine leere native
Zeichenkette deaktiviert die Auswahl; `None` / `""` werden auf diese leere
Anforderung abgebildet. Bei einer neuen Session erlaubt das Weglassen einer
Backend-Einstellung die Umgebungsauswahl; es unterscheidet sich vom expliziten
Löschen dieser Einstellung. Beim Neukonfigurieren einer bestehenden Session
bewahrt das Weglassen der VM-Auswahl deren Ausführungsdomäne. Eine
fehlgeschlagene explizite Auswahl bewahrt das vorherige Backend. Setzen Sie dies
auf dem Erstellerthread im Leerlauf; VM-Änderungen müssen vor der Ausführung
erfolgen, da die Domäne nach Clear/Reload eingefroren bleibt. Die JIT-Auswahl
bleibt unabhängig von der Ausführungsrichtlinie VM/Mixed/JIT.

Einheitliche Regeln für automatische, explizite und deaktivierte Auswahl sind in
[Auswahl von Dienst-Backends](../../../../../../../VeroScript/Resources/Docs/User/de-DE/introduction.md#backend-selection)
dokumentiert.

<!-- docs-navigation -->

---

[Benutzerdokumentation](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../en-US/session.md) · [de-DE](session.md) · [es-ES](../es-ES/session.md) · [fr-FR](../fr-FR/session.md) · [it-IT](../it-IT/session.md) · [ja-JP](../ja-JP/session.md) · [ko-KR](../ko-KR/session.md) · [pt-BR](../pt-BR/session.md) · [ru-RU](../ru-RU/session.md) · [zh-CN](../zh-CN/session.md) · [zh-TW](../zh-TW/session.md)
