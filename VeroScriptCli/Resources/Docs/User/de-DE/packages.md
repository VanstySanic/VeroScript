# Pakete und Distribution

VeroScript verwendet getrennte Paketformate für ausführbare Anwendungen und für Bibliotheken, die von anderen Skripten importiert werden:

| Format | Zweck |
| --- | --- |
| `.vsapp` | Ausführbares Anwendungspaket. |
| `.vslib` | Binäres Bibliothekspaket für den Import durch andere Skripte. |
| `.vsbc` | Bytecode-Cache-Datei, kein Distributionspaket. |
| `.vspkg` / `.zip` | ZIP-Installationsdistribution mit Wurzeldatei `veroscript-package.json`; beide Dateiendungen ignorieren Groß-/Kleinschreibung. |

## Ein Anwendungspaket bauen

Verwenden Sie `--emit-package`, um die Ausgabedatei festzulegen:

```powershell
veroscript --emit-package DemoApp.vsapp main.vs
```

Ein Anwendungspaket enthält normalerweise sein Einstiegsmodul und dessen Modulabhängigkeiten. Führen Sie es aus mit:

```powershell
veroscript DemoApp.vsapp
```

## Ein Bibliothekspaket bauen

Eine Bibliotheksquelle sollte ihre öffentliche API explizit exportieren und stellt normalerweise keinen Anwendungseinstiegspunkt bereit:

```powershell
veroscript --emit-package DemoLibrary.vslib package_library.vs
```

Andere Skripte importieren die Bibliothek mit gewöhnlicher `import`-Syntax:

```VeroScript
import "DemoLibrary.vslib";
```

Deklarationen ohne `export` bleiben modulprivat und sind nicht Teil der Paket-API.

## Paketoptionen

| Option | Zweck |
| --- | --- |
| `--package-file <file>` | Fügt dem Paket ein Quellmodul hinzu; wiederholbar. |
| `--package-version <N>` | Legt die Paketversion fest. |
| `--strip-package-debug` | Entfernt Quelldatei- und Debug-Zeilentabelleninformationen. |
| `package inspect <package>` | Inspiziert ein `.vsapp`- oder `.vslib`-Paket. |

```powershell
veroscript package inspect DemoLibrary.vslib
```

## Quell- und Binärpakete

Importieren Sie während der Entwicklung `.vs`-Quellmodule direkt und kompilieren Sie Bibliotheken für die Auslieferung zu `.vslib`. Beide Formen nutzen dieselben Modulsichtbarkeitsregeln, ein Binärpaket muss jedoch mit der Runtime und den Bindings kompatibel bleiben, die es verwenden.

## Erweiterungspakete installieren

Der optionale Paketmanager installiert standardmäßig in das aktuelle Projektverzeichnis. `--path` wählt ein anderes Projekt; `--root` wählt das verifizierte Runtime-/Core-SDK dieser CLI, und `--root --path` wählt ein anderes verifiziertes Komponentenstammverzeichnis. Relative Pfade beziehen sich auf das Startverzeichnis des Befehls. Runtime-Pakete verwenden `Packages`; Projekt-/SDK-Pakete verwenden `.veroscript/packages`. Run/Check/Eval/REPL ermitteln zuerst ein Projekt und verwenden anschließend nur die ausführende Komponente. Es gibt weder einen Benutzerinstallationsbereich noch eine implizite Umgebungszusammenführung. AOT nutzt dieselben Selektoren im Rahmen seiner unterstützten Fähigkeiten.

Erweiterungsdistributionen verwenden Standard-ZIP-Daten mit der Endung `.vspkg` oder `.zip` (Groß-/Kleinschreibung irrelevant). `pack` erzeugt standardmäßig `<name>-<version>.vspkg`; explizite `.zip`-Ausgabe wird unterstützt. `install` und `publish` validieren denselben Archivinhalt und dieselbe Wurzeldatei `veroscript-package.json`. Das Umbenennen eines beschädigten oder ungültigen Archivs macht es nicht installierbar. Download-URLs benötigen keine Archivendung; Hashes und Offline-Cache-Wiederverwendung basieren weiterhin auf den tatsächlichen Bytes.

```sh
veroscript pack ./library
veroscript pack ./library --output ./library.zip
veroscript pack ./library --output ./library-0.1.1.vspkg
veroscript publish ./library-0.1.1.vspkg
veroscript install ./library.vspkg
veroscript install ./library.zip --path "./My App"
veroscript install ./library.vspkg --root
veroscript install ./library.vspkg --root --path "D:/VeroScript/SDK/Core/0.7.1"
veroscript --path "./My App" "./My App/main.vs"
```

[Erweiterungspakete installieren und verwalten](../../../../../VeroScriptPackageManager/Resources/Docs/User/de-DE/index.md)

<!-- docs-navigation -->

---

[Benutzerdokumentation](index.md) · [VeroScript](../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../en-US/packages.md) · [de-DE](packages.md) · [es-ES](../es-ES/packages.md) · [fr-FR](../fr-FR/packages.md) · [it-IT](../it-IT/packages.md) · [ja-JP](../ja-JP/packages.md) · [ko-KR](../ko-KR/packages.md) · [pt-BR](../pt-BR/packages.md) · [ru-RU](../ru-RU/packages.md) · [zh-CN](../zh-CN/packages.md) · [zh-TW](../zh-TW/packages.md)
