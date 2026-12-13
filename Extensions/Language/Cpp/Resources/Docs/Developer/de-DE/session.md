# C++-Einbettung und Session

## Zustandslose Engine

`VeroScriptEngine` stellt `CheckSource`, `CheckFile`, `RunSource` und `RunFile` für Aufrufer bereit, die keinen persistenten Zustand benötigen. Dateioperationen können das Bytecode-Cache-Verzeichnis nutzen. Quellcode-Labels, Eingabestreams, Ausgabestreams, Fehlerstreams, die Richtlinie für zirkuläre Importe sowie die Richtlinie für projektweiten Zugriff sind explizite Parameter. Das Ergebnis enthält Erfolgs-/Fehlerinformationen und strukturierte Diagnosen; eine in einen Stream geschriebene Fehlerzeile ersetzt nicht das Ergebnisobjekt.

## Zustandsbehaftete Session

`VeroScriptSession` besitzt das geladene Modul, Host-Registrierungen, Eingabe-/Ausgabebrücken, Laufzeitkonfiguration und optionalen Hot-Reload-Zustand. Der normale Ablauf ist:

1. Eine Session mit einem `IEngineHost` konstruieren.
2. Konfiguration anwenden und native Funktionen oder Host-Typen registrieren.
3. Quellcode, eine Datei oder ein validiertes Paket laden oder ein Modul kompilieren und committen.
4. Ausführen, eine Funktion/Methode aufrufen, Werte prüfen oder Metadaten aufzählen.
5. Nur dann zurücksetzen oder neu laden, wenn die Zustandsvorbedingungen der Operation dies zulassen.

Konfiguration, Laden, Kompilieren, Committen, Neuladen, Zurücksetzen und Bindungsänderungen werden abgelehnt, solange ein Lauf aktiv ist. `LoadFile` speichert den dateibasierten Reload-Pfad; `LoadSource` legt keinen solchen Pfad an. Reload-Operationen validieren den Ersatz und den Pakettyp, bevor sie ihn committen.

## Auswertung und Werte

`Run(ERunMode::Eval)` führt die Modulinitialisierung aus, ohne `main` aufzurufen. Aufrufübergreifende globale Variablen bleiben nur mit `SetHotReloadEnabled(true)` erhalten. Funktions- und Methodenaufrufe können `FValue` zurückgeben, Objekte konstruieren, auf Felder/globale Variablen zugreifen und Callables aufbewahren. Ein vorgehaltenes Callable wird explizit freigegeben und kann so konfiguriert werden, dass es nur auf dem Besitzer-Thread aufgerufen werden darf. Externe Serialisierer arbeiten mit dem registrierten Laufzeittyp und der codierten Version; Serialisierung, Deserialisierung und Referenzaufzählung sind getrennte Operationen.

## Host-Bindungen und Metadaten

Die Registrierung umfasst native Funktionen, Host-Typen, generische Host-Typ-Templates, Member, Operatoren, Clone-Callbacks, vererbbare Typen, Scoped Enums und Subclass-Factories. Registrierungsfehler werden über stabile Diagnose-IDs gemeldet. Reflection zählt geladene Typen, Felder, Methoden, Funktionen, globale Variablen, Enums und Schnittstellen auf und ist ein schreibgeschützter Metadatenzugriff.

## JIT und Zurücksetzen

<a id="session-jit-cache"></a>

Die Wiederverwendung erfordert eine ausgewählte Factory, eine effektive Richtlinie ungleich VM sowie `FJitPolicy::bReuseSessionCode`. Berechtigte Aufrufe von `Run`, `CallFunction`, `CallMethod` und vorgehaltenen Callables teilen sich einen Generations-Cache und ein Kompilierungskontingent. Ein Wert von Null für `MaxCompileAttempts` oder `MaxCachedEntries` bedeutet unbegrenzt, nicht deaktiviert. Persistente Sessions und stabile Callbacks können Code wiederverwenden; native Kataloge müssen über `IHostBindingCatalog::GetRevision()` eine Laufzeitrevision veröffentlichen. Gesteuerte native Ausführung kann Code wiederverwenden, wenn das Backend alle erforderlichen Steuerungsfähigkeiten bereitstellt; die Session bewahrt diesen Fähigkeitskontext über VMs hinweg. Änderungen an Konfiguration, Richtlinie, Backend, Modul oder Bindungen invalidieren vorgehaltenen Code; ein fehlgeschlagener Reload behält das vorherige Programm bei. Die Standardwerte betragen 8 MiB ausführbaren Code und 32 MiB vorgehaltene Nutzdaten. `GetJitCacheStats` meldet die abgeschlossene Generationsabrechnung; `GetLastJitStats` beschreibt den letzten Aufruf, nicht den prozessweiten Speicherverbrauch.

## Ausführungssteuerung

`SetExecutionLimits` akzeptiert Instruktions- und Echtzeitlimits; Null bedeutet für das jeweilige Feld unbegrenzt. `SetExecutionControl` installiert ein gemeinsames, threadsicheres Abbruchobjekt, und `RequestCancel` darf aufgerufen werden, während `Run` aktiv ist. Der Abbruch ist kooperativ und beendet niemals gewaltsam einen nativen Callback und macht unsynchronisierten Host-Zustand nicht sicher.

`SetCapabilities` steuert Nebeneffekte der Standardbibliothek wie Datei-, Umgebungs-, Konsolen- und Task-Operationen. Der Kern setzt diese Berechtigungen sowohl auf interpretierten als auch auf unterstützten nativen Pfaden durch. Setzen Sie `bAllowProcessDirectoryChange` auf `false`, um `chdir` auch bei erlaubten Umgebungsschreibvorgängen zu verbieten; `chdir` erfordert beide Berechtigungen. `SetExecutionBackend` wählt `Vm`, `Mixed` oder `Jit`. Gesteuertes `Mixed` verwendet standardmäßig die VM; `SetJitPolicy` mit `FJitPolicy::bEnableControlledMixed=true` aktiviert die dynamische native Ausführung. Explizites `Jit` und statisches Core AOT, das in `Mixed` ausgewählt wird, sind von diesem Schalter unabhängig. Fehlende Steuerungsfähigkeiten wählen vor dem Einstieg die VM; Debugging, vorgehaltene Initialisierungsbereiche und begrenzte Bereinigung nutzen die VM.

## Aufrufe, Interzeption und Persistenz

Die öffentliche Aufrufoberfläche umfasst `HasFreeFunction`, `HasInstanceMethod`, `CallFunction`, `CallMethod`, `CallMethodBypassingInterceptor`, `ConstructObject`, `RetainCallable`, `InvokeCallable`, Feld-/Globalzugriffe, `ApplyClassDefaults` und Reflection-Aufzählung. Die Umgehungsmethode überspringt nur den ausgewählten Einstiegs-Interzeptor. Ein Methodenrumpf kann weiterhin verschachtelte Aufrufe durchführen, die regulär abgefangen werden. Besitz vorgehaltener Callables, Besitzer-Thread-Modus, schwache `this`-Erfassung und Invalidierung bei Modulgenerationen bleiben explizite Lebensdauerregeln.

`RegisterExternalSerializer`, `SerializeObject`, `DeserializeObject` und `EnumerateObjectReferences` verwenden die Serialisierungs- und Entleihreferenz-Verträge von Interop. `Reload`, `ReloadCompiledModule` und `ReloadPackage` bereiten Ersetzungen transaktional vor und validieren sie; eine fehlgeschlagene Initialisierung behält das letzte funktionierende Modul bei und meldet eine strukturierte Diagnose.

## Kontingente für vorgehaltene Bytes

Ein Wert von Null für `MaxNativeBytes` oder `MaxRetainedPayloadBytes` erlaubt keine vorgehaltenen Bytes in der jeweiligen Kategorie; diese Byte-Grenzwerte unterscheiden sich von den unbegrenzten Null-Richtlinienbudgets.

## Abbruch und Auslieferung an den Host

<a id="session-control-and-streams"></a>

`RequestCancel()` erstellt atomar einen Snapshot der konfigurierten Steuerung, auch während der Besitzer sie an einem Leerlaufpunkt ersetzt. Null ist eine No-Op; ein Abbruch wird nicht auf eine andere Steuerung übertragen. `GetExecutionControl()` ist eine entliehene Referenz des Besitzer-Threads. Warten Sie Abbruchaufrufe und Ausführungen vor der Zerstörung der Session ab. Host-Zeilenansichten sind nur während des Callbacks entliehen. Eine Ausnahme werfende Senke setzt den Stream-Fehlerstatus, ohne das versuchte Ereignis bei Wiederverwendung oder Zerstörung erneut abzuspielen. `ResetForReuse` stellt den Stream-Zustand wieder her; die Zerstörung unterdrückt Callback-Ausnahmen.

Sessions, die dasselbe `FExecutionControl`-Token teilen, teilen auch dessen Abbruchzustand. Warten Sie den Abschluss früherer Abbruchaufrufe ab, bevor Sie `Reset()` aufrufen und das Token wiederverwenden, damit eine alte Anforderung nicht die nächste Ausführung abbricht, die dieses Token wiederverwendet.

## Implementierungszuständigkeit

<a id="session-debug-implementation"></a>

`VeroScriptSessionDebug.h` definiert die Session-Debug-Brücke und entliehene Ansichten; ihre Implementierung liegt derzeit in `VeroScriptSession.cpp`. `VeroScriptLiveDebugDomain.h` definiert den hosteigenen Live-Domain-Vertrag, der von `VeroScriptDapAdapter.cpp` genutzt wird. Die zugehörigen `.cpp`-Einstiegsdateien enthalten derzeit nur Header-Includes. Leiten Sie die Implementierungszuständigkeit nicht aus deren Dateinamen ab. Bewahren Sie die oben genannten Verträge zu Steuerungsthread und Lebensdauer.

## Optionale JIT-Diagnosen

`FJitPolicy::Diagnostics.MaxFunctions` ist standardmäßig Null und deaktiviert damit die Erfassung pro Funktion. Um sie zu aktivieren, aktualisieren Sie eine Kopie der bestehenden Richtlinie mit den Eintrags-/Tiefengrenzen und optional `bMeasureTime` und rufen Sie anschließend `SetJitPolicy` auf.

`GetLastJitDiagnostics()` gibt einen besitzenden Snapshot der letzten Ausführung zurück, der nach Zerstörung der temporären VM erhalten bleibt. Kopieren Sie ihn, um ihn über spätere Aufrufe hinweg zu behalten. `Run`, Debug-Ausführung, Funktions-/Methodenaufrufe, Konstruktion und Aufrufe vorgehaltener Callables erfassen denselben Snapshot. Die nächste Ausführung mit deaktivierter Erfassung oder `Clear()` löscht ihn. Prüfen Sie `DroppedRecords`, wenn die Grenze erreicht wurde. Zeitfelder bleiben Null, wenn Zeitmessung deaktiviert ist.

`GetLastJitStats()` meldet tatsächliche ausführbare Eintritte über `NativeLeafExecutions`, `NativeCfgExecutions`, `BridgeExecutions`, `LinearExecutions` und `VmTrampolineExecutions`. Kompilierungszählungen sind keine Ausführungszählungen. Zählungen für Skalar-/Direktaufrufe und typisierte Schleifen können verschachtelte Ereignisse innerhalb eines Funktionsaufrufs sein; addieren Sie sie nicht zu Funktionseintritts-Zählungen. Inklusive Diagnosezeiten dürfen ebenfalls nicht über Funktionen hinweg summiert werden.

## Besitzverhältnisse bei vorbereitetem Reload

<a id="prepared-reload-ownership"></a>

`PrepareReloadApplication` hält die Wurzeln der vorherigen Generation angehalten, während der Kandidat initialisiert wird. `FPreparedReloadView` gewährt dem Validator auf dem Besitzer-Thread Zugriff auf das Kandidatenmodul und dessen globale Variablen. Temporäre Prototypen werten geerbte Standardwerte über die Kandidatentransaktion aus, wobei Debugger-Callbacks unterdrückt und die Aufbewahrung nativer Wurzeln deaktiviert sind. Geben Sie die temporären Werte gegen die aktiven Wurzeln frei, bevor der Reload abgeschlossen wird. Ein Rollback reaktiviert die überlebenden alten Wurzeln. Ein Commit invalidiert die Wurzeln der alten Generation und schließt die migrierbaren Wurzeln ab. Halten Sie den Wiedereintrittsschutz während des gesamten Validators und seiner Besucher aktiv.

Validieren Sie die Ausmusterungsauswahl, bevor alte Wurzeln am Ersetzungs-Safe-Point entleert werden. Halten Sie die ausgewählten Handles bis zum Abschluss gepinnt und schließen Sie sie als Migrationswurzeln aus, während Werte, die über überlebende Besitzer erreichbar sind, erhalten bleiben. Beim Commit gelangen die ausgemusterten Werte in das Bereinigungsjournal der alten Generation. Der Test `RetireMigratableRoots` deckt frühe Ablehnung, Wiederherstellung nach fehlgeschlagener Initialisierung, committete Invalidierung sowie einen unabhängig vorgehaltenen Alias ab.

`VeroScriptPreparedInspectionTests` in der Application-Suite prüft Validierung, entliehene Werte, verschachtelte Lesevorgänge, Rollback und Commit in der VM. Die Variante `.Jit` deckt zusätzlich Mixed und JIT ab, wenn das AsmJit-Backend-Target vorhanden ist.

<!-- docs-navigation -->

---

[Entwicklerdokumentation](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/de-DE/index.md)

Sprache: [en-US](../en-US/session.md) · [de-DE](session.md) · [es-ES](../es-ES/session.md) · [fr-FR](../fr-FR/session.md) · [it-IT](../it-IT/session.md) · [ja-JP](../ja-JP/session.md) · [ko-KR](../ko-KR/session.md) · [pt-BR](../pt-BR/session.md) · [ru-RU](../ru-RU/session.md) · [zh-CN](../zh-CN/session.md) · [zh-TW](../zh-TW/session.md)
