# C#-Sitzungen und Laufzeit

## Bereitstellung

Referenzieren Sie das Paket `VeroScript.CSharp` und stellen Sie eine vertrauenswürdige dynamische Bibliothek `VeroScriptInterop` für das jeweilige Betriebssystem und die Architektur bereit. Das verwaltete Paket installiert weder eine .NET-Laufzeit noch native RID-Assets. Wenn sich die native Bibliothek nicht in einem sicheren Loader-Verzeichnis befindet, setzen Sie `VEROSCRIPT_INTEROP_LIBRARY` auf einen absoluten Pfad. Relative Bibliothekspfade werden abgelehnt, um Mehrdeutigkeiten bei der Suche im Arbeitsverzeichnis zu vermeiden. Setzen Sie diesen Pfad vor dem ersten SDK-Aufruf. Nachfolgende Aufrufe verwenden die gewählte native Bibliothek weiter.

Das Paket stellt verwaltete Assets für .NET 8 und .NET 9 bereit. Der Host wählt zwischen frameworkabhängiger und eigenständiger Bereitstellung; die native Bibliothek muss dennoch zur Prozessarchitektur passen.

## Konfiguration

`VeroScriptConfiguration` umfasst:

| Eigenschaft | Bedeutung |
| --- | --- |
| `ImportPaths` | Zusätzliche Modulsuchpfade. |
| `ImplicitImportPaths` | Dateien, die implizit in jedes Quellmodul importiert werden. |
| `ScriptArguments` | Argumente, die an `main(string[] args)` übergeben werden. |
| `Defines` | Objektähnliche Makros oder Definitionen für bedingte Kompilierung. |
| `StandardLibrarySearchPaths` | Zusätzliche Stammverzeichnisse für die Standardbibliothek. |
| `SourceOverlays` | Pfad-/Quell-Überschreibungen im Arbeitsspeicher. |
| `PredefinedMacros` | Strukturierte Host-Makros. |
| `BytecodeCacheDirectory` und `UseBytecodeCache` | Speicherort und Schalter für den Bytecode-Cache. |
| `MaxCallDepth` | Rekursionslimit pro Lauf; Null verwendet den Laufzeitstandard. |
| `MaxInstructions` | Maximale Anzahl ausgeführter Instruktionen über VM und geeignete kontrollierte JIT-Pfade; Null bedeutet unbegrenzt. |
| `TimeoutMilliseconds` | Echtzeit-Ausführungslimit; Null bedeutet unbegrenzt. |
| `EnableExecutionControl` | Aktiviert kooperatives Abbrechen für die Sitzung. |
| `CapabilityPolicyEnabled` | Aktiviert die Nebenwirkungsrichtlinie der Standardbibliothek. |
| `AllowedScriptCapabilities` | Gewährt Datei-, Umgebungs-, Konsolen- und Task-Spawn-Fähigkeiten, wenn die Richtlinie aktiviert ist. |
| `ExecutionBackend` | `Vm`, `Mixed` (Standard) oder `Jit`. |
| `AllowCircularImports` | Ob zyklische Modulgraphen erlaubt sind. |
| `AllowProjectWideAccess` | Ob nicht exportierte Deklarationen projektweit geteilt werden. |

Wenden Sie die Konfiguration an, bevor Sie den Quellcode laden:

```CSharp
session.ApplyConfiguration(new VeroScriptConfiguration
{
	ImportPaths = ["modules"],
	ScriptArguments = ["release"],
	ExecutionBackend = VeroScriptExecutionBackend.Mixed,
	UseBytecodeCache = true,
	AllowCircularImports = true,
});
```

## Laden, Ausführen und Aufrufen

`LoadSource` kompiliert einen Quellpuffer im Speicher und `LoadFile` lädt eine Datei. `Run(VeroScriptRunMode.Script)` initialisiert das Modul und ruft `main` auf; `Eval` nutzt den inkrementellen Auswertungspfad. `EvalOnce` führt die Initialisierung ohne `main` aus und erlaubt die Initialisierer-JIT-Ausführung mit einem gewählten Backend. Gewöhnliche Sitzungen initialisieren bei jedem Lauf einen frischen Zustand; Hot-Reload-Sitzungen behalten initialisierte globale Variablen bei und verwenden die VM für die beibehaltene Initialisierung. Dieser Modus erfordert `VeroScriptCapabilities.EvalOnce`; ältere Laufzeiten werfen vor der Ausführung `NotSupportedException`. Eine Sitzung kann außerdem ein `VeroScriptPackage` laden oder neu laden. `Clear` verwirft den geladenen Programmzustand, und `SetInput` liefert den Puffer, den die Eingabefunktionen der Standardbibliothek für die nächste Ausführung verwenden.

Prüfen Sie nach dem Laden den Sitzungszustand mit `IsLoaded` und nutzen Sie `CallFunction`, `CallMethod`, `Construct`, `GetField`, `SetField`, `GetGlobal` und `SetGlobal`. Die Überladung mit einem Ziel-`VeroScriptValue` vermeidet das Allozieren eines separaten Rückgabe-Wrappers, wenn der Host bereits einen besitzt.

Verwenden Sie `HasFunction` und `HasMethod` vor optionalen Aufrufen. Aktivieren Sie das zustandsbewahrende Neuladen von Quellcode explizit, bevor Sie `Reload` aufrufen:

```CSharp
session.HotReloadEnabled = true;
var reloaded = session.Reload();
```

Rufen Sie `GetReloadStatus()` nach `Reload`, `ReloadPackage` oder nach der Ausführung, die den Ersatz initialisiert, auf dem Erstellungs-Thread auf. `Pending` bedeutet, dass der Kandidat auf die Initialisierung wartet, `RolledBack` stellt die vorherige Generation wieder her, und `AppliedWithErrors` bedeutet, dass der Kandidat vor einem späteren Fehler übernommen wurde. Prüfen Sie `CommittedGeneration` und `OperationId`, um das Ergebnis zu identifizieren. Rufen Sie bei `ResetRequired` `Clear` auf und laden Sie das Programm neu. Erstellen Sie die Sitzung neu, falls sie nicht geleert werden kann. Diese Abfrage bewahrt Diagnosen und erfordert `VeroScriptCapabilities.ReloadStatus`.

Wenn ein Backend-Resolver `ApplyConfiguration` ablehnt, wirft er `VeroScriptException` mit dem nativen Grund und behält die vorherige Abbruchrichtlinie bei. Eine abgelehnte Änderung von `HotReloadEnabled` wirft ebenfalls eine Ausnahme. Prüfen Sie `GetReloadStatus()` und folgen Sie der gemeldeten Wiederherstellungsanweisung. Abbruchfehler melden die Abbruchoperation und ihren nativen Status. Wenn die Ausführungssteuerung deaktiviert ist, bleibt der vorherige native Fehler für den Erstellungs-Thread verfügbar.

`VeroScriptRunResult` meldet `Success`, `ExitRequested`, `ExitCode` und die Anzahl der Diagnosen. Kompilierungs- sowie Skript-/Laufzeitfehler werden normalerweise als `Success == false` zurückgegeben. Auch eine native Besitzablehnung kann einen fehlgeschlagenen Lauf mit strukturierten Diagnosen zurückgeben; prüfen Sie das Ergebnis und `GetDiagnostics()`. Andere native Statusfehler werfen `VeroScriptException`; verwaltete Argument-, Lebensdauer- und ABI-Kompatibilitätsprüfungen werfen die entsprechenden verwalteten Ausnahmen.

## Ausführungslimits, Abbruch und Fähigkeiten

`MaxInstructions` und `TimeoutMilliseconds` sind kooperative Limits pro Ausführung; Null deaktiviert das jeweilige Limit. VM- und geeignete kontrollierte JIT-Pfade bewahren Instruktionszählung, Limits, Abbruch und Fähigkeitseinschränkungen. Kontrolliertes `Mixed` verwendet standardmäßig die VM; aktivieren Sie `VeroScriptJitPolicy.EnableControlledMixed` erst nach Messung der Ziel-Workload. Die explizite Auswahl von `Jit` ist von diesem Schalter unabhängig. Nicht unterstützte oder VM-bevorzugte Einstiege behalten den kontrollierten VM-Fallback. Eine Limit- oder Abbruchanforderung beendet einen bereits laufenden nativen oder verwalteten Host-Callback nicht gewaltsam.

Wenn `EnableExecutionControl` wahr ist, rufen Sie `RequestCancellation()` auf, um den Abbruch der aktiven Ausführung anzufordern. Die Methode ist thread-sicher und die einzige Sitzungsoperation, die von einem Nicht-Eigentümer-Thread aus aufgerufen werden darf. Halten Sie die Sitzung lebendig, bis der Aufruf zurückkehrt. Die Anforderung ist kooperativ und wird möglicherweise erst an sicheren Ausführungspunkten beobachtet. Das erfolgreiche Anwenden einer Konfiguration setzt das Abbruch-Token der Sitzung zurück, sodass die Sitzung nach einem Abbruch für eine weitere Ausführung vorbereitet werden kann.

Wenn `CapabilityPolicyEnabled` wahr ist, stehen Nebenwirkungen der Standardbibliothek nur die Flags in `AllowedScriptCapabilities` zur Verfügung: `FileRead`, `FileWrite`, `FileDelete`, `EnvironmentRead`, `EnvironmentWrite`, `ConsoleInput`, `ConsoleOutput`, `TaskSpawn` und `ProcessDirectoryChange`. `chdir` erfordert sowohl `EnvironmentWrite` als auch `ProcessDirectoryChange`. Die Richtlinie deckt Built-ins ab; Host-Callbacks bleiben für ihre eigene Autorisierung verantwortlich. Bei deaktivierter Richtlinie behalten diese Built-ins das standardmäßige Verhalten bei, alles zuzulassen.

## Diagnosen und Lokalisierung

Verwenden Sie `GetDiagnostics()` für strukturierte Datensätze und `GetDiagnosticArguments(index)` für Katalogplatzhalter. `FormatDiagnostic` formatiert einen Datensatz in der aktuellen Prozesssprache. `VeroScriptRuntime` stellt `AbiVersion`, `RuntimeVersion`, `HostPlatform`, `Capabilities`, `CurrentLanguage` und das JSON der verfügbaren Sprachen bereit. `GetLastError()` gibt den letzten Fehlertext auf Sitzungsebene zurück, wenn ein Transport- oder Adapterfehler zusätzlichen Kontext erfordert.

```CSharp
VeroScriptRuntime.CurrentLanguage = "zh-CN";
var diagnostic = session.FormatDiagnostic(0);
```

Laufzeitmeldungen verwenden den ausgewählten Katalog. Reine Adapterfehler und Fallback-Platzhalter verwenden englischen Text.

## Backends und JIT-Richtlinie

`Mixed` verwendet JIT-Kompilierung für unterstützte Funktionen und VM-Fallback für den Rest. `Jit` fordert Eager-Kompilierung an, ist aber kein strikter Modus ohne Fallback; `Vm` nutzt ausschließlich den Interpreter. Ein angehängter Debugger erzwingt die VM-Ausführung. Hot Reload verwendet die VM für die beibehaltene Initialisierung. Geeignete Aufrufe können das gewählte JIT-Backend nutzen.

```CSharp
session.SetJitPolicy(new VeroScriptJitPolicy(
	MixedHotCallThreshold: 2,
	MaxCompileAttempts: 256,
	MaxCachedEntries: 256,
	EagerCompileBudget: 64));
VeroScriptJitStats stats = session.GetLastJitStats();
```

Die Statistiken beschreiben Kompilierungs-, Dispatch-, Fallback-, Budget- und Schnellpfad-Aktivitäten für die letzte Ausführung. `DirectNativeCalls` zählt generationsbezogene JIT-Aufrufe, die einen anderen nativen Einstieg erreichten, ohne über die VM-Wertbrücke zu laufen. Dies sind Diagnosezähler, keine Leistungsgarantien. Messen Sie normale Nicht-Debug-Läufe mit festen Eingaben und berücksichtigen Sie das Aufwärmen.

### Native JIT-Fähigkeiten und Zähler

`NativeLeafExecutions`, `NativeCfgExecutions`, `BridgeExecutions`, `LinearExecutions` und `VmTrampolineExecutions` zählen tatsächliche gewöhnliche ausführbare Einstiege während der letzten Ausführung, einschließlich Einstiegen, die mit Fehlern oder Kontrollflussübergängen enden. Die zugehörigen `*Entries`-Eigenschaften zählen generierte Artefakte. Ein warmer Cache kann ohne Kompilierung ausführen; `GetJitCacheStats().CompileAttempts` bleibt für den beibehaltenen Cache-Kontext kumulativ. `ScalarNativeFastPathCalls` zählt native Host-Aufrufe; direkte Aufrufe und typisierte Schleifen-Kernel sind verschachtelte Ereignisse und dürfen daher nicht zu gewöhnlichen Einstiegen addiert werden. Ältere kompatible Laufzeiten geben Null für Zähler zurück, die sie nicht bereitstellen. Dies sind aggregierte Statistiken; optionale JIT-Diagnosen pro Funktion bleiben Teil der nativen Core-/C++-API.

`CostModelVmFallbacks` ist die Teilmenge von `Fallbacks`, die bewusst gewählt wurde, wenn ein gültiger kompilierter Pfad voraussichtlich teurer ist als die VM; es handelt sich weder um einen Kompilierungsfehler noch um eine Änderung der Skriptsemantik. `NativeTypedLoopExecutions` zählt Aufrufe nativer typisierter Schleifen-Kernel, einschließlich Aufrufen, die einen quellseitig sichtbaren Laufzeitfehler melden. Es ist kein Erfolgszähler. Prüfen Sie `session.GetJitBackendInfo().CapabilityFlags` getrennt auf `VeroScriptJitBackendCapabilities.NativeCode` und `VeroScriptJitBackendCapabilities.NativeTypedLoops`. Leiten Sie keine der beiden Fähigkeiten aus `HostPlatform` oder aus einem Zähler ungleich Null ab.

Die Backend-Fähigkeit `ControlledExecution` meldet die Unterstützung für kontrollierte JIT-Ausführung. `ControlledNativeExecutions` zählt kontrollierte native Einstiegsaufrufe und `AotExecutions` zählt AOT-Einstiegsaufrufe. Weder Unterstützung noch das Aktivieren per Richtlinie garantieren, dass ein bestimmter Einstieg nativ ausgeführt wird.

### Wiederverwendbarer Sitzungs-Code-Cache

Dieser Cache ist vom Bytecode-Cache getrennt. Wenn `VeroScriptRuntime.Capabilities` `SessionJitCache` enthält, verwenden Sie `SetJitCacheLimits`, `GetJitCacheLimits` und `GetJitCacheStats`, um kompilierten Code zu steuern, der über geeignete Sitzungsausführungen hinweg beibehalten wird. `VeroScriptJitPolicy.ReuseSessionCode` ist standardmäßig `true`. Null bei `MaxCompileAttempts` oder `MaxCachedEntries` bedeutet unbegrenzte Anzahlen, einschließlich im beibehaltenen Kontext; Byte-Obergrenzen für nativen Code und vollständige Nutzlasten gelten weiterhin. Die Wiederverwendung erfordert ein effektives Backend ungleich VM sowie eine stabile Revision für native Funktionsbindungen. Änderungen an Bindungen oder Callbacks invalidieren den Kontext. Kontrollierte Ausführung kann einen Kontext mit übereinstimmenden Steuerungsanforderungen wiederverwenden. Standardwerte sind 8 MiB nativer Code und 32 MiB gesamte beibehaltene Nutzlast; Null erlaubt keine Aufbewahrung der entsprechenden Ressource. Cache-Statistiken sind stabilisierte kumulative Werte für den aktuellen Cache-Kontext, keine Live- oder prozessweiten Speicherzähler. Änderungen an Richtlinie, Cache-Limits, Backend, Konfiguration, Modulgeneration, Bindungen oder Hot-Reload-/Beobachtbarkeitszustand invalidieren diesen Kontext; das Erreichen eines Ressourcenlimits fällt sicher zurück, ohne die Skriptsemantik zu ändern.

## Threading und Callbacks

Sitzungen sind an ihren Erstellungs-Thread gebunden. Skript-Callbacks können nebenläufig von VM-Worker-Threads eintreffen; synchronisieren Sie daher gemeinsamen verwalteten Zustand. Ausgabe-, Diagnose- und Mutations-Callbacks können keine Fehler über die ABI hinweg melden; ihre Ausnahmen werden abgefangen. Ausnahmen in Host-Funktionen, Interceptoren, generischen Factories und Serialisierern werden in Callback-Fehler umgewandelt.

## Unabhängige VM-Auswahl

<a id="vm-execution-domain"></a>

Das Standard-Interop-Produkt bindet die Bytecode-VM explizit ein. Die VM-Auswahl ist unabhängig von `ExecutionBackend` und der JIT-Auswahl. Verwenden Sie auf dem inaktiven Erstellungs-Thread `SetVmBackend(path)`, um eine passende Interpreter-Bibliotheksdatei oder ein Verzeichnis auszuwählen; `null` oder eine leere Zeichenkette hebt die Auswahl auf. Ein fehlgeschlagener Ersatz behält die vorherige Auswahl bei. `GetVmBackendInfo()` kopiert Identität, Version, Ziel, Bibliothekspfad, rohe VM-Fähigkeiten sowie den Auswahl-/Eingefroren-Zustand. Statische Auswahlen haben einen leeren Bibliothekspfad. VM-Fähigkeitsbits beschreiben Bytecode (1), Ausführungssteuerung (2), Debug (4), Hot Reload (8) und Bereinigung (16), unabhängig von Prozessfähigkeits-Flags.

Prüfen Sie `VeroScriptCapabilities.VmBackendSelection`; ältere Laufzeiten derselben ABI ohne diese Funktion werfen `NotSupportedException`, bevor die optionalen Exporte aufgerufen werden. Eine festgeschriebene Ausführung friert die Domäne ein, einschließlich JIT und Kompilierungserweiterungen. `Clear` und Reload tauen sie nicht wieder auf: Erstellen Sie eine neue Sitzung, um eine eingefrorene Auswahl zu ändern. Das Aufheben der Auswahl stellt die Produkt-VM nicht wieder her und kann die Ausführung ohne Interpreter zurücklassen. Verwaltete Metadatenschnappschüsse bleiben nach Ersatz oder Freigabe lesbar.

## Explizite JIT-Auswahl

Ausführungsrichtlinie und Backend-Auswahl sind getrennt. Ohne installierte Modulumgebung liefert die Laufzeit kein Standardmodul: `Mixed` verwendet ohne gewähltes Backend die VM; erzwungenes `Jit` schlägt vor der Ausführung fehl. Wählen Sie eine eigenständig installierte, kompatible Bibliotheksdatei oder ein Verzeichnis mit `VeroScriptSession.SetJitBackend(path)`, während die Sitzung auf ihrem Eigentümer-Thread inaktiv ist. `SetJitBackend(null)` / `SetJitBackend("")` deaktiviert die Auswahl. Ein fehlgeschlagener Ersatz behält das vorherige Backend bei. Verwenden Sie `GetJitBackend()` / `GetJitBackendInfo()` für die tatsächlich gewählte Identität und die nativen Fähigkeiten; `backend-services` allein ist der Core-Dienstvertrag. Kontrollierte Ausführung folgt der oben beschriebenen kontrollierten JIT-Richtlinie. Datei-/Verzeichnisermittlung und ABI-Regeln sind im JIT-Leitfaden beschrieben.

[JIT](../../../../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/User/de-DE/index.md)

```CSharp
using var session = new VeroScriptSession();
session.SetJitBackend("/absolute/path/to/Jit");
session.LoadSource("int main(){ return 0; }");
var result = session.Run();
```

<a id="jit-backend-capabilities"></a>

Fragen Sie `session.GetJitBackendInfo().CapabilityFlags` mit `VeroScriptJitBackendCapabilities` für das gewählte Backend ab. `Capabilities` bewahrt die rohe native Bitmaske, einschließlich unbekannter Bits. Der Schnappschuss besitzt seine Zeichenketten und überdauert Backend-Ersatz oder Sitzungsfreigabe. Ohne gewähltes Backend sind seine Flags `None`. Das laufzeitweite `VeroScriptRuntime.Capabilities` meldet Core-Dienste und nicht die nativen Funktionen des gewählten Backends.

<a id="diagnostic-translation"></a>

`VeroScriptRuntime.Translate(englishMessage)` übersetzt eine Diagnose anhand der aktuellen prozessweiten Sprache und Kataloge. Unbekannte Meldungen, einschließlich eingebetteter NUL-Zeichen, werden unverändert zurückgegeben; eine leere Eingabe gibt eine leere Zeichenkette zurück. Null-Eingaben und ungültiges UTF-16 werden abgelehnt. Die Bindung kopiert den modul-eigenen UTF-8-Puffer aus `vs_interop_locale_translate` in eine verwaltete Zeichenkette und gibt ihn im Erfolgs- wie im Fehlerfall mit `vs_interop_buffer_destroy` frei.

<a id="session-disposal"></a>

## Sitzungsfreigabe

Nachdem `VeroScriptSession.Dispose()` erfolgreich war, lehnt der verwaltete Wrapper jede weitere Verwendung ab. Ein bereits laufender nativer Aufruf oder Abbau kann bis zu seiner Rückkehr weiterhin Callbacks ausliefern. Halten Sie den von diesen Callbacks genutzten Anwendungszustand bis dahin verfügbar. Die Regeln für den Erstellungs-Thread und entliehene Werte gelten weiterhin.

## Freigabe beibehaltener Callables

<a id="callable-disposal"></a>

`VeroScriptCallable.Dispose()` macht den verwalteten Wrapper sofort ungültig. Wenn ein Aufruf aktiv ist, wird die native Zerstörung aufgeschoben, bis der letzte aktive Aufruf zurückkehrt. Die Freigabe wartet nicht auf die native Ausführung, sodass ein Callback darauf warten kann, dass ein anderer Thread diesen Wrapper freigibt. Aufrufe auf demselben Wrapper bleiben serialisiert. Diese Lebensdauerregel lockert weder die Prüfungen auf den Eigentümer-Thread noch die Pflicht, den Sitzungszugriff extern zu serialisieren.

## Annotationsdienste und Diagnoseschweregrad

`VeroScriptRuntime.CompileCapabilities` meldet Kompilierzeitdienste unabhängig von Ausführungs- und JIT-Fähigkeiten. `AnnotationProcessing` aktiviert `SetAnnotationProcessingService(nint)` mit einem opaken, gültigen Dienst-Handle einer nativen Erweiterung. Binden oder entfernen Sie den Dienst auf dem Erstellungs-Thread, solange die Sitzung inaktiv ist; `0` entfernt ihn. Die Sitzung kopiert die Konfiguration, sodass der Aufrufer sein Handle nach dem Anhängen freigeben kann. `ApplyConfiguration` behält den Dienst bei. Halten Sie Prozessorcode und Callback-Daten bis zu ihrer letzten Verwendung gültig. Ältere Laufzeiten derselben ABI melden `None` und lehnen diese Operation mit `NotSupportedException` ab.

`GetDiagnostics()` bewahrt `Severity`: `Error`, `Warning`, `Information` oder `Hint`. Eine Diagnoseanzahl ungleich Null bedeutet nicht zwangsläufig einen Kompilierungsfehler: Prozessorwarnungen, Informationen und Hinweise können mit `Success == true` einhergehen. Ältere Laufzeiten ohne Schweregradabfrage bleiben lesbar und melden `Error`.

## Host-Konsolen-Callbacks

`VeroScriptSessionOptions.ConsoleQuery` meldet `VeroScriptConsoleInfo`: Ausgabeterminal, Farb-/Cursor-/Löschunterstützung sowie sichtbare Spalten-/Zeilenanzahlen. Nicht-positive Abmessungen bedeuten unbekannt. Steuerungen erfordern sowohl eine Abfrage als auch `ConsoleControl`; das Weglassen eines von beiden lässt Steuerungen ununterstützt. `ConsoleControl` erhält `VeroScriptConsoleOperation` und zwei Ganzzahlen: ANSI-Vordergrund-/Hintergrundfarben `0..15` oder Standard `-1`; Zeilenlöschmodus danach/davor/alle `0/1/2`; nullbasierte Spalte/Zeile; Cursor-Sichtbarkeit `0/1` im ersten Argument. Ungenutzte Argumente sind Null.

`ConsoleWrite` erhält den exakten Text von `std::console::write`, einschließlich eingebetteter NUL-Zeichen, ohne angefügten Zeilenumbruch. Das Weglassen behält die gepufferte `Print`-Ausgabe bei. Geben Sie `true` erst nach erfolgreichem synchronem Abschluss zurück. Ausnahmen in der Abfrage melden keine Fähigkeiten; Ausnahmen in der Steuerung geben Fehlschlag zurück; `false` oder eine Ausnahme im Schreib-Callback lässt die Skriptausführung fehlschlagen.

Callbacks bleiben bis zur Zerstörung der Sitzung verankert, können nebenläufig auf VM-Workern laufen und müssen gemeinsamen Zustand synchronisieren. Die Laufzeit kann an der Ausführungsgrenze den Stil zurücksetzen und den Cursor anzeigen, einschließlich nach Fehlern oder Abbrüchen. Geben Sie die Sitzung nicht aus diesen Callbacks heraus frei und rufen Sie darin keine gewöhnlichen Sitzungsoperationen erneut auf. Terminaleingaben sind unabhängig von Ausgabefähigkeiten. Neue Callbacks erfordern eine passende native Laufzeit; ältere Laufzeiten derselben ABI bewahren die Zeilenausgabe, ignorieren jedoch die zusätzlichen Konsolen-Callbacks.

Skripte, die über das C#-SDK geladen werden, können primitive Aliase in ausführbarer Reflexion und Callable-Signaturen verwenden, einschließlich verschachtelter Wertcontainer und Referenzspeicher. Beispielsweise kann `array<long>` als `array<int64>` angefordert werden. Dies lockert weder Vorzeichenbehaftetheit, Ganzzahlbreite, Objektidentität noch Referenz-Konstanz. Quellcode- und serialisierte Paketausführung nutzen dieselben Core-Prüfungen.

Host-Protokoll-Callbacks (`Clone`, `Equals`, `Hash`, Unterklassen-Factories) bleiben verankert, bis ihr letzter nativ gestempelter Wert freigegeben wurde, einschließlich nach der Sitzungsfreigabe und auf einem anderen Thread. Callbacks dürfen nicht auf die freigegebene Sitzung zugreifen. Das Bereitstellen verwalteter Protokoll-Callbacks erfordert den optionalen nativen Export zur Callback-Aufbewahrung; ältere Laufzeiten derselben ABI werfen vor der Registrierung `NotSupportedException`. Schlägt die Aufbewahrung nach der Protokollregistrierung fehl, wird die Sitzung geschlossen, um ungültige Callback-Daten zu verhindern. Ein Rollback generischer Factories gibt übertragene oder verwaltete Wurzeln einmalig frei.

## Allgemeine Kompilierungsdienste und Modulumgebungen

`SetCompileProcessingService(nint)` hängt eine native SDK-Kompilierungspipeline an und erfordert `CompileCapabilities.GeneralProcessing`; `0` entfernt sie. Rufen Sie die Methode auf dem Erstellungs-Thread einer inaktiven Sitzung mit einem gültigen opaken Handle auf. Die Sitzung kopiert die Konfiguration, sodass der Aufrufer sein Handle danach freigeben kann. Gewöhnliches `ApplyConfiguration` behält den Dienst bei. Prozessorcode und Callback-Daten müssen ihre letzte Verwendung überdauern.

`ApplyConfiguration(configuration, moduleEnvironment)` wählt explizit einen unveränderlichen nativen SDK-Schnappschuss aus und erfordert `Capabilities.ModuleEnvironment`. `0` entfernt ihn; die einargumentige Überladung behält die Auswahl bei. Rufen Sie dies auf dem Erstellungs-Thread einer inaktiven Sitzung auf. Nach Erfolg behält die Sitzung den Schnappschuss bei und der Aufrufer kann sein Handle freigeben. Rufen Sie `Clear()` auf, bevor Sie Schnappschüsse wechseln. Umgebungseigene Kataloge verbieten lokale Registrierung und Katalogimporte; bereiten Sie stattdessen einen kombinierten nativen Schnappschuss vor. Widersprüchliche lokale Bindungen werden abgelehnt, bevor sich Konfigurations- oder Abbruchzustand ändern. Halten Sie native Provider-, Bindungs- und Prozessormodule bis zu ihrer letzten Verwendung geladen. Nicht unterstützte ältere Laufzeiten werfen `NotSupportedException`.

## Argumente für die Sitzungs-Backend-Auswahl

`VeroScriptSession.SetVmBackend` / `SetJitBackend`

Diese Sitzungs-Setter akzeptieren eine kompatible Datei bzw. ein Verzeichnis oder eine installierte Backend-ID, wenn die bereitgestellte Modulumgebung ihren Resolver anbietet. `auto` fordert Umgebungskandidaten an; für die VM kann dabei der beibehaltene Produkt-Fallback verwendet werden. `none` oder eine leere native Zeichenkette deaktiviert die Auswahl; `null` / `""` werden auf diese leere Anforderung abgebildet. Bei einer neuen Sitzung erlaubt das Weglassen einer Backend-Einstellung die Umgebungsauswahl; es unterscheidet sich vom expliziten Aufheben dieser Einstellung. Beim Neukonfigurieren einer bestehenden Sitzung behält das Weglassen der VM-Auswahl ihre Ausführungsdomäne bei. Eine fehlgeschlagene explizite Auswahl behält das vorherige Backend bei. Nehmen Sie die Einstellung auf dem inaktiven Erstellungs-Thread vor; VM-Änderungen müssen der Ausführung vorausgehen, da die Domäne nach `Clear`/Reload eingefroren bleibt. Die JIT-Auswahl bleibt unabhängig von der Ausführungsrichtlinie `Vm`/`Mixed`/`Jit`.

Einheitliche Regeln für automatische, explizite und deaktivierte Auswahl sind unter [Service-Backend-Auswahl](../../../../../../../VeroScript/Resources/Docs/User/de-DE/introduction.md#backend-selection) dokumentiert.

`VeroScriptRuntime.CompileCapabilities` verwendet `VeroScriptCompileCapabilities` getrennt von den Ausführungsfähigkeiten. Ältere Laufzeiten derselben ABI ohne diese Abfrage melden `VeroScriptCompileCapabilities.None`. `GetJitBackendInfo().CapabilityFlags` verwendet `VeroScriptJitBackendCapabilities`, einschließlich `DirectScalarCalls`; diese Flags beschreiben Backend-Unterstützung und belegen nicht, dass ein nativer Einstieg ausgeführt wurde. `VeroScriptDiagnostic.Severity` klassifiziert jede strukturierte Diagnose.

<!-- docs-navigation -->

---

[Benutzerdokumentation](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../en-US/session.md) · [de-DE](session.md) · [es-ES](../es-ES/session.md) · [fr-FR](../fr-FR/session.md) · [it-IT](../it-IT/session.md) · [ja-JP](../ja-JP/session.md) · [ko-KR](../ko-KR/session.md) · [pt-BR](../pt-BR/session.md) · [ru-RU](../ru-RU/session.md) · [zh-CN](../zh-CN/session.md) · [zh-TW](../zh-TW/session.md)
