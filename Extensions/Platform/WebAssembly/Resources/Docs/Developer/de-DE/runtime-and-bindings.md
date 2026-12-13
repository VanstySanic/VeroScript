# WebAssembly-Laufzeit und -Bindungen

## Laufzeit-Factories

`createVeroScriptRuntime()` ist die Asyncify-fähige Factory für interaktive
Eingabe. `createFastVeroScriptRuntime()` verzichtet auf eine programmweite Asyncify-Stack-Instrumentierung
und ist der bevorzugte Pfad, wenn alle Eingaben vor dem Lauf vorliegen.
Beide Factories bieten denselben Sprach- und Ergebnisvertrag, soweit die
Fähigkeits-Flags dies zulassen.

`runSource` ist nach der Modulerstellung synchron. `runSourceInteractive` hält den
VM-/Skriptzustand angehalten, während ein Eingabe-Provider auf eine logische Zeile wartet.
Pro Wasm-Modul darf nur eine interaktive Ausführung aktiv sein. Eine Ausnahme im Provider
weist das Promise zurück, nachdem die Laufzeit ihren Eingabewartezustand sicher verlassen hat.

Siehe [WebAssembly/WASM-SDK](../../User/de-DE/index.md#runtime-factory-configuration).

## Eingaben und Ergebnisse

Ausführungen akzeptieren einen Dateibezeichner, optionale virtuelle Dateien, Standardeingabe,
Skriptargumente sowie ein gewähltes `vm`-, `mixed`- oder `jit`-Backend. `void main(string[] args)`
und `int main(string[] args)` werden unterstützt. Ein ganzzahliges Ergebnis ungleich Null gilt
weiterhin als erfolgreicher Lauf und wird als `exitCode` zurückgegeben. Eingebettete NUL-Eingaben
werden abgelehnt.

Die Browser-Basislinie kündigt keine Worker-Threads auf Skriptebene an. Ein
unbegrenztes Programm wird gestoppt, indem sein besitzender Web Worker beendet wird. Unabhängige
Programme sollten unabhängige Laufzeitmodule oder Worker verwenden.

Siehe [WebAssembly-ABI, Artefakte und Release-Vertrag — Programm- und Eingabefähigkeiten](release-contract.md#web-execution-policy).

Ausführbare Feld- und Methodenreflektion läuft in den Backends `vm` und `mixed`.
Das Starten aufrufbarer Tasks ist – wie klassisches Task-Spawning – in den
veröffentlichten Nicht-pthread-Browser-Modulen nicht verfügbar. Die Helfer `is_file`, `is_directory`
und `remove_dir` greifen ausschließlich auf das virtuelle Dateisystem des Moduls einschließlich
eingebetteter Standardbibliotheksdateien zu; sie können nicht auf lokale Dateien eines Besuchers zugreifen.

## Kompilierte Programme

`compileSource` akzeptiert den Quelldateibezeichner sowie virtuelle Dateien im Arbeitsspeicher und
gibt ein Ergebnis sowie ein optionales besessenes `VeroScriptProgram` zurück. Das Programm-Handle
kann wiederholt mit neuen Eingaben, Argumenten und neuer Backend-Auswahl ausgeführt werden, ohne
den Quellgraphen erneut zu parsen. Jeder Lauf startet mit frischem Ausführungszustand; Kompilierungsdiagnosen
verbleiben im Kompilierungsergebnis.

`VeroScriptProgram.dispose()` gibt das native Handle frei und ist an der SDK-Grenze idempotent.
Die Laufzeit verfolgt aktive Programme und gibt sie bei der Freigabe der Laufzeit frei.
Interaktive kompilierte Ausführung erfordert das Asyncify-Artefakt, einen `readLine`-Provider
und darf keine weitere aktive interaktive Ausführung auf demselben WebAssembly-Modul haben.

## Vollständige Schnittstelle für Quellcode und kompilierte Programme

Das TypeScript-SDK bildet `runSource` auf `vero_web_run_source_with_context` ab,
einschließlich Skriptargumenten, ausgewähltem Backend und gepaarten virtuellen Dateien im Speicher.
`compileSource` wird auf `vero_web_compile_source_with_context` abgebildet; ein erfolgreiches
Ergebnis besitzt ein `VeroScriptProgram`. `VeroScriptProgram.run` verwendet
`vero_web_run_program`, und `runInteractive` verwendet das nur mit Asyncify verfügbare
`vero_web_run_program_interactive`. Ein Programmlauf erhält einen frischen VM-Zustand und
kann eigene Eingaben, Argumente und ein eigenes Backend wählen.

Die native C++-Schnittstelle bietet die entsprechenden Operationen `FRuntime::RunSource`,
`RunSourceWithInputStream` und `CheckSource` sowie `SetLanguage` und
`GetAvailableLanguages`. Die C-ABI stellt zusätzlich Einstiegspunkte für Argumente, Optionen,
Kontext, Kompilierung, Programme, interaktive Ausführung und Kontextprüfung bereit. C-ABI-Arrays
und -Zeichenfolgen werden für die Dauer ihres Aufrufs ausgeliehen; zurückgegebenes JSON
und Ergebniszeiger folgen den Lebensdauerregeln der Laufzeit.
`VeroScriptResult` hält Backend, Ausgabe, Fehlerausgabe, Diagnosen, Zeitmessungen,
Programm-Handle und JIT-Statistiken pro Lauf als getrennte Felder bereit.

## Ergebnis- und JIT-Feldzuordnung

`VeroScriptResult.jit` ist `null` bei Prüfungen, Kompilierungen, API-Fehlern oder einem Quellcode-Lauf, dessen Laden fehlschlägt. Ein geladener Lauf liefert Zähler pro Lauf auch dann, wenn die Ausführung vor der Skriptinitialisierung abgelehnt wird – etwa bei einer expliziten `jit`-Anforderung ohne Backend. In den veröffentlichten Modulen sind alle Zähler Null. `directNativeCalls` und `compileAttempts` sind Statistiken, keine Sprach- oder ABI-Versionswerte.

## Verwalteter Speicher

Siehe [WebAssembly/WASM-SDK — Verwalteter Speicher](../../User/de-DE/index.md#managed-memory-contract).

## Fehlerbereinigung und Schnappschüsse

Ein Allokationsfehler der Eingabebrücke sowie ein Wasm32-Größenüberlauf setzen den nativen Stack fort und liefern ein fehlgeschlagenes API-Ergebnis, sodass das Modul für nachfolgende Läufe nutzbar bleibt. Fehlerinjektion deckt sowohl Quellcode- als auch kompilierte Ausführung mit `vm` und `mixed` ab, einschließlich Wiederherstellung nach jedem Fehler. Normales EOF behält sein bestehendes Verhalten bei.

Die Fehlerbereinigung bewahrt die Eigentümerschaft: Die interaktive Eingabeallokation wird auch dann freigegeben, wenn das Kopieren der Zeile eine Ausnahme wirft, und ein kompiliertes Programm wird entfernt, wenn sein Ergebnis-JSON nicht erzeugt werden kann, bevor sein Handle den Aufrufer erreicht. Schreibgeschützte Leases erzeugen einen besessenen Schnappschuss; `toArray` liefert diesen Schnappschuss ohne eine zweite vollständige Kopie zurück. Regressionstests prüfen die unabhängige Lebensdauer von Schnappschüssen sowie frische globale Variablen für verwalteten Speicher nach einem fehlgeschlagenen kompilierten Lauf.

## Core-Kompatibilität und Diagnosen

Siehe [WebAssembly/WASM-SDK — Core-Kompatibilität und Diagnosen](../../User/de-DE/index.md#compiler-diagnostics).

## Interaktive Eigentümerschaft

Interaktive Aufrufe prüfen das Modul nach dem Lesen der Optionen erneut. Wiedereintretende oder bereits freigegebene Anfragen werden abgelehnt, bevor die Eigentümerschaft am Eingabe-Provider übernommen wird, sodass ein aktiver Lauf und seine verbleibende Eingabe erhalten bleiben.

Zeiger-Tabellen für Zeichenfolgen werden anhand der tatsächlichen gemarshallten Elementanzahl alloziiert, sodass benutzerdefinierte oder sich verändernde Array-Iterationen nicht über eine auf der ursprünglichen Länge basierende Allokation hinausschreiben können. Sowohl synchrone als auch asynchrone Helfer validieren die Wasm32-Grenze. Die Freigabe der Laufzeit durchläuft verfolgte Programme, ohne ein zweites Array zu erzeugen.

Siehe [WebAssembly/WASM-SDK — Interaktive Eigentümerschaft](../../User/de-DE/index.md#input-provider-failures).

## Konsolenausgabe und Fähigkeiten

Siehe [WebAssembly/WASM-SDK — Konsolenausgabe und Fähigkeiten](../../User/de-DE/index.md#console-capabilities).

Ungültige Farbnamen, Löschmodi, Cursorkoordinaten, Argumenttypen oder Argumentanzahlen erzeugen weiterhin Diagnosen vor dem Fallback für nicht unterstützte Terminals. Die Laufzeit bleibt nach einer Ablehnung wiederverwendbar. Erfasster Text wird nach Abschluss der Ausführung in `VeroScriptResult` zurückgegeben.

## Aktuelle Sprachfunktionen

Siehe [WebAssembly/WASM-SDK — Aktuelle Sprachfunktionen](../../User/de-DE/index.md#compiler-and-application-services).

Die veröffentlichte C-ABI und die TypeScript-Optionen stellen weder `FModuleEnvironment`, native Erweiterungsregistrierung, Ressourcen-Provider noch `FEngineConfig::I18nServices` bereit. Core unterstützt statische native Registrierung unter WebAssembly für benutzerdefinierte C++-Builds; dynamische Desktop-Bibliotheken können nicht in die veröffentlichten Engines geladen werden. Solche Host-Integrationen erfordern ein separat konfiguriertes Artefakt. Bestehende Quell-Overlays und Programmeigentümerschaft behalten ihre Verträge bei.

## Abgleich von Annotationsnamen

Siehe [WebAssembly/WASM-SDK — Abgleich von Annotationsnamen](../../User/de-DE/index.md#annotation-name-matching).

Widersprüchliche Annotationsregistrierungen mit überlappenden akzeptierten Namen erzeugen eine Kompilierungsdiagnose. Beide Engines wenden dieselbe Richtlinie bei Prüfung, Quellausführung und Erstellung kompilierter Programme an. Kompilierte Programme behalten ihre Definitionsrichtlinien bei; kompilieren Sie neu, um sie zu ändern. Web-C-ABI und TypeScript-Optionen bleiben unverändert. Erstellen Sie ältere Entwicklungspakete und Caches nach Änderungen am Quellmetadaten-Vertrag neu; SDK-Programm-Handles bleiben im Arbeitsspeicher.

## Core-Ausführung und Limits

Siehe [WebAssembly/WASM-SDK — Core-Ausführung und Limits](../../User/de-DE/index.md#numeric-and-library-limits).

Wiederholte Ausführung kompilierter Programme darf internen Arbeitsbereich wiederverwenden, während jeder Lauf – auch nach einem Fehler – mit frischen globalen Variablen, lokalen Variablen und Argumenten startet. Bauen Sie nach Core-Änderungen beide Wasm-Varianten neu und führen Sie die bestehenden SDK-Release-Gates erneut aus. Frühere SDK-Verifizierungsbelege decken ausschließlich ihre jeweils aufgezeichneten Artefakte ab.

<!-- docs-navigation -->

---

[Entwicklerdokumentation](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/de-DE/index.md)

Sprache: [en-US](../en-US/runtime-and-bindings.md) · [de-DE](runtime-and-bindings.md) · [es-ES](../es-ES/runtime-and-bindings.md) · [fr-FR](../fr-FR/runtime-and-bindings.md) · [it-IT](../it-IT/runtime-and-bindings.md) · [ja-JP](../ja-JP/runtime-and-bindings.md) · [ko-KR](../ko-KR/runtime-and-bindings.md) · [pt-BR](../pt-BR/runtime-and-bindings.md) · [ru-RU](../ru-RU/runtime-and-bindings.md) · [zh-CN](../zh-CN/runtime-and-bindings.md) · [zh-TW](../zh-TW/runtime-and-bindings.md)
