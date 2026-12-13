# Entwicklung des JetBrains-GUI-Add-ons

## Eigentümerschaft und Abhängigkeit

Der [Plugin-Deskriptor](../../../META-INF/plugin.xml) definiert die Plugin-Identität und die erforderliche Abhängigkeit vom Basis-Plugin. Das VeroScript-Basisprojekt liefert Runtime-Auflösung, Compiler-Einstellungen und lexikalische VS-Hervorhebung; seine Klassen werden nicht neu verpackt. Die [Gradle-Projektabhängigkeit `localPlugin`](https://plugins.jetbrains.com/docs/intellij/tools-intellij-platform-gradle-plugin-dependencies-extension.html#local-plugin) stellt Integration für Entwicklung, Tests und IDE-Sandbox bereit. Die beiden Installations-ZIPs bleiben getrennt.

Verwenden Sie JDK/JVM 21, Gradle 9.5.0, Kotlin 2.4.0 und das IntelliJ Platform Gradle Plugin
2.19.0. SDK: Rider 2026.1.2, Mindest-Build `261.24374.151`, oberer Zweig
`262.*`. Andere Zweige erfordern eine eigene Verifizierung. Es werden keine nativen ausführbaren Dateien oder
Provider gebündelt. Die Root-MIT-Lizenz ist als `META-INF/LICENSE` enthalten;
Gradle-Wrapper-Hinweise liegen in `Resources/Licenses`.

## Design und Verträge

`gui-compile` erzeugt den standardmäßigen `.vsapp`-Anwendungscontainer. Prüfen und Vorschau
übergeben ihn an die native CLI, die den Container und Core-Bytecode liest.
Verwenden Sie passende Runtime, VM-Bibliotheken und GUI-Provider gemeinsam.

- `language/`: eigenständige, Groß-/Kleinschreibung beachtende Markup-/Style-Lexer und flaches PSI;
  keine XML-Namensraumprüfungen oder Browser-CSS-Semantik. Geschichtete Hervorhebung
  nutzt den Basis-VS-Lexer für Inline-Skripte und den GUI-Lexer für Inline-Styles wieder.
- `GuiMarkupModel`: pro Datei zwischengespeicherte Strukturdaten für Vervollständigung, Quellreferenzen
  und Dokumentation. Es führt keine Typprüfung durch. Während der Bearbeitung werden weder
  rekursive Workspace-Scans noch automatische native Prüfungen oder Vorschauen gestartet.
  Eingabehilfen werden oberhalb von 1 MiB sowie bei mehreren Carets übersprungen.
- `Resources/Catalog/gui.json`: integrierte Vorschläge aus GUI-Quellmetadaten.
  Regenerieren Sie die Datei mit `python Resources/Tools/update-catalog.py` und prüfen Sie den Diff.
  Quell-Hashes decken Abweichungen auf; dieser Katalog ist kein Ersatz für `FGuiSchema`.
  Unbekannte benutzerdefinierte Schemata werden durch das native Werkzeug validiert und niemals anhand
  dieser endlichen Liste abgelehnt. Bewahren Sie Original-/Mark-Schreibweisen sowie geerbte Bindungen und Ereignisse.
  Die Extraktion folgt lokalen Importen aus `VeroScriptGui.vs`, einschließlich transitiver
  Hilfsdateien. Weggelassene Mark-Werte verwenden Deklarationsnamen. Klassengrenzen und
  maskierte Kommentare/Literale halten die Metadaten jeder Deklaration unabhängig.
  Katalogschema 2 bewahrt den `qualifiedName` jeder Deklaration einschließlich
  `VS::Gui::Internal`-Bereichen. Suche und Widget-Dokumentation verwenden diesen Namen;
  Blattnamen und Mark-Aliase bleiben verfügbar. Generieren und verpacken Sie den Katalog
  gemeinsam mit seinem Konsumenten.
- `run/`: erbt Basis-Runtime-, Sprach- und Compiler-Einstellungen und löst anschließend jeden Pfad
  gegen seinen Ursprung auf. Die CLI-Reihenfolge lautet: globale Compiler-/Umgebungsoptionen einschließlich
  `--path`, GUI-Backend-Optionen, `gui-*`-Aufgabe, Aufgabenoptionen, danach `--` und
  Vorschau-Skriptargumente. Bewahren Sie wiederholte `--asset`-Optionen und `int64`-Frame-Grenzen.
- Prüfen/Kompilieren führen keine Skriptinitialisierung aus. Die Vorschau besitzt genau einen nativen Prozess;
  Riders Prozess-Handler liefert Stopp/Beendigung. Backend-IDs sind optional.
  Es gibt keinen GUI-bewussten DAP-Startadapter. Das Anhängen an bestehende vorbereitete Hosts liegt
  in der Verantwortung des Basis-Plugins. Datei-/Zeilen-Konsolenlinks interpretieren
  native ML-Codepoint-Spalten nicht als UTF-16-Offsets um.

Die Metadatenextraktion akzeptiert Sprach-Leerraum zwischen `@` und Annotationsnamen, einschließlich `@GuiWidget` und `@ GuiWidget`, mit denselben Eigenschafts-/Ereignis- und Vererbungsergebnissen. Änderungen an Quell-Hashes erfordern weiterhin eine Aktualisierung und Prüfung des Katalogs, auch wenn sich die exponierten Typen nicht ändern.

## Verifizierung und Release

Editor-Invarianten: Jeder Lexer besitzt seine Sprachtokens und respektiert begrenzte Scan-Bereiche, einschließlich unvollständiger Schlussmarkierungen. Inline-Rümpfe enden an der nächsten Raw-/CDATA-Grenze, ohne wiederholt die restliche Datei zu durchsuchen. Ein Regressionstest auf die Anzahl der Quell-Lesezugriffe sichert lineares Scannen unabhängig von der Maschinengeschwindigkeit ab.
Die Vervollständigung konsumiert `=`/`:`-Commits,
bewahrt vorhandene Werte und ersetzt bei Tab den gesamten Namen. Einfache lokale `src`-Referenzen
verwenden `GuiStringLiteralManipulator` für Umbenennungen und Pfadbearbeitungen; eingefügtes
Markup wird maskiert und unvollständige Anführungszeichen bleiben erhalten. Entity-maskierte Pfade bleiben außerhalb der lokalen
Navigation. Nativ-absolute Pfade werden ab dem Betriebssystem-Stammverzeichnis aufgelöst und mit dem
vollständigen nativen Präfix neu gebunden statt mit SDK-Projektstamm-Semantik. Relative Pfade
behalten ihren Kontext der deklarierenden Datei bei. Die SDK-Projektstamm-Pfadkonvertierung ist deaktiviert.
Normalisieren Sie ausschließlich native Trennzeichen und bewahren Sie literale POSIX-Backslashes. Die Referenzdekodierung
behält `?`-Zeichen in Dateinamen sowie die macOS-NFC-Normalisierung des SDK bei.
Relatives Neubinden bewahrt das SDK-Verhalten: Wenn kein relativer Pfad gebildet werden kann, bleibt der
Referenztext unverändert. Verschiebungen über Volumes/Dateisysteme hinweg erfordern eine gesonderte
Prüfung und Abnahme; sie werden nicht als automatische Migrationsunterstützung zugesichert.
Dokumentationsziele lehnen bearbeitete Schnappschüsse ab; Style-Dokumentation
ist auf Eigenschafts-Tokens beschränkt. Kontextaktionen löschen inkompatible Aufgaben-/Einstiegsvorlagenoptionen
und bewahren anwendbare benutzerdefinierte Ausgaben. Der statische Prüfer
untersucht eigene Eingaben statt Gradle-SDK-Caches oder Sandboxes.

Aus diesem Modulverzeichnis heraus:

```sh
python -B Resources/Tests/test_catalog.py
python -B Resources/Tools/check-static.py
./gradlew :test :verifyPluginProjectConfiguration :verifyPluginStructure :buildPlugin
./gradlew :veroscript:buildPlugin
./gradlew :verifyPlugin
```

Windows: `gradlew.bat`; POSIX: bei Bedarf `bash ./gradlew`. Ein installiertes SDK kann
mit `-PlocalIdePath=/absolute/path/to/Rider` ausgewählt werden. Root-Task-Pfade verhindern
eine unbeabsichtigte Auswahl aller benachbarten Test-Tasks. Ausgaben sind separate
`VeroScriptGuiJetBrains-0.7.1.zip`- und Basis-Plugin-ZIPs. Der aggregierte IDE-Paketierer
registriert GuiJetBrains eigenständig, baut sein Basis-Plugin und verifiziert beide
lokalen ZIPs gemeinsam gegen ihre jeweiligen Versionen. Die obigen Befehle bleiben
für eigenständige Entwicklungsbuilds verfügbar.

Solange das Basis-Plugin unveröffentlicht ist, kann `:verifyPlugin` allein seine
erforderliche Abhängigkeit nicht über den Marketplace auflösen. Validieren Sie beide ZIPs gemeinsam mit der offiziellen
Plugin-Verifier-CLI: Schreiben Sie deren absolute Pfade auf getrennte Zeilen in `plugins.txt`
und führen Sie dann den folgenden Befehl aus. Dadurch wird das lokale Basis-Plugin für die Abhängigkeitsauflösung
bereitgestellt; prüfen Sie beide gemeldeten Ergebnisse vor der Veröffentlichung.

```sh
java -jar /absolute/path/to/verifier-cli.jar check-plugin @/absolute/path/to/plugins.txt /absolute/path/to/Rider
```

Tests decken Lexer-Neustarts und unvollständige Bearbeitungen, Katalogvererbung/-Style-Einschränkungen,
portable Pfadursprünge, Frame-/Einstiegsvalidierung, CLI-Optionsreihenfolge,
Argumenttrennung, Assets, Überschreibungen, Persistenz, Registrierung und alle registrierten Sprachpakete ab.
SDK-Fixture-Tests ersetzen keine tatsächliche Rider-Abnahme. Testen Sie echte GUI-fähige
Runtime-Aufgaben für Prüfen/Kompilieren/Vorschau mit ML/VS/Artefakten, Verschiebung, installierten Providern,
Pfaden mit Leerzeichen/Nicht-ASCII-Zeichen, Abbruch/Stopp sowie nativen Fehlerlinks auf jedem Zielbetriebssystem.
Bestätigen Sie Inline-Hervorhebung, Vervollständigung/Erstauswahl, Anführungszeichen/Tags, `src`-Navigation
und reguläres `.vs`-Verhalten mit beiden installierten Plugins.

Siehe [Wartung der Editor-Integration](../../../../../../../../Resources/Docs/Developer/de-DE/editors.md#acceptance-evidence).

Editor-Fixtures initialisieren normale Rider-Ordnerlösungen über ein nur für Tests
gebündeltes SDK-Modul und nutzen echte lokale Dateien. ReSharper ist nur in der
Test-JVM deaktiviert; der SDK-Schutz vor Einstellungsbeschädigung nutzt Riders initialisierte Standardwerte.

Interaktive Rider-UI, Vorschau/Stopp mit echtem Fenster, Verschiebung, andere Betriebssysteme
und echte Host-Integration erfordern weiterhin eine gesonderte Abnahme. Diese
Ergebnisse gelten für die getestete Umgebung und decken diese verbleibenden Fälle nicht ab.

Pflegen Sie lokalisierte UI-Pakete und parallele Benutzer-/Entwicklersprachen gemeinsam. Das Modulmanifest
ist im gemeinsamen Katalog registriert; führen Sie bei Dokumentationsänderungen Prüfungen zur
Dokumentationsveröffentlichung aus.

[Benutzerhandbuch](../../User/de-DE/index.md) ·
[Standards](../../../../../../../../Resources/Docs/Standards/de-DE/GENERAL.md)

## Aufruf von Prüfen/Backen und gespeicherte Pfade

`GuiCommand.arguments()` stellt für `check` und `compile` `--backend=vm` voran, bevor `--path` eine Paketumgebung vorbereiten kann, sodass die JIT-Ausführungsauswahl für diese Aufgaben unterdrückt wird. Die Vorschau gibt weder eine Ausführungs-Backend-Überschreibung noch eine JIT-Überschreibung aus und behält die nativen Standardwerte bei. GUI-Backend-Felder bleiben getrennte Dienstauswahlen. `GuiCommand.persist()` wandelt in projektrelativ gespeicherten Pfaden ausschließlich `java.io.File.separatorChar` in `/` um; bewahren Sie literale Backslashes in POSIX-Dateinamen. Behalten Sie Regressionstests für Optionsreihenfolge, weggelassene/auto/none/benutzerdefinierte Provider nach der Einstellungspersistenz sowie Round-Trips nativer Dateinamen bei. Verifizieren Sie das Pfadverhalten auf jedem Zielbetriebssystem; Windows-Ergebnisse validieren kein POSIX-Verhalten.

[Rider-SDK](../../../../../VeroScriptJetBrains/Resources/Docs/Developer/de-DE/index.md#rider-platform-sdk)

<!-- docs-navigation -->

---

[Entwicklerdokumentation](../../../../../../../../Resources/Docs/Developer/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
