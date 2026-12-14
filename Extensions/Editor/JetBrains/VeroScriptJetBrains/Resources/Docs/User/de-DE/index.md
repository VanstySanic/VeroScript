# VeroScript — JetBrains

## Installation

Installieren Sie das Plugin-ZIP über **Settings → Plugins → Install Plugin from Disk**. Verwenden Sie dasselbe ZIP für IntelliJ IDEA oder Rider ab 2026.1.2 bis zum Zweig 2026.2. Die IDE muss IntelliJ-Platform-LSP-Unterstützung bieten. Entpacken Sie für Bearbeitung, Run, Check und lokales Debugging eine passende Runtime und wählen Sie deren Stammverzeichnis unter **Settings → Languages & Frameworks → VeroScript**. Das Stammverzeichnis enthält `veroscript`, `veroscript-lsp`, `veroscript-dap`, `stdlib/` und `localization/`. Eine projektbezogene persönliche Runtime überschreibt den Anwendungsstandard; sind beide leer, sucht die Erkennung in `PATH`. Einfache Hervorhebung funktioniert auch ohne Runtime. Starten Sie den Sprachserver neu, nachdem Sie seine Binärdateien ersetzt haben.

Die automatische Erkennung überspringt ältere oder unvollständige Installationen in `PATH` und verwendet die erste vollständige Runtime mit der erforderlichen Version. Eine explizit ausgewählte Runtime bleibt konfiguriert. Ist ihre Version inkompatibel, öffnen Sie die VeroScript-Einstellungen, um eine passende Installation zu wählen.

Behalten Sie beim Aktualisieren oder Verschieben die vollständig entpackte Runtime einschließlich `Vm/` und ihrer nativen Bibliotheken bei. Die Werkzeuge stellen die Standard-VM ohne zusätzliche IDE-Einstellungen bereit.

## Einstellungen

Semantische Projektoptionen akzeptieren ein validiertes JSON-Objekt. Unterstützte Felder sind `importPaths`, `implicitImportPaths`, `stdlibPath` oder `stdlibSearchPaths`, `bindingCatalogPaths`, `defines`, `predefinedMacros`, `allowCircularImports`, `allowProjectWideAccess`, `lspTraceAnalysis`, `lspRequestTimeoutMs`, `lspAnalysisTimeoutMs`, `maxCompletionItems`, `maxWorkspaceSymbolResults`, `maxReferenceResults`, `maxWorkspaceFiles` und `maxWorkspaceFileBytes`. Bindungskataloge beschreiben Symbole; der Host muss ausführbare Callbacks registrieren. Gemeinsame Semantik wird in `.idea/veroscript.xml` gespeichert; Runtime-Pfade sind persönlich. Die Werkzeugsprache nutzt eine BCP-47-Kennung; ein leerer Wert folgt dem IDE-Gebietsschema. Die Oberflächenressourcen decken alle Dokumentationssprachen ab.

## Bearbeitung

Endet ein `//`-Kommentar unmittelbar vor LF oder CRLF auf einen Backslash, bleibt die nächste physische Zeile ein Kommentar. Lokale Hervorhebung und Leerblock-Enter folgen derselben Regel, einschließlich Inline-VS in GUI-Markup. Leerzeichen oder Tabulatoren nach dem Backslash verhindern die Fortsetzung.

Hover trennt die Symbolkategorie von ihrem Namen; primitive und Container-Standardtypen haben eine gemeinsame Kategorieüberschrift. Im Quellcode definierte Typaliase behalten ihre Kategorie und Deklaration. Signaturen, Überladungen, Dokumentation, Beispiele und Definitionsorte stammen weiterhin aus der Runtime und behalten ihren Inhalt.

**Öffnende Klammern leerer Blöcke bei Enter in eine neue Zeile verschieben** ist in den VeroScript-Einstellungen standardmäßig aktiviert. Befindet sich der Cursor innerhalb einer einzeiligen leeren Deklaration oder eines Steuerblocks, verschiebt Enter die öffnende Klammer in eine eigene Zeile und setzt den Cursor in eine eingerückte Zeile dazwischen. Kommentare, Zeichenfolgen, Auswahlen, mehrere Carets sowie mehrdeutige oder fortgesetzte Köpfe nutzen normales Enter. Diese Einstellung startet den LSP nicht neu; Voll-/Bereichsformatierung nutzt weiterhin den Stil des Servers.

Diagnosen bleiben Runtime-Ergebnisse. `void t(){}` ist eine gültige vollständige Funktion; `void t` ist unvollständig und erfordert `()`. Bearbeitungsdiagnosen bleiben erhalten und verschwinden, sobald der Server den vervollständigten Quellcode akzeptiert.

Öffnen Sie das Projekt in Ihrer IDE und wählen Sie die passende Runtime. Deren Sprachserver erkennt installierte Projektpakete einschließlich GUI-Abhängigkeiten. Die Navigation zu einer virtuellen Paketquelle öffnet einen schreibgeschützten Schnappschuss. Ändert sich das Paket oder startet der Sprachserver neu, navigieren Sie erneut aus dem Projektquellcode heraus.

## Pfade

Projektpfade verwenden das Projektstammverzeichnis. Das Arbeitsverzeichnis nutzt dieses Stammverzeichnis; Programm-, Eingabe- und Laufüberschreibungspfade einschließlich JIT nutzen das aufgelöste Arbeitsverzeichnis. Geerbte Projektpfade behalten ihre ursprüngliche Basis. `$PROJECT_DIR$` bezeichnet immer das Projektstammverzeichnis. Weggelassene Laufoptionen erben Projekteinstellungen; explizite Listen – einschließlich leerer Listen – ersetzen sie für den Start. Laufüberschreibungen ändern keine LSP-Einstellungen.

## Run und Check

Klicken Sie mit der rechten Maustaste auf eine gespeicherte `.vs`-Datei oder erstellen Sie eine VeroScript-Run-Konfiguration. Jede Quelle kann als Einstieg dienen, einschließlich Anweisungen auf oberster Ebene ohne `main`. Modus `run` führt aus; `check` kompiliert ohne Programmargumente; `attach` verbindet über Debug. Argumente nutzen das Standard-IDE-Quoting (`""` ist ein leeres Argument); die Umgebung ist ein JSON-Objekt aus Zeichenfolgen. Reguläre Eingabe wird byteweise gestreamt; Debug-Eingabe ist vorbereiteter UTF-8-Text. Lokale Operationen speichern Dokumente zuerst. Current File nutzt Riders eigene Symbolleisteneinstellung; aktivieren Sie `run.current.file.item.in.run.configurations.combobox` in der Registry, falls es ausgeblendet ist.

Kontextaktionen akzeptieren gespeicherte lokale Dateien und wählen Run/Check unabhängig von einer
Attach-Vorlage. Check leert geerbte Skriptargumente, Eingabe und JIT-Pfade;
kompatible Arbeitsverzeichnis-, Umgebungs- und Compiler-Optionen bleiben erhalten.

Wenn die Vererbung der Elternumgebung unter Linux oder macOS deaktiviert ist, setzen Sie in der Umgebung der Konfiguration ein absolutes `XDG_CACHE_HOME` oder `HOME`, falls die Runtime ein Paket-Cache-Verzeichnis benötigt.

## Lokales Debugging und JIT

Reguläres Run bietet `vm`, `mixed` und `jit`. Das JIT-Datei-/Verzeichnisfeld legt optional ein kompatibles Modul fest. Bleibt es leer, entfällt die CLI-Pfadüberschreibung und es wird die Auswahl der Modulumgebung geerbt: Eine nicht gesetzte Backend-Auswahl verwendet standardmäßig `auto`. Ist JIT deaktiviert oder existiert kein nutzbarer automatischer Kandidat, nutzt `mixed` die VM und erzwungenes `jit` schlägt vor der Ausführung fehl. Check und lokales Debug verwenden kein JIT-Modul; Attach erfordert einen leeren Modulpfad. Debug nutzt immer die VM. Einstiegspause ist `inherit`/`true`/`false`; Tiefe `0` behält die Standardwerte bei. Das Startbudget beträgt 1–3600 Sekunden, standardmäßig 30. Debug unterstützt Zeilen-/bedingte Haltepunkte, Pause, Einzelschritte, Stack/Scopes, seitenweise Variablen, Auswertung und Zuweisung. Frames verfallen beim Fortsetzen. Automatisches Hover wertet nur Namenspfade aus; verwenden Sie explizite Auswertung für andere Ausdrücke. Haltepunktänderungen im Programmmodus während der Ausführung warten auf die nächste Pause.

Variablen werden in Stapeln von höchstens 100 Kindern angezeigt. Das Aufklappen funktioniert auch mit Hosts, die vollständige Listen ohne Kindanzahlen liefern. Das Fortsetzen der Ausführung invalidiert ausstehende Seiten.

Variablen, die vom Debugger als schreibgeschützt markiert sind, bieten keine Bearbeitung an. Die Bearbeitung anderer Variablen hängt weiterhin von den Host-Fähigkeiten und dem Debug-Kontext ab.

## Programm-Anhängen (Program Attachment)

Program Attach verbindet sich mit einem TCP-DAP-Host, nicht mit einer beliebigen PID oder laufenden VM. Starten Sie einen Host mit `veroscript --debug --dap-port=4711 script.vs`; wählen Sie attach/program, Adresse und Port. Ein leeres Programm erbt den Host-Einstieg. Lassen Sie Arbeitsverzeichnis, Eingabe und Umgebung leer; der Host wählt Backend und Tiefe. Es werden nur explizite semantische Überschreibungen gesendet. Nicht leere Argumente überschreiben; die Option zum Überschreiben mit leeren Argumenten leert Host-Argumente. Einige leere semantische Listen erben Host-Standardwerte und können diese nicht leeren.

Programm- und Domänen-Attach entfernen umgebenden Leerraum beim Host und lehnen eingebetteten Leerraum oder Steuerzeichen ab.

## Domänen-Anhängen (Domain Attachment)

Domain Attach wählt attach/domain und eine optionale erwartete Domänen-ID. Es ist weder eine lokale Runtime noch eine aktuelle Datei erforderlich. Belassen Sie Startüberschreibungen leer: Umgebung `{}`, Einstieg `inherit`, Tiefe `0`, Backend `mixed` und Vererbung der Elternumgebung aktiviert. Der Endpunkt muss `veroscriptSupportsDomainAttach` ankündigen; nicht unterstützte Endpunkte schlagen fehl, ohne ein Programm zu laden. Diese Verbindung überspannt aufeinanderfolgende Host-Aufrufe. Host-Fähigkeiten steuern Pause, Einzelschritte, Auswertung, Bedingungen und Zuweisung. Identität und Revisionen erscheinen in der Konsole; Revisionen sind opak, ohne Quellvergleich oder automatische LSP-Synchronisation. Physische Quellpfade müssen lokal erreichbar sein; Pfadzuordnung wird nicht bereitgestellt. Quellreferenzen des Adapters werden als schreibgeschützte Schnappschüsse angezeigt. Das TCP-Verbindungsbudget beträgt 5 Sekunden und die Initialisierung 10 Sekunden; Domain Attach nutzt das Startbudget. Trennen sendet `terminateDebuggee=false`; Abbruch und Prozesseigentümerschaft verbleiben beim Host. Verbindungsverlust beendet die Session ohne automatische Wiederverbindung.

## Fehlerbehebung

Nutzen Sie den Sprachdienststatus, die Debug-Konsole und IDE-Protokolle zur Fehlerdiagnose. Installieren Sie passende Runtime-Werkzeuge gemeinsam. Verwenden Sie ein lokales Projekt in IntelliJ IDEA oder Rider mit passenden Runtime-Werkzeugen. Plugin-Kompatibilitätsprüfungen, native Runtime-Transporttests und Anwendungs-Host-Debugging sind getrennte Prüfungen. Remote Development und das Starten von WSL unter Windows erfordern eine gesonderte Validierung.

```json
{"importPaths":["src"],"defines":["FEATURE=1"],"bindingCatalogPaths":["bindings/catalog.json"]}
```

[LSP](../../../../../../../../VeroScriptTooling/Resources/Docs/User/de-DE/lsp.md)

[DAP](../../../../../../../../VeroScriptTooling/Resources/Docs/User/de-DE/debugging.md)

## Verwalteter Speicher

Mit passenden aktuellen Runtime-Werkzeugen stammen `std::memory`-Vervollständigung, Hover und semantische Hervorhebung aus dem LSP. Klappen Sie in einer pausierten Debug-Session einen Puffer oder eine View unter Variablen oder Watches auf, um `[byte_length]`, Puffer-`[object_id]` und verfügbare Adressen zu prüfen. Inspektionseinträge sind schreibgeschützt; Adressen sind vorübergehende Beobachtungen. Das Plugin bietet keine beliebigen Speicherlese- oder -schreibzugriffe. Variablenreferenzen verfallen beim Fortsetzen; klappen Sie den aktuellen Stopp erneut auf.

[std::memory](../../../../../../../../VeroScript/Resources/Docs/User/de-DE/standard-library/memory.md)

## Kompilierungserweiterungen und generierte Quellen

Aktuelle Werkzeuge unterstützen öffentliche Makros (`#export define`, `export import`) und Quell-Kompilierungserweiterungen (`import compiler "extension.vs";`). Verwenden Sie passende CLI-/LSP-/DAP-Werkzeuge sowie dieselben Importpfade. Generierte Methoden und virtuelle Module mit einer DAP-`sourceReference` öffnen sich als schreibgeschützte Debug-Schnappschüsse. Diese Schnappschüsse sind keine Projektquellen: Run, Check, Haltepunkte und LSP-Synchronisation sind dafür deaktiviert. Ein Fehler beim Abrufen der Quelle wird gemeldet, ohne die pausierte Session zu beenden. Native Host-Verarbeitungsregistrierungen und Modulumgebungen bleiben Host-Konfiguration; das Plugin stellt sie nicht als zusätzliche semantische JSON-Felder bereit.

## Debugging vorbereiteter Hosts

Wählen Sie `preparedLaunch` oder `preparedProgramAttach` und verwenden Sie **Debug**. Geben Sie Host-DAP-Adresse/-Port sowie exakt `ownerId` und `programId` des Hosts ein. Diese opaken IDs bleiben einschließlich umgebender Leerzeichen erhalten. Es ist weder eine lokale Runtime noch eine Quelldatei erforderlich. Belassen Sie den Attach-Modus auf `program`, die Domänen-ID leer und die Ausführungsüberschreibungen auf ihren Standardwerten: Programm, Argumente, Arbeitsverzeichnis, Eingabe und JIT-Pfad leer; Umgebung/Semantik `{}`; Einstieg `inherit`, Tiefe `0`, Backend `mixed` und Vererbung der Elternumgebung aktiviert. Der Host bestimmt Quelle, Einstieg, Importe, Umgebung und Ausführungseinstellungen.

Der Endpunkt muss explizit die passende boolesche Fähigkeit ankündigen: `veroscriptSupportsPreparedLaunch: true` oder `veroscriptSupportsPreparedProgramAttach: true`. Eine andere Fähigkeit autorisiert die Operation nicht. Fehlende Unterstützung oder eine Identitätsabweichung schlägt fehl, ohne auf reguläres Programmladen zurückzufallen. Abbruch und Trennen erhalten den Host und das vorbereitete Programm (`terminateDebuggee=false`); Verbindungsverlust beendet die IDE-Session ohne Wiederverbindung. Host-Operationsfähigkeiten und Quellbehandlung folgen dem Domänen-Anhängen. Benachrichtigungen über Coroutinen-Aktivität verschieben weder den gewählten Frame noch ersetzen sie reguläre Stopped-/Continued-Ereignisse.

<!-- docs-navigation -->

---

[Benutzerdokumentation](../../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
