# Entwicklerdokumentation — JetBrains

Gemeinsame Editor-/Native-Verantwortlichkeiten und lokalisierte Wartung werden unter [Gemeinsame Editor-Integration](../../../../../../../../Resources/Docs/Developer/de-DE/editors.md) gepflegt.

Verwenden Sie `VeroScriptBundle` / `DynamicBundle` mit lokalisierten `.properties`-Ressourcen. Validieren Sie `MessageFormat`-Platzhalter und maskierte Apostrophe einschließlich echter Argumentersetzung, sofern die Ausführung zulässig ist.

Verwenden Sie JDK/JVM 21, Gradle 9.5.0, Kotlin 2.4.0 und das IntelliJ Platform Plugin 2.19.0. Kompilieren Sie für die optionale Rider-Vervollständigungsintegration gegen Rider 2026.1.2. Sowohl IntelliJ IDEA als auch Rider nutzen dasselbe Archiv mit Mindest-Build `261.24374.151` und oberem Zweig `262.*`. Setzen Sie `VEROSCRIPT_TEST_RUNTIME` für native Tests auf aktuell entpackte Werkzeuge; ein nicht gesetzter Wert führt zu expliziten Überspringen. Optionales `VEROSCRIPT_TEST_JIT_BACKEND` aktiviert Tests mit echter Modulauswahl. SDK-Strukturprüfungen und ein gepacktes ZIP ersetzen keine Rider-UI-Abnahme.

```sh
./gradlew test verifyPluginProjectConfiguration verifyPluginStructure buildPlugin
./gradlew verifyPlugin
```

`gradlew.bat` (Windows) · `bash ./gradlew` (Linux) · `-PlocalIdePath=/absolute/path/to/Rider`

[Standards](../../../../../../../../Resources/Docs/Standards/de-DE/GENERAL.md)

Native Regressionstests decken `std::memory`-Namensraum-/Member-Vervollständigung, Quellschreibweise, Hover, Diagnosen und unveränderte semantische Token-Deltas ab. DAP-Tests nutzen den LSP4J-Transport des Plugins, um Puffer/Views und Watches aufzuklappen, Schreibzugriffe auf Inspektionsfelder abzulehnen und Identitätserhaltung mit Referenzinvalidierung nach dem Einzelschritt zu prüfen. Metadatenzahlen bleiben Protokollzeichenfolgen; `variablesReference` ist ein opakes Handle, keine Speicheradresse.

Fordern Sie für Variablen mit Kindanzahlen begrenzte DAP-Seiten an und beenden Sie die Erweiterung bei einer kurzen Antwort. Ohne Kindanzahl rufen Sie einen vollständigen Schnappschuss ab und blättern lokal; eine Antwort mit 100 Elementen allein ist kein Nachweis für Paging-Unterstützung. Binden Sie sowohl asynchrone Antworten als auch Callbacks zwischengespeicherter Seiten an die aktuelle Pausengeneration und Knotenlebensdauer. Regressionstests decken leere Listen, 99/100/101/250 Kinder, kurze Antworten, fortgesetzte Schnappschüsse sowie ein echtes 100-Elemente-Runtime-Array ab.

Passive Debugger-Tooltips verfolgen nur Editoren im Projekt der Session. Fehler bei Fortsetzen, Einzelschritt und Pause gelten nur für die Generation des Befehls; abgelaufene Fehler beeinflussen keine neueren Stopps. Ein aktueller Pausen-Fehler wird gemeldet, ohne die Verbindung zu trennen, während ein Transportverlust die Session weiterhin unabhängig beendet. Protokoll- und Popup-Fixtures decken diese Grenzen einschließlich beider Ankunftsreihenfolgen von Pausen-Fehlerantwort und Stopp-Benachrichtigung ab.

Regressionstests für exportierte Aliase decken `export using` und `export typedef` über eine Quellfassade ab, einschließlich Vervollständigung, Ausschluss privater Aliase, Hover und Definitionsnavigation. CLI-Run/Check testen außerdem eine Fassade, die eine von derselben Runtime erstellte `.vslib` importiert. Dies sind native Protokoll-/Prozesstests, keine Rider-UI-Abnahme.

Der lokale Lexer folgt dem Core-Schlüsselwort `constexpr`. DAP-Variablen, deren `presentationHint.attributes` `readOnly` enthalten, bieten keinen Modifikator an; andere Darstellungsattribute ändern die Schreibbarkeit nicht, und Host-/Domänenfähigkeiten bestimmen weiterhin die Bearbeitbarkeit. Regressionstests decken Schlüsselwortgrenzen sowie schreibgeschützte, schreibbare und anderweitig annotierte Variablenkinder ab.

## Kompilierungserweiterungen und generierte Quellen

DAP-`stackTrace`-Frame-`column`-Werte verwenden bereits einsbasiertes UTF-16, einschließlich lokaler Dateien, positiver `sourceReference`-Schnappschüsse und aktiver Domänen. Wenn Editor-Zeilentext verfügbar ist, ändert der Client lediglich die Basis auf Null, begrenzt die Position auf diese Zeile und vermeidet das Aufspalten von Surrogatpaaren; er darf nicht erneut aus UTF-8-Bytes konvertieren. Koordinaten- und Controller-Regressionstests decken CJK-Text, Ergänzungszeichen und CRLF ab.

Debug-Quellreferenzen werden asynchron aufgelöst, bevor initiale oder seitenweise Stack-Frames angezeigt werden. Speichern Sie unveränderliche schreibgeschützte Dateien pro Verbindung nach positiver Referenz zwischen, auch wenn zusätzlich ein lokaler Pfad angegeben ist. Halten Sie Schnappschüsse außerhalb von Projektoperationen und LSP. Quellfehler bewahren den Stopp; Generationsprüfungen lehnen verspätete Stopps ab, und die Freigabe leert den Cache. Native Regressionstests decken Quell-Compiler-Importe, generierte Vervollständigung/Hover/Navigation und das Hineinspringen in generierte Rümpfe sowie importierte öffentliche Makros ab. Eigenständige Werkzeuge erkennen Quell-Compiler-Importe; native Verarbeitungsregistrierungen und `ModuleEnvironment` sind Host-API-Optionen, keine LSP-Initialisierungs-JSON-Einstellungen. Fehlgeschlagene Quellanfragen werden aus dem Cache entfernt, damit spätere Stack-Ladevorgänge es erneut versuchen können; doppelte Referenzen innerhalb derselben Stack-Seite werden nur einmal abgerufen.

Das Plugin startet einen eigenständigen LSP mit Riders Projektstammverzeichnissen. Für ausgehandelte `veroscript-module:`-Navigationsziele fordert es `veroscript/moduleSource` mit der ursprünglichen URI über die besitzende Verbindung an. Der Client validiert den Schnappschuss, bevor er eine schreibgeschützte Datei anzeigt, und schließt sie von der Dokumentensynchronisation aus. Abgelaufene Ziele erfordern eine erneute Navigation.

Der Abgleich von Annotationen verbleibt in Tooling/Core; der Client bewahrt Quellschreibweise und Server-Bezeichner. Native Regressionstests decken das Ändern der `caseSensitive`-Richtlinie einer Katalogdefinition ohne Neustart, gemischte Groß-/Kleinschreibung bei Compiler-Annotationen in LSP/DAP, Vervollständigung für `matches_name`/`case_sensitive` sowie Parameterbezeichner aufrufbarer Typen ab. Eine Domänenprotokoll-Fixture deckt außerdem ein Stopp-Ereignis ab, das vor der Attach-Antwort eintrifft, einschließlich Verfügbarkeit von Fähigkeiten und nachfolgendem Fortsetzen.

## Editor-Darstellung

Der Roh-Editor-Lexer folgt der Präprozessor-Fortsetzung von Zeilenkommentaren mit unmittelbaren Backslash-LF/CRLF-Grenzen; nachgestellter horizontaler Leerraum setzt eine Zeile nicht fort. Regressionstests decken Token-Neustarts, gekürzte Bereiche, lineare Zeichen-Leseanzahlen, Inline-GUI-Hervorhebung und Leerblock-Enter nach Kommentaren sowie abgeschlossenen Direktiven ab. Native LSP-Regressionstests decken verschachtelte aufrufbare, generische, Alias-, Array-/Map- und implizite Empfängerketten einschließlich privater Verschattung ab. DAP-Regressionstests bewahren schreibgeschützte Variant-Inspektion und Watch-Kinder, während unbeteiligte lokale Variablen bearbeitbar bleiben.

Das Dokumentationsziel nutzt den öffentlichen LSP-Transport asynchron, passt nur erkannte Markdown-Überschriften an und bewahrt Server-Signaturen und -Beschreibungen. Das native Hover-Ziel ist für diesen Deskriptor deaktiviert, um doppelte Ziele zu vermeiden. Dokumentstempel, Dateigültigkeit und Client-Zustand lehnen veraltete Ergebnisse ab; Abbruch wird weitergeleitet. Der IDE-Markdown-Renderer liefert thematisierte Codeblöcke. Debug-Wert-Popups bleiben getrennt. Nur erkannte lokalisierte Metadaten integrierter Typen, die an native Typkategorien gebunden sind, werden über alle Ergebnisabschnitte des Servers hinweg zusammengeführt; Quellaliase und eingezäunte Beispiele behalten ihren Inhalt.

Der Enter-Delegat führt genau eine Ersetzung innerhalb des IDE-Befehls aus, bewahrt Rückgängigmachen und nutzt die Projekteinrückung. Lexer-Prüfungen schließen Kommentare und Zeichenfolgen aus; Direktiven, fortgesetzte Köpfe, Auswahlen, mehrere Carets sowie Analysen jenseits der ersten 1 MiB einschließlich des Rests der aktuellen Zeile fallen auf normales Enter zurück. Die Projekt-Klammer-Einstellung startet den LSP nicht neu. Voll-/Bereichsformatierung und Diagnosen bleiben servergesteuert. Tests decken Darstellung, asynchrone Ergebnisinvalidierung, Caret-Platzierung, Rückgängigmachen und native Diagnosen von unvollständigen bis vollständigen Funktionen ab. Die Rider-UI-Abnahme bleibt ein gesonderter Schritt.

## Kontextkonfiguration

Kontext-Producer akzeptieren gespeicherte lokale Dateien und normalisieren ihre geerbte Vorlage
auf Run/Check. Sie leeren reine Attach-Felder sowie bei Check Skriptargumente,
Eingabe und JIT-Pfade, während kompatible Arbeitsverzeichnis-, Umgebungs- und Compiler-Einstellungen
erhalten bleiben. Check übergibt stets `--backend=vm`, ohne die gespeicherte Run-Backend-Einstellung
zu ändern. Die Konfigurationsvalidierung leitet IDE-Abbrüche unverändert weiter, anstatt
sie als Konfigurationsfehler anzuzeigen.

<a id="rider-platform-sdk"></a>

Wenn `localIdePath` fehlt, lösen beide Rider-Projekte das Multi-OS-SDK-Archiv über `rider(platformVersion) { useInstaller = false }` auf; ein Plattform-Installer ist kein Entwicklungs-SDK. `-PlocalIdePath=<directory>` wählt stattdessen eine vorhandene lokale IDE aus. Behalten Sie die oben festgelegten Anforderungen an Rider-/Build-Zweig, Plugin-Abhängigkeit und JDK bei und qualifizieren Sie jedes Zielbetriebssystem getrennt.

## Protokoll für vorbereitete Hosts

Die zusätzlichen Konfigurationsmodi `preparedLaunch` und `preparedProgramAttach` bewahren die bisherigen Werte und Standards von `run`/`check`/`attach`. Beide nutzen TCP-Host-Eigentümerschaft. Nachdem `initialize` explizit die passende boolesche Fähigkeit zurückgegeben hat, senden Sie ausschließlich `launchMode: "prepared"` oder `attachMode: "program"` sowie exakt `ownerId` und `programId`. Erben Sie für diese Ziele weder Projektsemantik noch lösen Sie lokale Werkzeuge auf oder speichern Dokumente. Eine fehlende, `false`, nicht-boolesche oder abweichende vorbereitete Fähigkeit lehnt die Operation vor jeder Zielanfrage ab. Ein Fallback auf reguläres Laden ist nicht zulässig.

Parsen Sie native Metadaten für beide Zielantworten. `veroscriptHostId` muss mit dem angeforderten Eigentümer übereinstimmen, `veroscriptProgramId` muss mit dem Programm übereinstimmen, und eine nicht leere Domänen-ID ist erforderlich. Bewahren Sie opake Revisionen. Fähigkeitsgesteuerte Operationen, frühe Stopps, Abbruch und Abbau folgen Domänen-Sessions; `disconnect` verwendet standardmäßig `terminateDebuggee=false`. Registrieren Sie `veroscriptCoroutine` einmalig und konsumieren Sie Aktivitätsbenachrichtigungen, ohne Pausengeneration oder Frame-Auswahl zu verändern. Protokoll-Regressionstests decken die Fähigkeitsmatrix, Identitätsfehler, eingeschränkte Argumente, Abbruch und bisheriges Verhalten ab. Reine Protokoll-Fixtures führen keine VM aus. Qualifizieren Sie das verteilte Plugin und die tatsächliche Runtime getrennt; ändern Sie die verifizierte Runtime-Basislinie erst, nachdem der passende formale Kandidat bestanden hat.

<!-- docs-navigation -->

---

[Entwicklerdokumentation](../../../../../../../../Resources/Docs/Developer/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
