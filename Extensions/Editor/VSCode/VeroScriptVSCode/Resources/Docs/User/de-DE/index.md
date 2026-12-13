# VeroScript für VS Code

In einem vertrauenswürdigen lokalen Desktop-Fenster von VS Code 1.148.0 ohne geöffneten Ordner oder geöffnetes Terminal fordern **Run File** und **Check File** Sie auf, den Skriptordner zu öffnen, wenn das Arbeitsverzeichnis der Aufgabe von Ihrem Benutzerverzeichnis abweicht. Wählen Sie **Open Script Folder**, öffnen Sie das Skript im neuen Fenster erneut und wiederholen Sie den Befehl. Ist bereits ein Terminal geöffnet, entscheidet VS Code, ob es wiederverwendet werden kann. Verweigert VS Code weiterhin das Starten eines neuen Terminals, öffnen Sie den Skriptordner und versuchen Sie es erneut. Domain-Attachment verwendet kein Terminal.

## Schnellstart

Installieren Sie die lokale VSIX-Datei in Desktop-VS-Code 1.106.0+. Entpacken Sie eine passende Runtime für den Extension-Host, führen Sie **VeroScript: Select Runtime** aus und wählen Sie das Stammverzeichnis, das alle drei Programme, `stdlib` und `localization` enthält.

Ist kein Runtime-Pfad gesetzt, nutzt die Erweiterung die erste vollständige Installation in `PATH`, die die Erweiterungsversion meldet. Run, Check, LSP, Debug und die GUI-Begleiterweiterung teilen sich diese Auswahl. Eine nicht verfügbare oder inkompatible Runtime wird mit ihrem Pfad und – sofern verfügbar – ihrer erkannten Version gemeldet. Verwenden Sie **Select Runtime**, um eine passende Installation auszuwählen; die bestehende Einstellung bleibt aktiv, bis die Auswahl erfolgreich ist.

Speichern Sie eine `.vs`-Datei und verwenden Sie anschließend **Run File**, **Check File** oder **Debug File**. Einfache Hervorhebung und Snippets funktionieren ohne Runtime. WSL-, SSH- und Container-Sessions benötigen eine Runtime innerhalb des jeweiligen Hosts.

## Projekteinstellungen

Ein vertrauenswürdiger Workspace kann mit `veroscript.lsp.executablePath` einen vom Host bereitgestellten Stdio-Sprachserver auswählen. Der Pfad zur ausführbaren Datei folgt den unten stehenden gemeinsamen Pfadregeln. `veroscript.lsp.arguments` übergibt jedes Array-Element als genau ein literales Argument, einschließlich Leerzeichen oder einer leeren Zeichenfolge. Dieser Modus bewahrt die Kompilierungsstandards des Hosts für nicht gesetzte Einstellungen. Ein leerer Pfad wählt den Runtime-Sprachserver aus. Änderungen an der ausführbaren Datei oder ihren Argumenten starten den Sprachserver neu. Der benutzerdefinierte Server erbt die Umgebung des Extension-Hosts und hat zehn Sekunden zur Initialisierung. Beim Runtime-Server sendet die Erweiterung Timeout-Werte nur für explizit konfigurierte Einstellungen. Ein benutzerdefinierter Server erhält standardmäßig ein Anfragebudget von 2000 ms und ein Analysebudget von 5000 ms, sofern Sie diese nicht überschreiben.

Das Übernehmen einer Namensraum-Vervollständigung öffnet dessen Member einschließlich verschachtelter Namensräume, sofern `editor.suggestOnTriggerCharacters` nicht deaktiviert ist. VeroScript setzt `editor.wordBasedSuggestions` standardmäßig auf aus; überschreiben Sie es in `[veroscript]`-Einstellungen, um textuelle Wortvorschläge zu aktivieren. Integrierte Vorlagen passen auf getippte Präfixe und nutzen konservative lexikalische Prüfungen: Importe und Einstiegspunkte auf Dateiebene, Deklarationen in unterstützten Deklarationsbereichen und Schleifen an Anweisungsgrenzen. Vorlagen werden in Kommentaren, Zeichenfolgen und unvollständigen Ausdrücken unterdrückt; Benutzersnippets bleiben unter Verwaltung von VS Code. Native Filter- und Sortierfelder bleiben erhalten, wobei VS Code zusätzlich gegen das getippte Präfix abgleicht.

Hover-Signaturen verwenden VeroScript-Codeblöcke und trennen Überladungen, Beschreibungen und Definitionsorte. Aufgelöste Vervollständigungsdetails vermeiden doppelte Signaturen und bewahren Dokumentation, Links und Beispiele. Farben folgen dem VS-Code-Farbschema; aktive Parameter in der Signaturhilfe bleiben unter Kontrolle des nativen Servers.

Konfigurieren Sie `veroscript.importPaths`, `implicitImportPaths`, `defines`, `predefinedMacros` und `bindingCatalogPaths` in den VS-Code-Einstellungen. Relative Pfade nutzen das besitzende Workspace-Stammverzeichnis oder Quellverzeichnis. Gemeinsame Einstellungen akzeptieren `workspaceFolder` und Umgebungsvariablen; `program` in Aufgaben akzeptiert zudem die aktuelle Datei. Fehlende Variablenkontexte melden Fehler.

Jedes Stammverzeichnis – einschließlich verschachtelter Stammverzeichnisse – besitzt einen eigenen Sprachserver. Dateien außerhalb besitzen eigenständige Kontexte. Verwenden Sie **Show Output** bei Fehlern und **Restart Language Server**, nachdem Sie Runtime-Binärdateien ersetzt haben.

Ungespeicherte Dateien in konfigurierten Import-/Stdlib-Verzeichnissen sowie explizite implizite Importe werden an verweisende Server synchronisiert, wobei Editor-Provider und Diagnosen bei ihrem ursprünglichen Kontext verbleiben. Die Runtime aktualisiert Diagnosen für die bearbeitete Datei; eine andere referenzierende Datei aktualisiert ihre Diagnosen bei erneuter Analyse, etwa nach Bearbeitung oder Speichern.

## Ausführen und Debuggen

Run-/Check-Befehle bieten vor dem Start das Speichern beteiligter offener Quellen an. Direkte Aufgaben befolgen `task.saveBeforeRun`. Aufgaben nutzen native Prozessausführung und geben echte Exit-Codes zurück. Arrays und Aufgaben-`env` ersetzen geerbte Werte.

F5 startet natives VM-DAP; verwenden Sie `stopOnEntry`, `args` und `input` nach Bedarf. Die Debug-Konsole wertet Ausdrücke aus. Verwenden Sie **Run File** für die Ausführung ohne Debugging. Initiale Standardeingabe wird über `input` geliefert; interaktive Standardeingabe steht über reguläre Run-Aufgaben zur Verfügung.

Program-Mode-Attach verwendet `program`, `host` und `port` für einen bestehenden TCP-DAP-Host. Es erfordert keine lokale Runtime und injiziert weder Starteinstellungen noch `cwd` oder `env`. Es lädt ein Programm im Host, anstatt sich an eine laufende VM oder PID anzuhängen. Pfade müssen auf beiden Seiten gültig sein. Funktions-, Ausnahme-, Protokoll- und Trefferzahl-Haltepunkte, Rückwärtsausführung, Inlay-Hinweise und CodeLens werden nicht unterstützt.

Verwenden Sie **VeroScript: Attach to Host** aus der Befehlspalette oder dem Explorer-Menü einer `.vs`-Datei. Es nutzt das ausgewählte bzw. aktive gespeicherte Skript oder bietet eine Dateiauswahl an und fragt anschließend nach Adresse und Port (standardmäßig `127.0.0.1:4711`). Das Abbrechen einer Eingabe startet keine Session. Es prüft auf ungespeicherte beteiligte Quellen und hält beim Einstieg an. Geben Sie IPv6-Adressen ohne eckige Klammern ein. F5-Konfigurationserzeugung und `launch.json`-Vervollständigung bieten ebenfalls eine Attach-Vorlage; speichern Sie eine Konfiguration für feste Einstiegsdateien, Argumente oder explizite Kompilierungsoptionen.

Verbinden Sie sich mit einem kompatiblen TCP-DAP-Endpunkt der Host-Anwendung. Verwenden Sie für die Bearbeitung dessen passende `bindingCatalogPaths`, Importe, Makros und Standardbibliotheksversion. Symbolmetadaten machen Host-APIs in einer lokalen Runtime nicht ausführbar. Setzen Sie bei Bedarf explizite Kompilierungsüberschreibungen in `launch.json` und speichern Sie Abhängigkeiten außerhalb konfigurierter Quell-/Importpfade selbst. Adressen werden auf dem Extension-Host aufgelöst, einschließlich Remote-Sessions. Verwenden Sie den nativen Debugger für nativen Code; dieses Plugin debuggt Skripte.

### Ein vorbereitetes Host-Programm debuggen

Wählen Sie **VeroScript: Launch Prepared Program** oder **VeroScript: Attach to Prepared Program**, wenn Sie eine Konfiguration zu `launch.json` hinzufügen. Verwenden Sie `host`, `port`, `ownerId` und `programId` des vorbereiteten DAP-Endpunkts. Kopieren Sie beide IDs exakt. Verwenden Sie `request: "launch"` mit `launchMode: "prepared"`, um den vorbereiteten Einstieg zu starten, oder `request: "attach"` mit `attachMode: "program"`, um das gewählte Programm zu debuggen.

Der Endpunkt muss die gewählte Fähigkeit ankündigen. Er liefert Programm, Einstieg, Argumente, Pfade und Ausführungseinstellungen. Diese Konfigurationen benötigen weder eine lokale Runtime noch eine Einstiegsdatei. Das Trennen gibt den Debugger frei und belässt das Host-Programm unter Kontrolle des Hosts.

### Live-Domänen-Anhängen (Live Domain Attachment)

Verwenden Sie **VeroScript: Attach to Domain** oder die Domänen-Vorlage in `launch.json`. Setzen Sie `request` auf `attach` und `attachMode` auf `domain`, mit `host`/`port` und einer optionalen erwarteten `domainId`. Eine leere oder weggelassene `domainId` verwendet die Domäne des Endpunkts. Es ist weder eine geöffnete Datei noch eine lokale Runtime erforderlich. Dieser Modus speichert, lädt oder startet keine Skripte neu und lehnt `program`, Kompilierungs-/Laufüberschreibungen sowie `debugServer` ab. Host-Aufrufe können innerhalb einer Verbindung enden und erneut starten. Wenn der Host die Debug-Session beendet, schließt das Plugin die Trennung ab, ohne einen Skriptabbruch anzufordern.

Der Host-Endpunkt muss Live-Domänen-Anhängen unterstützen; andernfalls schlägt die Verbindung fehl, ohne ein Programm zu laden. Die Frist für initiale Verbindung und Initialisierung beträgt 10 Sekunden. Prüfen Sie Host-/Domänenidentität und Quell-/Bindungsrevisionen in der Ausgabe. Revisionen sind opak: Vergleichen Sie Ihre Quellen und API-Metadaten manuell, da automatischer Vergleich und LSP-Synchronisation nicht verfügbar sind. Trennen belässt Ausführung und Abbruch unter Kontrolle des Hosts. Verbindungsverlust beendet die Debugging-Session ohne automatische Wiederverbindung. Domain-Attachment kann keine VM übernehmen, die bereits JIT-Code ausführt.

Pause, Einzelschritte, Ausdrucksauswertung, bedingte Haltepunkte und Variablenbearbeitung hängen von den unterstützten Funktionen des Hosts ab. Nicht unterstützte Anfragen melden einen Fehler. Reguläre Haltepunkte bleiben verfügbar. Stopp/Trennen beendet die Debug-Verbindung; bitten Sie bei Bedarf die Host-Anwendung, die Skriptausführung abzubrechen.

## Optionales JIT-Modul

Runtime und JIT-Backends werden getrennt verteilt. `veroscript.run.jitBackendPath` legt optional eine kompatible Bibliotheksdatei oder ein Verzeichnis für reguläre Läufe fest. Bleibt es leer, entfällt die CLI-Pfadüberschreibung und es wird die Auswahl der Modulumgebung geerbt: Eine nicht gesetzte Backend-Auswahl verwendet standardmäßig `auto`. Ist JIT deaktiviert oder existiert kein nutzbarer automatischer Kandidat, nutzt `mixed` die VM und erzwungenes `jit` schlägt vor der Ausführung fehl. Ein Aufgaben-`jitBackendPath` überschreibt die Einstellung; ein leerer Wert löscht sie. Relative Modulpfade beziehen sich unabhängig von `cwd` auf das besitzende Workspace-/Quellverzeichnis und unterstützen Laufpfadvariablen. Check, LSP und lokales VM-Debugging laden dieses Modul nicht; Launch/Attach lehnen `jitBackendPath` ab. Eine Live-Domäne nutzt die Backend-Auswahl ihres Hosts. Native Verzeichniserkennung und ABI-Prüfungen gelten; `jitCapability` in LSP/DAP beschreibt den Core-Dienstvertrag, kein installiertes Backend.

## Speichertypen und Debug-Inspektion

Mit einer kompatiblen Runtime bieten die nativen Werkzeuge Vervollständigung, Hover und Signaturhilfe für `std::memory`-Typen und generische Aufrufe. Die Variablenansicht klappt Inspektionskinder für Puffer und Views auf. Diese Kinder sind schreibgeschützt, und ihre Referenzen verfallen nach Fortsetzen oder Einzelschritt. Host-Speichermetadaten werden unverändert weitergeleitet; beliebige Speicherlese-/-schreibanfragen sowie ein dedizierter Speichereditor werden nicht unterstützt.

## Aktuelle Sprachwerkzeuge und Modulquellen

Raw-Zeichenfolgen `r"..."` können sich über mehrere Zeilen erstrecken; Backslashes sind literal und das erste folgende Anführungszeichen schließt die Zeichenfolge. Hervorhebung und Vorlagenfilterung folgen diesen Regeln auch ohne Runtime. Änderungen an `.vslib`-Bibliotheken einschließlich großgeschriebener Endungen werden an den Sprachserver weitergeleitet.

Wenn der Server eine Modulumgebung und seine Quellmethode ankündigt, öffnet die Navigation `veroscript-module:`-Dokumente als schreibgeschützte Quellschnappschüsse. Identische native Pfade in verschiedenen Workspaces bleiben getrennt. Startet der Server neu oder ändert sich sein Kompilierungsschnappschuss, navigieren Sie erneut aus der besitzenden Quelldatei heraus; alte Ansichten behalten ihren vorherigen Text. Diese Ansichten bieten Quellanzeige und Syntaxhervorhebung; sie ermöglichen keine Bearbeitung und fügen keine Sprachabfragen innerhalb des Schnappschusses hinzu.

Der passende Runtime-Sprachserver erkennt die installierte Paketumgebung für jedes Skript. Öffnen Sie den Ordner mit `veroscript-project.json` und installieren sowie aktivieren Sie die vom Projekt deklarierten Pakete. Um gegen eine explizit ausgewählte Umgebung zu analysieren, setzen Sie `veroscript.lsp.environmentPath` auf deren Verzeichnis. Paketänderungen aktualisieren die Analyse, und der Sprachserver meldet Paketfehler unter **VeroScript: Show Output**. Die Analyse liest die installierte Umgebung und installiert niemals Pakete. Anwendungsspezifische native Prozessoren und DAP-Host-Fähigkeiten hängen weiterhin vom Host ab. `bindingCatalogPaths` liefert zusätzliche Deklarationsmetadaten.

Annotationsnamen folgen der `caseSensitive`-Richtlinie der Host-Definition oder des Katalogs; nur der ASCII-Namensabgleich kann Groß-/Kleinschreibung ignorieren. Das Plugin bewahrt kanonische Namen und native Signatur-Parameterbezeichner, während Argumentnamen weiterhin Groß-/Kleinschreibung beachten. Das Aktualisieren einer bestehenden `bindingCatalogPaths`-Datei lädt deren Metadaten ohne Serverneustart neu. **Organize Imports** wendet die präzisen Bearbeitungen des Servers an und bewahrt Kommentare, Raw-Zeichenfolgen, inaktive Zweige und vorhandene Zeilenenden.

## Klammerlayout und Typ-Hover

Innerhalb eines leeren Deklarations- oder Steuerblocks verschiebt Enter eine inline stehende öffnende Klammer in eine eigene Zeile und rückt den Cursor ein. Dies funktioniert auch beim Tippen von `void a{}`. Bereits auf einer eigenen Zeile stehende Klammern, Kommentare, Zeichenfolgen und mehrdeutige Initialisierer nutzen normales Enter. VS-Code-Einrückung, Zeilenenden, Rückgängigmachen und passende Mehrfachcursor bleiben erhalten; gemischte Cursorkontexte nutzen normales Enter. Vorschläge, Snippets und Inline-Vorschläge behalten ihre Enter-Bindungen. Deaktivieren Sie `veroscript.bracesOnNewLine`, um überall normales Enter beizubehalten. Dieses lokale Bearbeitungsverhalten benötigt keine Runtime und ändert die Dokumentformatierungsrichtlinie nicht. Der Hover für integrierte Typen kombiniert die lokalisierte Kategorie und den Typnamen zu einer Überschrift und bewahrt die Beschreibung.

Der Schalter ist standardmäßig aktiviert und kann in Benutzer- oder Workspace-Einstellungen geändert werden. Fortgesetzte Köpfe und Konstruktor-Initialisiererzeilen nutzen normales Enter, um ihre Deklarationseinrückung zu bewahren.

VeroScript-Dateien bieten ein kompaktes V-Symbol für helle und dunkle Designs in Tabs und Explorer. Das gewählte Datei-Symbol-Design steuert dessen Sichtbarkeit und kann ein eigenes Symbol bereitstellen; die Erweiterung ändert Ihr Design nicht.

Integrierte primitive und Container-Typen (wie `int` und `array`) verwenden dieselbe kompakte Typüberschrift. Vervollständigungsdokumentation stellt integrierte Beschreibungen und Metadaten als Fließtext dar; tatsächliche Deklarationen behalten VeroScript-Codeblöcke. Quellaliase, Überladungen, Links und Beispiele bleiben erhalten.

Integrierte Vorlagen bleiben während mit Backslash fortgesetzter Präprozessordirektiven und Zeilenkommentaren ausgeblendet und werden danach wieder aktiv. Fortgesetzte Zeilenkommentare behalten zudem ihre Kommentarhervorhebung und das normale Enter-Verhalten.

Mit unterstützenden Sprachwerkzeugen bietet die Vervollständigung im Rumpf einer Klasse oder Struktur geeignete Implementierungen geerbter virtueller Methoden und Schnittstellen-Member an. An einer leeren Einfügeposition bietet `refactor.rewrite` die passende Implementierungsaktion an. Die Erweiterung bewahrt native Signaturen, generische Ersetzungen, Einfügebereiche und bearbeitbare Snippet-Rümpfe; der Server filtert bereits implementierte, `final`- und unzugängliche Member heraus.

Re-Export-Navigation bewahrt außerdem transitive Abhängigkeitsziele und öffnet die vom besitzenden Server gelieferte schreibgeschützte Modulquelle.

## Werte und Variablenbearbeitung

Mit einer unterstützenden Runtime oder einem unterstützenden Host nutzt VS Code `presentationHint.attributes` jeder DAP-Variable, um schreibgeschützte Werte anzuzeigen, einschließlich unveränderlicher `variant`-Inspektionskinder, verschachtelter Nutzlasten und Watch-Ergebnisse. Die Erweiterung bewahrt diese Hinweise unabhängig von der Variablenbearbeitungsfähigkeit der Session. Der native Debugger setzt Schreibzugriffe durch; ein weggelassener Hinweis wird von der Erweiterung nicht unterstellt.

Exakte numerische Typen wie `std::bigint`, `std::rational` und `std::numeric::rounding_mode` behalten ihre nativen Namen in Sprachdienstergebnissen. Debugger-Werte bleiben native Anzeigezeichenfolgen ohne Umwandlung in JavaScript-Zahlen. Verwenden Sie eine passende Runtime und deren Standardbibliothek für die verfügbaren APIs.

## GUI-Begleiterweiterung

Installieren Sie die optionale [VeroScript GUI-Erweiterung](../../../../../VeroScriptGuiVSCode/Resources/Docs/User/de-DE/index.md) gemeinsam mit dieser Erweiterung für `.vswml`/`.vswcss`-Bearbeitung und explizite native Prüf-/Kompilierungs-/Vorschauaufgaben. Sie hängt von Tools-API 1 dieser Erweiterung ab. Installieren Sie passende lokale Builds zusammen. GUI-fähige Runtime/Provider sind separat; diese Erweiterung verantwortet weiterhin `.vs`, LSP und DAP.

Behalten Sie das entpackte Runtime-Verzeichnis vollständig bei, einschließlich des mitgelieferten `Vm/`-Interpretermoduls und seiner Abhängigkeiten. CLI, LSP und DAP nutzen die Standard-VM-Assembly der Runtime; die Wahl von `run.backend: "vm"` wählt eine Ausführungsrichtlinie. Verschieben oder aktualisieren Sie passende Runtime-Dateien gemeinsam und starten Sie anschließend den Sprachserver neu.

Run-, Check- und Debug-Befehle erkennen geänderte Einstiegsskripte nach dem Expandieren von Pfadvariablen und fordern zum Speichern auf, unabhängig von der aktuellen `languageId` des Editors (`TOOL-05`).

<!-- docs-navigation -->

---

[Benutzerdokumentation](../../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
