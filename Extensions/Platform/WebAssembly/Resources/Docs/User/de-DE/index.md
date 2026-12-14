# WebAssembly/WASM-SDK

`VeroScriptWebAssembly` ist ein UI-freies WebAssembly-SDK für Browser und andere JavaScript-Hosts.
Es bietet Quellcode-Prüfung und -Ausführung im Arbeitsspeicher. Es enthält kein HTML, CSS,
keinen Editor und kein UI-Framework; der Host ist für die Darstellung von Ausgabe und Diagnosen verantwortlich.

Ein Browser-Host benötigt WebAssembly, ECMAScript-Module und `bigint`-Unterstützung für
64-Bit-Ganzzahlen in Wasm. Kompilieren Sie den TypeScript-Wrapper als Teil des Builds der
Host-Anwendung in ein ECMAScript-Modul. Worker-Bereitstellungen nutzen zusätzlich Web Worker.

<a id="runtime-factory-configuration"></a>

Die TypeScript-Factories kopieren die Konfiguration des Aufrufers, bevor sie eine Emscripten-Instanz erzeugen. Dasselbe Optionsobjekt – einschließlich eines eingefrorenen Objekts – kann für unabhängige Laufzeiten wiederverwendet werden, ohne dass Exporte, Heaps oder Eigentümerschaft geteilt werden. Deklarierte Optionen `locateFile` und `wasmBinary` bleiben erhalten, auch wenn sie geerbt wurden.

## Artefakte und Bereitstellung

Stellen Sie die generierte Laufzeit und ihre Deklarationen als zusammengehörigen Satz bereit:

| Artefakt | Zweck |
| --- | --- |
| `veroscript-engine.mjs` | Emscripten-Modul mit Unterstützung für interaktive Eingabe. |
| `veroscript-engine.wasm` | WebAssembly-Binärdatei für die reguläre Laufzeit. |
| `veroscript-engine-fast.mjs` | Emscripten-Modul für nicht interaktive Läufe mit geringer Latenz. |
| `veroscript-engine-fast.wasm` | WebAssembly-Binärdatei für die Fast-Laufzeit. |
| `veroscript-webassembly.ts` | Quellcode des TypeScript-Wrappers. |
| `veroscript-webassembly.d.ts` | TypeScript-Deklarationen für den Wrapper und die WebAssembly-C-ABI. |
| `veroscript-engine.d.mts` und `veroscript-engine-fast.d.mts` | Deklarationen für Emscripten-Moduloptionen. |

Die Standardbibliothek und Lokalisierungskataloge sind im virtuellen Dateisystem des generierten
Moduls eingebettet. Importe wie `import "string.vs"` erfordern daher keinen separaten
Download der Standardbibliothek.

Der TypeScript-Einstiegspunkt lädt die gewählte Emscripten-Engine bei Bedarf.
Das Importieren des Wrappers lädt keine der beiden Engines herunter; die Wahl der Fast-Laufzeit
lädt ausschließlich die Fast-Engine, und die Wahl der regulären Laufzeit lädt ausschließlich
die interaktive Engine.

Das WebAssembly-SDK enthält weder die Desktop-CLI noch die gemeinsam genutzte Interop-Bibliothek oder
UI-Ressourcen. Wenn Sie es selbst bauen, verwenden Sie das Emscripten-SDK und halten Sie
`.mjs`, `.wasm`, Deklarationen und ABI-Versionen zusammen. Generierte Dateien sind
Release-Artefakte und sollten nicht manuell bearbeitet werden.

## Eine Laufzeit wählen

Verwenden Sie `createVeroScriptRuntime`, wenn ein Skript für asynchrone Eingabe pausieren kann.
Verwenden Sie `createFastVeroScriptRuntime` für Prüfungen und reguläre Läufe, bei denen alle
Eingaben bereits vorliegen:

```TypeScript
import {
	createFastVeroScriptRuntime,
	createVeroScriptRuntime,
} from "./veroscript-webassembly";

const runtime = await createFastVeroScriptRuntime();
console.log(runtime.supportsInteractiveInput); // false
runtime.dispose();

const interactive = await createVeroScriptRuntime();
console.log(interactive.supportsInteractiveInput); // true
interactive.dispose();
```

Die Fast-Laufzeit verzichtet auf eine programmweite Asyncify-Instrumentierung. Sie kann
`runSourceInteractive` nicht ausführen; ein Aufruf dieser Methode ist ein Fehler. Die reguläre
Laufzeit unterstützt asynchrone `readLine`-Callbacks und hält das Skript angehalten,
bis das zurückgegebene Promise aufgelöst wird.

## Ausführungs-Backends

`runSource` und `runSourceInteractive` akzeptieren `vm`, `mixed` oder `jit`:

Die veröffentlichten Module wählen kein JIT-Backend aus. `vm` interpretiert Bytecode; `mixed` bleibt der Standard und führt ebenfalls über die VM aus. `jit` liefert die strukturierte Diagnose `diag.jit_execution_requires_an_explicitly_selected_backend_file_directory_or_factory`, bevor Anwendungsinitialisierer oder `main` ausgeführt oder Eingaben angefordert werden. Bestehende Aufrufer, die `jit` verwendet haben, müssen `vm` oder `mixed` wählen. Die Richtliniennamen und C-ABI-IDs bleiben stabil; `result.backend` verzeichnet die angeforderte Richtlinie, und alle JIT-Zähler sind Null.

## TypeScript-API

Der Wrapper exportiert die folgenden öffentlichen Typen und Funktionen:

| API | Bedeutung |
| --- | --- |
| `VeroScriptDiagnosticSeverity` | `"error"`, `"warning"`, `"info"` oder `"hint"`. |
| `VeroScriptExecutionBackend` | `"vm" \| "mixed" \| "jit"`. |
| `VeroScriptLanguage` | Offener Zeichenfolgentyp mit kanonischer BCP-47-Kennung. |
| `VeroScriptDiagnostic` | Schweregrad, Meldung, Code, Datei sowie einsbasierte Zeile und Spalte. |
| `VeroScriptResult` | `abiVersion`, `operation`, `success`, `exitCode`, `exitRequested`, `backend`, `output`, `errorOutput`, `diagnostics`, optional `programHandle`, `timings` und `jit`. |
| `VeroScriptJitStatistics` | `compileAttempts`, `compiledEntries`, `bridgeTrampolineEntries`, `linearTrampolineEntries`, `vmTrampolineEntries`, `unsupportedEntries`, `dispatchAttempts`, `dispatches`, `fallbacks`, `hotFunctions` und `directNativeCalls` für einen Lauf. `directNativeCalls` zählt generationsbezogene native Aufrufe, die die VM-Wertbrücke umgehen. |
| `VeroScriptRuntime.supportsThreads` | Ob das Artefakt pthread-gestützte Nebenläufigkeit auf Skriptebene ankündigt. Die veröffentlichten Browser-Artefakte geben `false` zurück. |
| `VeroScriptRuntime.supportsCompiledPrograms` | Ob das Artefakt Programm-Handles nach dem Prinzip „einmal kompilieren, mehrfach ausführen“ unterstützt. Aktuell veröffentlichte Artefakte geben `true` zurück. |
| `VeroScriptVirtualFile` | `{ path: string; source: string }` Import-Overlay. |
| `VeroScriptSourceOptions` | Optionales `fileLabel` und virtuelle `files`. |
| `VeroScriptRunOptions` | Quelloptionen plus `input`, `args` und `backend`. |
| `VeroScriptInteractiveRunOptions` | Quelloptionen plus `args`, `backend` und `readLine`. |
| `VeroScriptInputRequest` | Nullbasierter Eingabeanforderungsindex, der an `readLine` übergeben wird. |
| `VeroScriptProgram` | Ein kompiliertes Programm mit den Operationen `disposed`, `run`, `runInteractive` und `dispose`. |
| `VeroScriptCompileResult` | Das Kompilierungsergebnis und ein optionales `VeroScriptProgram`; eine fehlgeschlagene Kompilierung gibt niemals ein Programm zurück. |
| `VeroScriptProgramRunOptions` | Laufbezogene Optionen `input`, `args` und `backend` für ein kompiliertes Programm. |
| `VeroScriptProgramInteractiveRunOptions` | Laufbezogene Optionen `args`, `backend` und `readLine` für eine interaktive Ausführung eines kompilierten Programms. |
| `VeroScriptRuntime` | Laufzeitzustand, Sprachauswahl, Prüfung, Ausführung und Freigabe. |
| `VeroScriptEngineModuleOptions` | Emscripten-Moduloptionen, die von den Factories weitergeleitet werden: `locateFile(path, prefix)` oder ein vorgeladenes `wasmBinary`. |
| `createVeroScriptRuntime(options?)` | Erzeugt eine Laufzeit mit Unterstützung für interaktive Eingabe. |
| `createFastVeroScriptRuntime(options?)` | Erzeugt eine nicht interaktive Laufzeit mit geringer Latenz. |
| `runtime.compileSource(source, options?)` | Kompiliert Quellcode und virtuelle Dateien einmalig für wiederholte Ausführungen. |

Das reguläre Ausführungsmuster lautet:

```TypeScript
import { createVeroScriptRuntime } from "./veroscript-webassembly";

const runtime = await createVeroScriptRuntime();
try {
	runtime.setLanguage("zh-CN");
	const result = runtime.runSource(
		`int main(string[] args)
{
	print("argument count={}", len(args));
	return 0;
}`,
		{
			fileLabel: "main.vs",
			args: ["alpha", "beta"],
			backend: "mixed",
		},
	);
	console.log(result.output, result.diagnostics);
}
finally
{
	runtime.dispose();
}
```

Gebundene Methodenaufrufe und andere native Wiedereintritte in die VM unterliegen dem Plattform-Stackschutz von Core. Übermäßige Verschachtelung liefert `diag.call_stack_overflow`. Dieser Schutz ist unabhängig vom Aufruftiefenlimit für reguläre interpretierte Rekursion. Verringern Sie die Verschachtelung nativer Wiedereintritte, bevor Sie es erneut versuchen.

## Einmal kompilieren, mehrfach ausführen

Rufen Sie für wiederholte Ausführungen unveränderten Quellcodes einmalig `compileSource` auf und verwenden Sie das zurückgegebene Programm wieder. Dies vermeidet wiederholtes Parsen, Importauflösung, semantische Analyse und Bytecode-Generierung:

```TypeScript
const compiled = runtime.compileSource(
	`int main(string[] args)
{
	return len(args);
}`,
	{ fileLabel: "main.vs" },
);

if (compiled.program) {
	const first = compiled.program.run({ args: ["one", "two"], backend: "mixed" });
	const second = compiled.program.run({ args: ["one"], backend: "vm" });
	console.log(first.exitCode, first.timings?.executeMs, first.jit?.dispatches);
	console.log(second.exitCode, second.timings?.executeMs);
	compiled.program.dispose();
}
```

Die Kompilierung akzeptiert dasselbe `fileLabel` und dasselbe Overlay virtueller `files` wie die Quellprüfung, jedoch keine Laufzeitoptionen `input`, `args` oder `backend`. Jeder nachfolgende Aufruf von `program.run` erhält einen frischen Ausführungszustand und kann eigene Eingaben, Argumente und ein eigenes Backend wählen. Der kompilierte Bytecode wird geteilt; VM-Zustand und JIT-Statistiken gelten pro Lauf.

Die reguläre Laufzeit unterstützt außerdem `program.runInteractive({ args, backend, readLine })`. Die Fast-Laufzeit unterstützt keine interaktive Ausführung. Verwenden Sie die Fähigkeits-Flags `supportsCompiledPrograms` und `supportsInteractiveInput`, wenn Sie mit Artefakten arbeiten, deren Deklarationen aus einer anderen Version stammen können. Rufen Sie `program.dispose()` auf, wenn das Handle nicht mehr benötigt wird; das Freigeben der Laufzeit gibt alle verbleibenden Programm-Handles frei.

Factory-`options` werden an das generierte Emscripten-Modul weitergeleitet. Verwenden Sie `locateFile(path, prefix)`, wenn die `.wasm`-Datei über eine benutzerdefinierte URL ausgeliefert wird, oder `wasmBinary`, wenn die Binärdatei bereits als `ArrayBuffer` oder `Uint8Array` geladen wurde.

`checkSource` validiert Quellcode, ohne `main` aufzurufen. `runSource` prüft und führt Quellcode aus. Sowohl `void main(string[] args)` als auch `int main(string[] args)` sind gültige Einstiegspunkte. Ein erfolgreiches `int main` mit Rückgabewert ungleich Null belässt `success` auf `true` und wird über `exitCode` gemeldet. Der Wrapper lehnt NUL-Zeichen ab und validiert das zurückgegebene ABI-JSON, bevor er es dem Host bereitstellt.

## Ergebnisse und Exit-Zustand

`VeroScriptResult.success` meldet, ob Kompilierung und Ausführung normal abgeschlossen wurden; dies ist nicht gleichbedeutend mit `exitCode === 0`. Ein erfolgreiches `int main` kann einen Exit-Code ungleich Null zurückgeben. `exitRequested` ist nur dann `true`, wenn das Skript explizit `exit(n)` aufgerufen hat; ein reguläres `return` aus `int main` setzt es nicht.

`backend` enthält das ausgewählte Backend eines Laufs und ist `null` bei Prüfungen oder API-Fehlern. Eine erfolgreiche Kompilierung hat `operation: "compile"` und ein Nicht-`null`-`programHandle`; eine fehlgeschlagene Kompilierung hat kein Programm. `timings.compileMs` misst die Kompilierung und `timings.executeMs` einen Programmlauf. Das optionale Objekt `jit` meldet die JIT-Aktivität für diesen Lauf; in den veröffentlichten Modulen sind alle JIT-Zähler Null. `output` und `errorOutput` enthalten erfassten Text. Diagnosen verwenden einsbasierte Quellkoordinaten.

## Sprachauswahl

Web-Laufzeiten starten deterministisch mit `en-US`. Verwenden Sie die Katalogmetadaten, anstatt eine Sprachenliste hart zu kodieren:

```TypeScript
const languages = runtime.availableLanguages;
runtime.setLanguage("ja-JP");
console.log(runtime.language);
```

Es können nur Kataloge ausgewählt werden, die im aktuellen Web-Build eingebettet sind. Die ausgewählte Sprache wird vor jeder Wrapper-Operation erneut angewendet. Der zugrunde liegende Gebietsschemazustand gilt prozessweit innerhalb eines Wasm-Moduls; verwenden Sie daher nicht gleichzeitig zwei Laufzeiten mit unterschiedlichen Sprachanforderungen in einem Modul, sondern nutzen Sie getrennte Web Worker zur Isolation.

## Virtuelle importierte Dateien

`files` stellt ungespeicherte Module für eine einzelne Prüfung oder Ausführung bereit. Pfade und Quellen müssen gepaarte Einträge bilden, und das Overlay schreibt nicht in ein reales Dateisystem:

```TypeScript
const result = runtime.runSource(
	`import "helper.vs";

int main()
{
	return answer();
}`,
	{
		fileLabel: "main.vs",
		files: [{
			path: "helper.vs",
			source: `export int answer()
{
	return 42;
}`,
		}],
	},
);
```

## Interaktive Eingabe

Verwenden Sie die reguläre Laufzeit und `runSourceInteractive`, wenn das Skript `read_line`, typisierte Eingabe oder `pause` verwendet:

```TypeScript
const result = await runtime.runSourceInteractive(source, {
	args: [],
	readLine: async ({ index }) => terminal.readLine(index),
});
```

Geben Sie `null` für Dateiende (EOF) zurück. Pro Wasm-Modul darf jeweils nur ein interaktiver Lauf auf Eingabe warten. Der TypeScript-Wrapper lehnt andere Operationen und die Freigabe ab, solange eine Eingabe aussteht. Auf Ebene der direkten C-ABI ist das gesamte Modul geschützt: Erstellungsfunktionen und Text-Getter liefern `null`, zustandsbehaftete Textoperationen liefern einen API-Fehler, numerische Getter und Programmoperationen liefern Null, und `destroy` wird ignoriert, bis der interaktive Aufruf abgeschlossen ist. Speicheroperationen liefern `Busy` (`9`), Speicherergebnis-Getter liefern Null, und die Lease-Freigabe bleibt verfügbar.

Ein Allokationsfehler der Eingabebrücke oder eine Zeile, die den Wasm32-Allokationsbereich überschreitet, liefert ein fehlgeschlagenes API-Ergebnis. Das Modul bleibt für nachfolgende Läufe verfügbar; `null` signalisiert weiterhin normales EOF.

## Host- und Seitengrenzen

Reguläres `runSource` und `checkSource` sind nach der Modulerstellung synchron.
Führen Sie sie in einem Web Worker aus, damit ein unbegrenztes Skript den Hauptthread
der Seite nicht blockieren kann; beenden Sie den Worker, um ein solches Skript abzubrechen.
Verwenden Sie eine Laufzeit wieder, anstatt für jede Anfrage ein neues WebAssembly-Modul zu erzeugen.

Die aktuelle Browser-Basislinie verspricht kein `spawn` auf Skriptebene als
browserübergreifende Nebenläufigkeits-API. Browser-pthreads sind nicht erforderlich, sodass die
veröffentlichte Integration keine COOP/COEP-Header benötigt. `supportsThreads` ist
für beide veröffentlichten Artefakte `false`. Channel-, Mutex-, Semaphor- und
Synchronized-Value-Operationen, die keinen Task starten, bleiben innerhalb einer Ausführung
verfügbar; ein Versuch zu spawnen meldet `diag.failed_to_spawn_task_thread`.
Führen Sie unabhängige Programme in getrennten Web Workern aus. Asynchrone Eingabe wird nur
von der regulären Laufzeit unterstützt. Für den schrittweisen Ablauf zur interaktiven Eingabe
siehe das [Tutorial zur interaktiven Eingabe im WebAssembly-SDK](../../../../../../../Resources/Docs/Tutorials/de-DE/toolchain/16-web-interactive-input.md).

## C++-Fassade und C-ABI

Erfolgreiche Quellcode-Läufe über `FRuntime` liefern ebenfalls dieselben JIT-Statistiken
wie das JSON-Ergebnis, einschließlich `directNativeCalls`.

WebAssembly-Code kann `VeroScript::WebAssembly::FRuntime` nutzen, einschließlich Sprachauswahl,
Quellprüfung, Quellausführung, virtueller Dateien, Eingabeströmen, Backend-Namen und
JSON-Ergebniskonvertierung. Die aktuelle C++-Fassade stellt Quellprüfungs- und -ausführungsoperationen
direkt bereit; die Eigentümerschaft an einmal kompilierten Programmen wird durch die C-ABI
und den TypeScript-Wrapper bereitgestellt.

Hosts, die den TypeScript-Wrapper nicht nutzen, können `VeroScriptWebAssemblyC.h` einbinden.
Die C-ABI stellt zudem `vero_web_compile_source_with_context`,
`vero_web_run_program`, `vero_web_run_program_interactive` und
`vero_web_destroy_program` bereit. Ein kompiliertes Programm-Handle gehört zu seiner Laufzeit,
kann mit frischem Zustand ausgeführt werden und muss vor der Zerstörung der Laufzeit freigegeben
werden. Backend-IDs sind `0 = VM`, `1 = Mixed` und `2 = JIT`. Die Sprachzeichenfolge bleibt
bis zu einem erfolgreichen Sprachwechsel oder der Zerstörung der Laufzeit gültig.
Die JSON-Zeichenfolge der verfügbaren Sprachen bleibt bis zur nächsten Abfrage der verfügbaren
Sprachen oder der Zerstörung der Laufzeit gültig. Sonstiges zurückgegebenes JSON gehört der
Laufzeit bis zum nächsten API-Aufruf, der laufzeitbesessenen Text zurückgibt, oder bis zur
Zerstörung; Eingabezeichenfolgen und -Arrays werden nur für die Dauer des Aufrufs ausgeliehen.

Für die tieferliegende sprachübergreifende Prozess-ABI siehe das [Interop-SDK](../../../../../../../VeroScriptInterop/Resources/Docs/User/de-DE/index.md).

## Verwalteter Speicher

Host-API: `runtime.memory` / `runtime.memory.setLimits` (`bigint`). Siehe die [`std::memory`](../../../../../../../VeroScript/Resources/Docs/User/de-DE/standard-library/memory.md)-Referenz für Eigentümerschaft, Kontingente, Ablauf von Views und Leases.

<a id="managed-memory-contract"></a>

Die Host-Fassade unterstützt Puffer, Slices, Kopien, skalare Lese-/Schreibvorgänge, Schnappschüsse und explizite Leases. Größen, Offsets, Kontingente, IDs und 64-Bit-Ganzzahlen verwenden `bigint`; skalare Lese-/Schreibvorgänge akzeptieren Little- oder Big-Endian. `fromArray` erstellt einen besessenen Schnappschuss, einschließlich Node.js-`Buffer`-Eingaben, und `toArray` gibt eine Kopie zurück. Geben Sie Regionen nach Abschluss frei. Ein Lease fixiert seinen zugrunde liegenden Speicher, verhindert Größenänderungen und bleibt auch nach der Freigabe der Laufzeit freigebbar. `withBytes` akzeptiert nur synchrone Callbacks: Geben Sie dieses Lease innerhalb des Callbacks nicht frei, behalten Sie keine schreibbaren Views zurück und vergrößern Sie dort nicht den Wasm-Heap. Schreibgeschützte Leases liefern Kopien; schreibbare Views werden nach Heap-Wachstum zwischen Callbacks neu aufgebaut. Zustandsbehaftete Speicheraufrufe werden abgelehnt, solange interaktive Eingabe aktiv ist.

Host-Regionen und Skript-Sessions haben getrennte Kontingente, anfänglich 16 MiB pro Puffer und 32 MiB einbehalten in jedem Kontext. `runtime.memory.setLimits` ändert nur die Kontingente für Host-Regionen; Null bedeutet unbegrenzt. Diese Kontingente decken verwalteten Byte-Speicher ab, nicht den gesamten Wasm-Heap oder eine vollständige Sandbox.

## Core-Kompatibilität und Diagnosen

<a id="compiler-diagnostics"></a>

Der eingebettete Compiler bereitet dateiübergreifende Deklarationen vor und akzeptiert strukturierte Annotationen; unbekannte Annotationen verbleiben als Metadaten. Das Browser-SDK registriert keine nativen Annotationsprozessoren. Importieren Sie `delegate.vs` für `std::delegate` und `std::multicast_delegate`, deren Member kleingeschriebene Namen verwenden. Diagnosen bewahren `error`, `warning`, `info` und `hint`; erfolgreiche Ergebnisse können Nicht-Fehler-Diagnosen enthalten. Die Quellausführung behält Kompilierungsdiagnosen bei, während wiederverwendbare Programme sie im Kompilierungsergebnis bereitstellen. Der Bytecode verwendet den festen Bezeichner `VSBC` und die Formatversion `0.7.1`. Erstellen Sie Pakete und Caches aus älteren Entwicklungsbuilds neu.

## Interaktive Eigentümerschaft

Interaktive Aufrufe prüfen das Modul nach dem Lesen der Optionen erneut. Wiedereintretende oder bereits freigegebene Anfragen werden abgelehnt, bevor die Eigentümerschaft am Eingabe-Provider übernommen wird, sodass ein aktiver Lauf und seine verbleibende Eingabe erhalten bleiben.

<a id="input-provider-failures"></a>

Fehler im SDK-Eingabe-Provider und zurückgewiesene Promises brechen die aktuelle Ausführung ab und weisen mit dem ursprünglichen Fehler zurück; ungültige Ergebnistypen und Zeilen mit NUL-Zeichen weisen mit `TypeError` zurück. Ein Fehler setzt den nativen Stack fort und führt die Bereinigung durch, sodass er nicht mit EOF gefolgt von regulärer Skriptausführung verwechselt werden kann. Die Laufzeit und das kompilierte Programm bleiben wiederverwendbar. `null` bedeutet weiterhin normales EOF. Unmarkierte Rohmodul-Provider behalten ihren bestehenden EOF-Fallback für abgelehnte oder ungültige Eingaben bei.

## Konsolenausgabe und Fähigkeiten

<a id="console-capabilities"></a>

`std::console::write` hängt Text ohne Zeilenumbruch an `output` an; `flush` leert die Standardausgabe. `std::console::error` nutzt den diagnostischen Zeilenkanal des Hosts: Eine nicht abgeschlossene letzte Zeile erhält in `errorOutput` einen Zeilenumbruch. Das SDK besitzt keinen Terminal-Host: Fähigkeitsabfragen geben `false` zurück, Abmessungen sind Null, und gültige Farb-, Cursor- und Löschoperationen geben `false` zurück, ohne Escape-Sequenzen oder das Löschen erfassten Texts. Asynchrone Eingabeunterstützung ist unabhängig von Terminalfähigkeiten.

Ungültige Farbnamen, Löschmodi, Cursorkoordinaten, Argumenttypen oder Argumentanzahlen erzeugen weiterhin Diagnosen vor dem Fallback für nicht unterstützte Terminals. Die Laufzeit bleibt nach einer Ablehnung wiederverwendbar. Erfasster Text wird nach Abschluss der Ausführung in `VeroScriptResult` zurückgegeben.

## Aktuelle Sprachfunktionen

<a id="compiler-and-application-services"></a>

Beide Engines unterstützen kleingeschriebenes `pair<T, U>` / `std::pair`, `std::attribute<T>`, `std::bind_method` sowie die eingebetteten Module `attribute.vs`, `callable.vs`, `i18n.vs`, `compiler.vs` und `traits.vs`. `std::i18n::context` für Anwendungen unterstützt literalen Text, typisierte benannte Formatierung und unabhängige Schnappschüsse; seine Sprache ändert nicht die SDK-Diagnosesprache. Das SDK stellt keine Anwendungsressourcen- oder Formatierungs-Provider bereit.

`import compiler "builder.vs";` kann während `checkSource`, `compileSource` oder `runSource` eine Skript-Kompilierungserweiterung aus `files` laden. Eine Prüfung kann daher Erweiterungscode ausführen, obwohl sie `main` der Anwendung nicht aufruft. Core wendet seine Standard-Erweiterungslimits und Fähigkeitsrichtlinien an. Verwenden Sie einen Web Worker, wenn die Kompilierung durch das Frontend unterbrechbar bleiben muss. Fehler in Erweiterungen erzeugen Diagnosen und belassen die Laufzeit wiederverwendbar.

## Interaktiver Stack-Arbeitsbereich

Interaktive Eingabe kann innerhalb verschachtelter gebundener Methodenaufrufe unterbrochen werden. Tiefer nativer Wiedereintritt unterliegt weiterhin dem Aufrufstack des Hosts; die Fast-Engine erfordert, dass alle Eingaben vor der Ausführung bereitgestellt werden.

## Abgleich von Annotationsnamen

<a id="annotation-name-matching"></a>

Annotationsnamen unterscheiden standardmäßig Groß- und Kleinschreibung. Eine Skript-Kompilierungserweiterung kann vor der Registrierung `annotation_definition.case_sensitive = false` setzen, um für diese Definition eine gebietsschemaunabhängige ASCII-Groß-/Kleinschreibungsnormalisierung auszuwählen. Prozessor-Abonnements sowie Reflektion über `has_annotation`, `find_annotations` und `annotation_info.matches_name` folgen dieser Richtlinie. `name()` und `raw_text()` bewahren die Schreibweise aus dem Quellcode; `definition().case_sensitive()` meldet die Richtlinie. Bei `@Name`-Annotationen erfordern `find_annotations` und `matches_name` das `@`-Präfix; `has_annotation` erlaubt das Weglassen. Argumentnamen, Metadatenschlüssel und nicht registrierte Annotationen unterscheiden weiterhin Groß- und Kleinschreibung.

## Core-Ausführung und Limits

<a id="numeric-and-library-limits"></a>

Core stellt `std::bigint` und `std::rational` über `bigint.vs`, `rational.vs` und `core.vs` bereit. Sie bewahren exakte Ganzzahl- und Rationalwerte innerhalb der VM; verwenden Sie `to_string()`, wenn exakter Text exportiert werden soll. Sie sind getrennt vom JavaScript-`bigint`, das für Wasm-ABI-Argumente fester Breite verwendet wird. Verschachtelte generische Typen, geerbte verschachtelte Typen und lokale Typen folgen den Core-Gültigkeits- und Zugriffsregeln.

`runtime.setStandardLibraryLimits(maxTextBytes, maxReadBytes, maxSplitParts)` akzeptiert vorzeichenlose 64-Bit-`bigint`-Limits für Textbytes pro Operation, Block-Lese-Bytes und Split-Teile. Null fügt kein Host-Limit hinzu; weggelassene Argumente werden auf Null zurückgesetzt. Änderungen gelten für nachfolgende Quellcode- und interaktive Läufe sowie den nächsten Lauf bestehender kompilierter Programme. Änderungen werden abgelehnt, solange auf interaktive Eingabe gewartet wird. Diese Limits sind getrennt von Kontingenten für verwalteten Speicher und numerischen Core-Limits; sie begrenzen nicht den gesamten Wasm-Heap. Die Web-API nutzt die endlichen Standard-Numeriklimits von Core.

<!-- docs-navigation -->

---

[Benutzerdokumentation](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
