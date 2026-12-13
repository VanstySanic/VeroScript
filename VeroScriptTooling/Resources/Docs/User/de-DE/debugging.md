# Debugging

Der VeroScript-Debugger verwendet das Debug Adapter Protocol (DAP) und führt Skripte über die VM aus. Debugging- und Hot-Reload-Sessions verwenden nicht den JIT-Ausführungspfad.

## Standardeingabe-/-ausgabemodus

```powershell
veroscript --debug script.vs
```

Dieser Modus überträgt DAP-Nachrichten über Standardeingabe und Standardausgabe, was sich für Editoren oder andere Debug-Clients eignet, die den Prozess starten und verwalten.

## Ein lokales Projekt mit dem eigenständigen Adapter starten

<a id="standalone-local-launch"></a>

Führen Sie `veroscript-dap` als Standardeingabe-/-ausgabe-Adapter aus und senden Sie `launch` mit einer lokalen Datei in `program`. Bei aktivierter Paketunterstützung ermittelt der Adapter das Projekt ausgehend vom Verzeichnis der Datei und lädt vor dem Start dessen installierte Pakete. Installieren Sie die Projektabhängigkeiten vor dem Debugging mit `veroscript install`. Wenn das Projekt Abhängigkeiten deklariert, aber keine installierte Umgebung besitzt, meldet der Start `environment-uninstalled`.

Relative Startpfade verwenden `cwd`, dann `workspace` und schließlich das Arbeitsverzeichnis des Adapterprozesses. Der Adapter kann die VM-Auswahl der installierten Umgebung übernehmen, wenn `--vm-backend` weggelassen oder auf `auto` gesetzt ist. Inline-Quelltext folgt dem regulären Quell-Startpfad. TCP und Host-`attach` verwenden ihre bestehende Host-Konfiguration.

## TCP-Modus

```powershell
veroscript --debug --dap-port=4711 script.vs
veroscript --debug --dap-port=4711 --dap-bind=127.0.0.1 script.vs
```

`--dap-port` startet einen TCP-DAP-Dienst auf einem Port von `1` bis `65535`. `--dap-bind` wählt die Bind-Adresse und verwendet standardmäßig `127.0.0.1`. Binden Sie nur dann an eine Nicht-Loopback-Adresse, wenn ein externer Client dies tatsächlich benötigt.

IDE-F6-Launch- und Attach-Sessions verwenden ebenfalls DAP; beim Trennen einer Session kann der Client mit `terminateDebuggee` wählen, ob das debuggte Programm beendet werden soll.

## Session-Lebenszyklus und Starteingaben

Ein Client muss `initialize` vor `launch` oder `attach` senden. Der Adapter liefert Fähigkeiten einschließlich `supportsTerminateRequest` sowie die Metadaten `name`, `version`, `platform` und `jitCapability` zurück. Der Wire-Host sendet das Ereignis `initialized` nach der `initialize`-Antwort.

Der Adapter meldet derzeit folgende DAP-Fähigkeiten:

| Fähigkeit | Wert |
| --- | --- |
| `supportsConfigurationDoneRequest` | `true` |
| `supportsStepInRequest` | `true` |
| `supportsStepOutRequest` | `true` |
| `supportsStepBackRequest` | `false` |
| `supportsConditionalBreakpoints` | `true` |
| `supportsEvaluateRequest` | `true` |
| `supportsSetVariable` | `true` |
| `supportsTerminateRequest` | `true` (`clientProgram`) |

Verwenden Sie bei einem eingeschränkten Host den gemeldeten Wert von `supportsTerminateRequest`. Er gibt an, ob der Host das Beenden des debuggten Programms zulässt.

`jitCapability` bezeichnet den Core-JIT-Dienstvertrag (derzeit `backend-services`), nicht ein installiertes oder ausgewähltes natives Backend.

Domain-Attach verwendet `attachMode: "domain"` und `domainId`, um sich über aufeinanderfolgende Skriptaufrufe hinweg mit einer vom Host vorbereiteten persistenten Laufzeit zu verbinden. Clients müssen zunächst verlangen, dass `initialize.body.veroscriptSupportsDomainAttach` exakt `true` ist; lehnen Sie diesen Modus andernfalls ab, ohne auf das Laden eines Programms zurückzufallen. `configurationDone` aktiviert die Verbindung, ohne Skripte zu laden oder zu starten. Verwenden Sie die Attach-Antwort für domänenspezifische Fähigkeiten. Ein Standard-Disconnect setzt die angehaltene Ausführung gemäß Host-Richtlinie fort und lässt den Host am Leben. Eine VM, die bereits JIT-Code ausführt, kann damit nicht übernommen werden. Siehe den [Domänenvertrag](../../../../../Extensions/Language/Cpp/Resources/Docs/User/de-DE/session-debugging.md).

Befindet sich der Endpunkt im Modus `clientProgram`, gilt der folgende Ablauf für `launch` und `attach` im Programmmodus (`attachMode: "program"` oder ausgelassen). Beide laden ein Programm über denselben Debug-Loader. `attach` ist die Anfrage, die verwendet wird, wenn sich eine IDE mit einem Einbettungs- oder TCP-Host verbindet, der Live-Bindings besitzt; sie hängt sich nicht an eine bereits laufende VM an. Senden Sie nach dem Setzen der Haltepunkte `configurationDone`, um die Ausführung zu starten.

Die unterstützten `launch`- und `attach`-Argumente sind:

| Feld | Bedeutung |
| --- | --- |
| `program` | Skriptpfad. Der CLI-Debug-Befehl kann ihn als Standardwert liefern. |
| `source` | Inline-Quelltext. Wenn nicht leer, hat er Vorrang vor `program`. |
| `fileLabel` | Anzeigelabel und Quellidentität für Inline-`source`. |
| `workspace` | Basisverzeichnis für relative Startpfade. |
| `cwd` | Arbeitsverzeichnis für das Skript und die Auflösung relativer Pfade. `workingDirectory` wird als Alias akzeptiert. Falls weggelassen, wird `workspace` verwendet, sofern vorhanden. Das Verzeichnis muss existieren. |
| `args` | Zeichenketten-Array, das an `main(string[] args)` übergeben wird. Der Skriptpfad ist nicht enthalten. |
| `input` | Initiale Standardeingabe des Skripts. Sie ist unabhängig vom DAP-Protokollstream. |
| `env` | Umgebungsüberschreibungen für den Debug-Lauf. Ein Objekt ist kanonisch; `environment` ist ein Alias, und ein Array aus `{ "name", "value" }`-Einträgen wird ebenfalls akzeptiert. |
| `stdlibSearchPaths` | Geordnete Suchwurzeln für die Standardbibliothek. `stdlibPath` wird als Alias für eine einzelne Wurzel akzeptiert. |
| `importPaths`, `implicitImportPaths` | Gewöhnliche und implizite Modulsuchpfade. |
| `defines`, `predefinedMacros` | Präprozessordefinitionen und vordefinierte Makros im Host-Stil. |
| `sourceOverlays` | Quelldateien im Speicher, die beim Auflösen importierter Module verwendet werden. |
| `bindingCatalogPaths` | Geordnete Binding-Katalogdateien für Metadaten-/Stub-Bindings. `LiveBindings` eines Einbettungs-Hosts hat bei Angabe Vorrang. |
| `allowCircularImports`, `allowProjectWideAccess` | Richtlinien für Importe und Projektsichtbarkeit. |
| `stopOnEntry` | Hält am Einstiegspunkt an, bevor die reguläre Ausführung fortgesetzt wird. |
| `backend`, `maxCallDepth` | Backend-Präferenz und Aufruftiefenlimit. Die Debug-Ausführung nutzt weiterhin den VM-Pfad. |

Relative Pfade für `program`, Importe, Standardbibliothek, implizite Importe, Overlays und Binding-Kataloge werden relativ zu `cwd` aufgelöst, sofern gesetzt, andernfalls relativ zu `workspace`. Wird `workspace` ohne `cwd` angegeben, wird der Workspace zugleich das Arbeitsverzeichnis der Ausführung. Umgebungsüberschreibungen gelten nur für den Debug-Lauf und werden danach wiederhergestellt. Ein Live-Binding-Attach kann nicht mit Umgebungsüberschreibungen oder einer Überschreibung des Arbeitsverzeichnisses kombiniert werden.

Die CLI akzeptiert nachgestellte Skriptargumente und reicht sie als Standardwerte für die DAP-Anfrage weiter:

```powershell
veroscript --debug hello.vs red blue
veroscript --debug --dap-port=4711 hello.vs red blue
```

Ein explizites DAP-Array `args` ersetzt diese Standardwerte. Ein Start wird abgelehnt, wenn er mehr als 4096 Skriptargumente, mehr als 2048 Einträge in einem der drei Modulpfad-Arrays oder mehr als 1024 Umgebungseinträge enthält. Umgebungsnamen müssen nicht leer sein und dürfen weder `=` noch NUL enthalten; Werte dürfen kein NUL enthalten.

## Asynchrone Ausführung und Steuerung

Bei Stdio- und TCP-Wire-Hosts wird `configurationDone` bestätigt, bevor die VM endet, und die VM läuft auf einem Ausführungs-Worker. Der Protokollleser bleibt für Steuerungs- und Stopped-Zustands-Anfragen erreichbar. Ein `stopped`-Ereignis meldet einen der Gründe `entry`, `breakpoint`, `step` oder `pause`; `pause` wird erzeugt, wenn eine kooperative Pause eine laufende VM unterbricht.

`continue`, `next`, `stepIn` und `stepOut` sind erst nach `stopped` zulässig und setzen diese Ausführung fort. `stackTrace`, `scopes`, `variables`, `evaluate` und `setVariable` sind ebenfalls nur im angehaltenen Zustand zulässig. Setzen Sie Haltepunkte vor `configurationDone` oder im angehaltenen Zustand; Änderungen während der Ausführung werden abgelehnt. `pause` ist nur während einer laufenden VM zulässig und fordert einen kooperativen Stopp an. `terminate` fordert einen kooperativen Abbruch an. Ein Client sollte auf die resultierenden Ereignisse `exited` und `terminated` warten, statt anzunehmen, dass die Anfrage selbst die Ausführung beendet.

Die Anfrage `threads` stellt genau einen logischen VM-Thread mit der ID `1` und dem Namen `main` bereit. Dies ist die Ausführungssicht des Debuggers; die Protokoll- und Ausführungs-Worker-Threads eines Wire-Hosts werden nicht als Skript-Threads offengelegt.

`disconnect` setzt `terminateDebuggee` standardmäßig auf `true` bei `launch` und auf `false` bei `attach`. Bei einem Multi-Session-TCP-Host beendet `terminateDebuggee=false` die aktuelle Client-Session und lässt den Listener verfügbar; `true` stoppt den Host-Listener. Die Anfrage `terminate` bricht den Debug-Lauf stets ab und fordert den Host zum Stoppen auf.

## TCP-Host und Einbettung

Der CLI-TCP-Host bedient standardmäßig eine Client-Session. SDK-Hosts können `VeroScriptDapTcp::Run` mit `FDapTcpRunOptions` verwenden: `MaxSessions=0` bedient Clients bis zur Host-Terminierung, `Port=0` wählt einen ephemeren Port und meldet ihn über `OnListening`, und `BindAddress` sollte normalerweise `127.0.0.1` bleiben. Ein Einbettungs-Host kann `FDapStdioRunOptions::LiveBindings` setzen, sodass eine `attach`-Session registrierte Host-Funktionen statt Katalog-Stubs ausführt. Der Live-Katalog muss den DAP-Lauf überleben. Setzen Sie `bAnnounceListen=false`, wenn der Einbettungs-Host eine eigene Bereitschaftsmeldung bereitstellt; die standardmäßige Listener-Meldung schreibt auf den Fehlerstream des Hosts. `VeroScriptDapStdio::Run` liefert `0` für eine saubere Session, `1` für einen Protokoll- oder E/A-Fehler und `2`, wenn der Client die Host-Terminierung anfordert. Bei `VeroScriptDapTcp::Run` ist eine vom Client angeforderte Host-Terminierung eine saubere Rückkehr (`0`); Listen-, Accept- und andere nicht saubere Session-Fehler liefern einen Wert ungleich null.

## Haltepunkt-Unterstützung

Der Adapter unterstützt Quellzeilen-Haltepunkte über `setBreakpoints`. Ausnahme-Haltepunkte und Funktions-Haltepunkte werden nicht unterstützt. Eine leere `setExceptionBreakpoints`-Anfrage ist nur als Löschoperation für den standardmäßigen Client-Start-Handshake erfolgreich; nicht-leere Ausnahmefilter und alle `setFunctionBreakpoints`-Anfragen liefern eine fehlgeschlagene DAP-Antwort. Clients sollten diese Haltepunktklassen nicht als aktiv anzeigen.

`setBreakpoints` verwendet einsbasierte physische Quellzeilen. Bevor `launch` oder `attach` das debuggte Programm geladen hat, ist ein zurückgegebener Haltepunkt `verified: false` und ausstehend. Sobald Code geladen ist, bindet der Adapter ihn und sendet ein standardmäßiges `breakpoint`-Ereignis mit `reason: "changed"` und derselben DAP-Haltepunkt-ID. Nach dem Laden wird ein Haltepunkt nur dann verifiziert, wenn sein Pfad auf genau eine kompilierte Quelle auflöst, seine angeforderte Zeile nach der Präprozessierung aktiv ist und ein ausführbarer Ort gefunden werden kann. Es erfolgt niemals ein Fallback auf den Abgleich einer Datei über den Basisnamen. Fehlgeschlagene Bindungen bleiben unverifiziert und tragen eine lokalisierte `message`.

Für eine nicht ausführbare physische Zeile innerhalb einer Funktion kann der Adapter die nächste ausführbare physische Zeile in dieser Funktion als gebundene Zeile melden; Clients müssen die zurückgegebene `line` verwenden. Ein Haltepunkt im Modulinitialisierer erfordert eine exakte physische Zeile. Durch Präprozessierung entfernte Zeilen, Zeilen außerhalb des Bereichs sowie fehlende oder mehrdeutige Quellen binden nicht.

Andere nicht unterstützte DAP-Befehle liefern eine fehlgeschlagene Antwort mit lokalisierter Fehlermeldung. Setzen Sie ein BCP-47-`locale` in den DAP-`initialize`-Argumenten, um die Anzeigesprache zu wählen. Clients sollten anhand der DAP-Erfolgs-/Fehlerfelder verzweigen, nicht anhand übersetzter Meldungstexte.

## Ausgabe während eines Debug-Laufs

`std::console::write` und `std::console::error` schreiben ohne abschließenden Zeilenumbruch. `std::console::flush()` macht ausstehende Standardausgabe sofort sichtbar. Der DAP-Adapter leitet geleerte Standardausgabe und Fehlerausgabe als separate `output`-Ereignisse weiter, während das Programm noch läuft; das endgültige Laufergebnis hält beide Streams ebenfalls getrennt. So kann ein Editor Fortschrittsausgaben anzeigen, ohne auf `exited` zu warten.

## Ausführungseinschränkungen

Der Debugger verwendet den vollständigen VM-Debugging-Pfad für Haltepunkte, Schrittausführung und Variableninspektion. Das Anfordern von `--backend=mixed` oder `--backend=jit` schaltet die aktuelle Debug-Ausführung nicht auf JIT um; gewöhnliche Läufe können das angeforderte Backend nach Ende des Debuggings wiederherstellen.

Siehe [Host-Integration](../../../../../Extensions/Language/Cpp/Resources/Docs/User/de-DE/embedding.md) für feingranularere Debugger- und Host-Binding-Integration.

## Speicherinspektion

Klappen Sie im angehaltenen Zustand ein Objekt oder einen Speicherbereich auf, um schreibgeschützte Metadaten wie `[object_id]` und `[byte_length]` zu inspizieren; Adressen werden nur angezeigt, wenn dies zulässig ist. IDs identifizieren lebende Objekte; Adressen sind flüchtige Beobachtungen. Inspektor-Metadaten können nicht zugewiesen werden. DAP `variablesReference` ist ein Protokoll-Handle, und beliebige `readMemory`-/`writeMemory`-Anfragen bleiben nicht unterstützt.

## Quell-Snapshots in Debug-Frames

Liefert ein Stackframe eine positive `sourceReference`, sollte der Client dessen Text mit DAP `source` anfordern. Der zurückgegebene Text ist der kompilierte Snapshot für Inline-, generierten oder In-Memory-Code, einschließlich eines Quell-Overlays, dessen Festplattendatei älter oder nicht vorhanden ist. Zeigen Sie ihn schreibgeschützt an; das Ändern einer gleichnamigen Festplattendatei aktualisiert das laufende Programm nicht. Erfasster Quelltext bleibt nach dem Fortsetzen lesbar, während Stackframe- und Variablen-Handles ablaufen. Das Neuladen oder Leeren des Programms macht alte Quellreferenzen ungültig; rufen Sie den aktuellen Frame erneut ab.

## Lebenszyklus eines nativen Debug-Hosts

Serialisieren Sie Lebenszyklusoperationen auf dem Eigentümer-Thread. Solange `Run` aktiv ist — einschließlich seiner Callbacks —, werden `LoadSource`/`LoadFile` und ein verschachteltes `Run` abgelehnt, ohne das aktive Programm zu ersetzen; `Clear` tut nichts. Rufen Sie `Clear` erst auf, nachdem `Run` zurückgekehrt oder abgewickelt wurde. `Run` erstellt einen Snapshot der Skriptargumente: Änderungen in einem Callback gelten erst für den nächsten Lauf. Das Ersetzen oder Löschen von `SetStopHandler` oder dem DAP-Ereignishandler wirkt sich auf spätere Benachrichtigungen aus; das aktive Callable und seine Captures bleiben bis zur Rückkehr gültig. Dies erlaubt keinen nebenläufigen Zugriff.

<a id="prepared-host-debugging"></a>

## Debugging eines vom Host vorbereiteten Programms

Verwenden Sie einen Host-Endpunkt, der das Programm bereits ausgewählt hat. Verlangen Sie nach `initialize`, dass die entsprechende Fähigkeit exakt `true` ist. Senden Sie `launch` mit `launchMode: "prepared"`, wenn `veroscriptSupportsPreparedLaunch` aktiviert ist. Senden Sie `attach` mit `attachMode: "program"`, wenn `veroscriptSupportsPreparedProgramAttach` aktiviert ist. Übergeben Sie in beiden Anfragen exakt die vom Host bereitgestellten Werte `ownerId` und `programId`. Der Host liefert Programm, Argumente und Ausführungseinstellungen. Lassen Sie clientseitige Lade- und Ausführungsoptionen wie `program`, `source`, `cwd` und `args` weg.

Setzen Sie Haltepunkte und senden Sie `configurationDone`, um das Debugging zu aktivieren. Stimmen Fähigkeiten oder Identitäten nicht überein, melden Sie die Ablehnung und behalten Sie die Zielauswahl des Hosts bei. Senden Sie `disconnect` mit `terminateDebuggee: false`, um sich zu trennen und das Programm unter Kontrolle des Hosts zu belassen.

## Zweistufiges `const`, PC-gebundene Slots und exakte Funktionsidentität (`TOOL-02`)

Die DAP-Variableninspektion nutzt die exakte Funktionsidentität des Core, PC-gebundene Metadaten für lokale Slots sowie zweistufige `const`-Deskriptoren. In einem Frame werden nur lokale Variablen angezeigt, die am aktuellen Programmzähler aktiv sind, unveränderliche Handle-Ziele und nicht neu bindbare Slots zeigen korrekt Schreibschutzattribute (`presentationHint.attributes = ["readOnly"]`), und Änderungen an schreibgeschützten Slots oder Zielen werden vom Debugger konsistent abgelehnt.

<!-- docs-navigation -->

---

[Benutzerdokumentation](index.md) · [VeroScript](../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../en-US/debugging.md) · [de-DE](debugging.md) · [es-ES](../es-ES/debugging.md) · [fr-FR](../fr-FR/debugging.md) · [it-IT](../it-IT/debugging.md) · [ja-JP](../ja-JP/debugging.md) · [ko-KR](../ko-KR/debugging.md) · [pt-BR](../pt-BR/debugging.md) · [ru-RU](../ru-RU/debugging.md) · [zh-CN](../zh-CN/debugging.md) · [zh-TW](../zh-TW/debugging.md)
