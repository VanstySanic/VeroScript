# Technische Dokumentation der VeroScript-CLI

`VeroScriptCli` ist eine schlanke Prozessschicht. Sie stellt die Einstiegspunkte `veroscript`, `veroscript-lsp` und `veroscript-dap` bereit, ohne Compiler, VM, C++-Einbettungs-API oder Sprachdienst-Semantik neu zu implementieren.

## Prozessverantwortlichkeiten

Die CLI verantwortet Argument-Parsing, Befehlsverteilung, Prozess-Streams, REPL- und Watch-Orchestrierung, Quell-/Dateiauswahl, Umgebungs- und SDK-Asset-Suche, Exit-Code-Richtlinien sowie die Prozess-Einstiegspunkte für LSP und DAP. Core, C++-Session, AOT und Tooling bleiben die maßgebliche Quelle des Sprachverhaltens.

Befehlsoptionen, Unterbefehlsnamen, Umgebungsvariablen, Exit-Codes, Diagnose-IDs und Ausgabeformate sind Kompatibilitätsschnittstellen. Sie dürfen nicht allein zur sprachlichen Verbesserung übersetzt oder verändert werden.

## Laufzeit-Assets

Eigenständige Prozesse müssen die versionsgleiche Standardbibliothek und die Lokalisierungskataloge auffinden. Die Asset-Auflösung muss verschiebbar (relocatable) bleiben und darf nicht stillschweigend veraltete Kopien aus Build-Verzeichnissen verwenden. Ein fehlendes oder inkompatibles Asset ist ein Start-/Konfigurationsfehler, kein Fallback auf eine leere Sprache.

## Protokoll-Einstiegspunkte

Die Einstiegspunkte für LSP und DAP delegieren das Protokollverhalten an `VeroScriptTooling`. Die CLI muss Stream-Framing, Anfragereihenfolge, Abbruchsteuerung, Trennung von stderr/stdout sowie das von diesen Diensten erwartete Prozessbeendungsverhalten bewahren.

## Befehls- und Asset-Details

Der reguläre Einstiegspunkt verteilt Kompilierungs-, Prüf-, Ausführungs- und Paketoperationen; REPL- und Watch-Prozesse ergänzen die interaktive Quell- und Dateiänderungs-Orchestrierung. `VeroScriptLspMain` und `VeroScriptDapMain` sind reine Protokoll-Prozesseinstiegspunkte und delegieren das Sprachverhalten an `VeroScriptTooling`. Die CLI darf keine zweite Implementierung von Session, Debugger oder Workspace-Zustand anlegen.

Der Pfad-Resolver der CLI muss die Unterscheidung zwischen Quellstamm, SDK-Stamm, `bin`-Verzeichnis, Standardbibliotheksverzeichnis und Lokalisierungsverzeichnis wahren. Eine gefundene ausführbare Datei und ihre Assets müssen aus einer kompatiblen Installation stammen; Umgebungsvariablen- und `PATH`-Fallbacks dienen der Auffindung, nicht dem Mischen von Versionen.

## Detailseiten

- [CLI-Prozess- und Asset-Vertrag](process-and-assets.md)

## Maßgebliche Quellen

Verwenden Sie `Private/`, das CLI-CMake-Target, Prozesstests, öffentliche Tooling-APIs sowie Paketierungs-/SDK-Smoke-Tests. Aktualisieren Sie dieses Dokument bei Änderungen an Befehlsverteilung, Asset-Suche, Stream-Verhalten, Umgebungsvariablen, Exit-Codes oder LSP-/DAP-Prozessgrenzen.

## Projektinitialisierung

`Private/VeroScriptCliProject.cpp` implementiert `project init` als lokale C++17-Dateierstellung, ohne Paketumgebungen zu laden oder eine Kompilierung anzustoßen. Es nutzt exklusive Dateierstellung, um bestehende Dateien bei nebenläufigen Aufrufen zu schützen, und reserviert den Befehl `project` in der nativen CLI-Registry. Der Prozesstest `VeroScriptProjectInitCliTests` deckt Pfade, wiederholte Ausführung, Konflikte, gleichzeitige Erstellung und Fehlerbehebung bei Schreibfehlern ab. Er wird nur für native Builds registriert; sind Build-Dienste vorhanden, baut und startet er zusätzlich die erzeugte Anwendung sowie das dokumentierte Projektbeispiel. Halten Sie die Projekt-/Build-Vorlagen an ihren bestehenden `0.1.1`-Schemas ausgerichtet; die Initialisierung erzeugt weder Abhängigkeits-Locks noch Installationszustände.
Die UTF-8-Pfadkonvertierung unterstützt sowohl C++17 als auch C++20; der Paketierungs-CMake-Regressionstest kompiliert den eigenständigen Initialisierer in beiden Modi mit Warnungen als Fehlern.

<!-- docs-navigation -->

---

[Entwicklerdokumentation](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/de-DE/index.md)

Sprache: [en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
