# Kern-JIT-Dienste und Nebenläufigkeit

[Austauschbare VM-Backends](vm-backends.md)

<a id="native-abi-version"></a>

`VEROSCRIPT_VERSION_CODE` kodiert die Produktversion (`VEROSCRIPT_VERSION`) als Major:8/Minor:8/Patch:16 Bit. Der JIT-Modul-Handshake und die `CoreVersion`-Felder von JIT/AOT verwenden denselben Wert; der C-AOT-Deskriptor nennt ihn `core_version`. Es gibt keinen separaten JIT-Vertrags- oder API-Versionszähler. Binärkompatibilität erfordert weiterhin Prüfungen auf Fingerabdrücke öffentlicher Header, Deskriptorlayouts, Toolchain und Plattform; AOT prüft zusätzlich die Core-Implementierungsidentität. Bauen Sie statische C++-Konsumenten und Backend-Binärdateien mit passenden Headern und Bibliotheken neu. Paket-Release-Versionen bleiben unabhängige Metadaten.

## Eigentümerschaft und Auswahl

Siehe [Austauschbare VM-Backends](vm-backends.md#vm-provider-assembly).

[Das optionale AsmJit-Modul](../../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/Developer/de-DE/index.md) besitzt IR, Lowering, native Ausgabe, portable Linear-Ausführung, ABI-Adapter, direkte Ziele und Ausführungs-Scratch. Seine privaten Header und Architekturmakros sind nicht Teil des Core-SDKs. Core meldet `backend-services`; fragen Sie die Beschreibung der gewählten Factory ab, um tatsächliche Ziel- und native Fähigkeiten zu ermitteln.

## Kompilierung und Aufruf

`EJitCompilationResult` unterscheidet `Ready`, `Unsupported`, `Deferred` und `Failed`. Nicht unterstützter Code und unveränderte Ressourcen-Zurückstellungen können die VM verwenden; ein Kompilierungsfehler ist ein Fehler. Die Veröffentlichung folgt Eigentums-, Dienst- und Ressourcenvalidierung. Die Programmidentität umfasst Modul- und Native-Binding-Generationen.

`EJitInvocationResult` unterscheidet `NotEntered`, `Returned`, `ControlTransfer` und `Failed`. Nur `NotEntered` erlaubt ein erneutes Abspielen im Interpreter. Nach dem Eintritt breiten sich Fehler, `throw`, Exit und Abbruch aus, ohne Seiteneffekte zu wiederholen. Rückgabewerte werden von Core geprüft. Ausführbare Objekte behalten ihren Code und ihren Moduleigentümer; Aufrufkontexte, Frame-Tokens und Datenansichten sind entliehen. Nach einem verschachtelten Aufruf oder Host-Wiedereintritt muss entliehener Objekt-/Containerspeicher neu beschafft werden.

Die öffentlichen Dienst-Header sind `VeroScriptJitRuntimeServices.h`, `VeroScriptJitFrameServices.h`, `VeroScriptJitValueServices.h`, `VeroScriptJitCallServices.h` und `VeroScriptJitScalarServices.h`. Sie bewahren die Interpreter-Semantik für Kopieren, Referenzen, `const`-Felder, Methoden-Dispatch, Mutationsbenachrichtigungen, Fehler und logische Aufruftiefe.

Ein über `SetJitProgramOwner` bereitgestellter Eigentümer hält eine unveränderliche Modulgeneration am Leben: Ändern Sie deren Inhalt niemals über einen anderen veränderlichen Alias. Ersetzen Sie Module an einer Inaktivitätsgrenze. Reine `VeroScriptVm`-Ausführung erhöht die konfigurierte Programmgeneration oder den Eigentümer nicht automatisch. Überleben Werte einen Programmwechsel, muss der Host diese Identität aktualisieren und das definierende Modul für Bereinigung oder unterstützte Migration am Leben halten. Session-Austausch und Reload verwalten diese Identität.

## Richtlinie, Statistiken und Session-Wiederverwendung

`FJitPolicy` steuert Hotness, Kompilierungsversuche, zwischengespeicherte Entscheidungen und vorzeitige Kompilierung. Richtlinienbudgets von null bedeuten unbegrenzte Kapazität. `Vm` umgeht das Backend; `Mixed` wartet auf Hotness; `Jit` bevorzugt Kompilierung gemäß Richtlinie. Ausführungssteuerung und Backend-Fähigkeiten wählen einen validierten kontrollierten JIT-Pfad oder die VM. Debugging und nicht unterstützte Pfade verbleiben auf der VM.

`bReuseSessionCode` ist standardmäßig `true`. Berechtigte Aufrufe von `Run`, `CallFunction`, `CallMethod` und zurückbehaltenen aufrufbaren Objekten leihen denselben Generations-Cache und dasselbe kumulative Kompilierkontingent, einschließlich unbegrenzter Richtlinienbudgets. Wiederverwendung erfordert eine injizierte Factory und einen Nicht-VM-Modus; persistente Ausführung und stabile Callbacks dürfen Code wiederverwenden. Native Kataloge veröffentlichen Laufzeitrevisionen über `IHostBindingCatalog::GetRevision()`. Richtlinien-/Konfigurationsänderungen, `Reload` und `Clear` invalidieren den zurückbehaltenen Zustand. Ein fehlgeschlagenes Reload bewahrt das vorherige Programm.

`FSessionJitCacheLimits` nutzt standardmäßig 8 MiB ausführbaren Speicher und 32 MiB gehaltene Payload; null erlaubt keine Aufbewahrung für diese Kategorie. Scratch ist in der gehaltenen Payload enthalten. Eine Ressourcenablehnung fällt zurück, ohne verbrauchtes Kompilierkontingent erneut zu berechnen. `FSessionJitCacheStats` meldet die abgerechnete Generationsbuchhaltung. `FJitStats` ist der Snapshot der letzten Ausführung; backendspezifische Pfadzähler beschreiben die tatsächliche Ausführung. `NativeTypedLoopExecutions`, `DirectNativeCalls` und `CostModelVmFallbacks` bleiben getrennt. Ein Kostenmodell-Fallback ist kein Ausführungsfehler.

## Nebenläufigkeit

Core besitzt Task-Erzeugung, Joins, Timeouts, kooperativen Abbruch, Kanäle, Mutexe, Semaphore und synchronisierte Werte. Blockierte Kanäle beobachten Schließung. Worker teilen unveränderliche Factories und das besessene Programm, während Instanzen, Statistiken, Scratch und Fehler lokal bleiben. Der Abschluss eines Tasks gibt Sprachwurzeln frei.

## Validierung

Änderungen erfordern Vertrags-, Backend-Differenzial-, Lebensdauer-, Debug- und Nebenläufigkeitsregressionen. Bauen Sie das Modul aktiviert, deaktiviert und aktiviert ohne native Ausgabe. Ein separater Quellbaum ohne das Modul muss Core und C++-Konsumenten bauen können. Bewahren Sie bestehende Performance-Gates und testen Sie explizite SDK-Injektion.

<a id="construction-dispatch"></a>

Während Konstruktion oder Zerstörung müssen virtuelle Ziele über die aktuelle Lebensdauerphase von Core aufgelöst werden. `bConstructionIncomplete` und `bDestroying` erfordern diese Prüfung; `GetTypeName` und `RuntimeTypeIndex` beschreiben weiterhin das tatsächliche Objekt und das Feldlayout. Eine Optimierung muss vor Seiteneffekten ablehnen, wenn sie den Phasen-Dispatch nicht bewahren kann, und darf keinen gewöhnlichen virtuellen Cache für den tatsächlichen Typ wiederverwenden. Explizit gebundene nicht-virtuelle Aufrufe und von Core ausgewählte native Konstruktoreinstiege behalten ihre bestehenden Pfade.

## Ausführungsdiagnosen

`PlanReason` / `PlannedKind` beschreiben den aktuellen zwischengespeicherten Plan zum Zeitpunkt der Snapshot-Abfrage. `Fallbacks` bewahrt historische Ablehnungsereignisse aus dieser Ausführung, einschließlich Aufwärmentscheidungen vor erfolgreicher Kompilierung.

Detaillierte Erfassung nutzt den instrumentierten Dispatch der offiziellen VM, was Instruktionsfusion reduzieren und zusätzliche Core-Aufrufgrenzen freilegen kann. Ihre Zeitmessungen und Grenzzähler sind keine Messung des deaktivierten Pfads. Aggregierte Zähler für tatsächliche Eintritte bleiben ohne detaillierte Erfassung verfügbar.

`NativeLeafEntries` / `NativeCfgEntries` zählen kompilierte Artefakte. `NativeLeafExecutions` / `NativeCfgExecutions` zählen tatsächliche ausführbare Eintritte, einschließlich solcher, die mit Fehlern enden. Kontrollierte Eintritte, typisierte Schleifen und verschachtelte direkte Aufrufe behalten ihre eigenen Zähler. `ScalarNativeFastPathCalls` zählt ausschließlich den skalaren nativen Host-Fast-Path. Linear-, Bridge- und VM-Trampolin-Eintritte besitzen eigene Zähler. Diese Ereignisse überlappen sich und dürfen nicht als unabhängige Skriptaufrufe summiert werden.

Konfigurieren Sie `FJitPolicy::Diagnostics` vor der Ausführung: Setzen Sie `MaxFunctions` (zum Beispiel 128), `MaxDepth` (256) und optional `bMeasureTime`. Fragen Sie nach der Ausführung `VeroScriptVm::GetJitDiagnostics()` oder `VeroScriptSession::GetLastJitDiagnostics()` ab. Datensätze enthalten generationsbezogene Funktionsidentität, Modul, tatsächliche Eintrittsarten, Ergebnisse, Fallback-Histogramme und optionale inklusive/eigene Nanosekunden. Nur Core-Aufrufgrenzen werden aufgezeichnet; geinlinete Operationen und direkte native Rekursion ohne Core-Eintritt haben keine separaten Datensätze. Inklusive Zeiten überlappen sich; die Eigenzeit zieht ausschließlich aufgezeichnete Kinder ab. Die äußerste Ausführung setzt den Snapshot zurück; Wiedereintritt und Bereinigung gehören zu dieser Ausführung. `ResetJitStats()` leert ihn ebenfalls.

Setzen Sie `MaxSites` zusammen mit `MaxFunctions`, um begrenzte Datensätze für Schleifen- und Direktaufrufstellen zu erfassen. `BytecodeOffset` identifiziert eine Stelle im ausgeführten JIT-Plan. Inlining kann Offsets relativ zum ursprünglichen Funktions-Bytecode verschieben. Verwenden Sie Quelldiagnosen für Quellpositionen.

Die Voreinstellung `MaxFunctions=0` nimmt keine Datensatzallokationen, Uhrabfragen oder Protokollierung vor. Die Erfassung ist auf 4096 Funktionen, Tiefe 32768 und 4096 Bytes pro Name/Grund begrenzt. `DroppedRecords` kennzeichnet unvollständige Abdeckung. Deaktivieren Sie die Zeitmessung für reine Zählererfassung. Führen Sie Benchmarks mit deaktivierten Diagnosen durch und lassen Sie einen separaten Diagnoselauf laufen.

`GetFunctionReason()` / `GetFunctionFallbackReason()` legen Kompilierungsentscheidungen und die letzte Laufzeit-Ablehnung offen, einschließlich erfolgreicher VM-Pläne. Zwingende Ausnahme-, Referenz- und Eigentumsbeschränkungen sind von Kostenmodell-Auswahl getrennt; unbekannte Laufzeitbeschränkungen verwenden `RuntimeGuard`. `CostModelVmFallbacks` schließt zwingende `finally`/Ref-Fallbacks aus. Sinnvoller VM-Fallback bleibt Teil der normalen Ausführungsrichtlinie.

`finally` behält Core-Unwinding und begrenzte Bereinigung bei. Getter-Reihenfolge/-Anzahl und expliziter Bindungszustand bleiben unverändert. Ein begrenzter skalarer Ausdruck darf eine einfache schreibbare Referenz-Capture ohne Callbacks oder Steuerung aktualisieren; aliased/mehrfache Captures, schreibgeschützte Wrapper, Mutationsursprünge und fehlgeschlagene Prüfungen behalten die kanonische Ausführung. Wiederverwendete Frame-Lookup-Caches sind durch Funktion, Modul und Generation geschützt.

Aggregierte Zähler werden über bestehende C-Interop-, C++-, C#- und Python-APIs abgebildet. Detaillierte Snapshots sind in Core/C++ verfügbar. Bauen Sie passende Core-, VM-, JIT-, Interop- und native Konsumenten nach diesen Änderungen an öffentlichen Layouts/Diensten neu.

<!-- docs-navigation -->

---

[Entwicklerdokumentation](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/de-DE/index.md)

Sprache: [en-US](../en-US/jit-and-concurrency.md) · [de-DE](jit-and-concurrency.md) · [es-ES](../es-ES/jit-and-concurrency.md) · [fr-FR](../fr-FR/jit-and-concurrency.md) · [it-IT](../it-IT/jit-and-concurrency.md) · [ja-JP](../ja-JP/jit-and-concurrency.md) · [ko-KR](../ko-KR/jit-and-concurrency.md) · [pt-BR](../pt-BR/jit-and-concurrency.md) · [ru-RU](../ru-RU/jit-and-concurrency.md) · [zh-CN](../zh-CN/jit-and-concurrency.md) · [zh-TW](../zh-TW/jit-and-concurrency.md)
