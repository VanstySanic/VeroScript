# VeroScript-Tutorials

Diese Seiten sind nach konkreten Aufgaben gegliedert. Jedes Tutorial beginnt mit einem kleinen Ziel, erweitert das Programm Schritt für Schritt und schließt mit Übungen ab. Für Sprachregeln und vollständige API-Details nutzen Sie die [Dokumentation](../../User/de-DE/index.md).

## Bevor Sie beginnen

Sie benötigen:

1. Das VeroScript-Befehlszeilenwerkzeug, verfügbar über `veroscript --version`.
2. Ein Arbeitsverzeichnis für Skriptdateien.
3. Einen Editor, der reine Textdateien speichern kann.

Codeblock-Kennzeichnungen geben Sprache oder Shell an. Führen Sie `powershell`-Befehle in PowerShell und `sh`/`bash`-Befehle in der entsprechenden Shell aus; passen Sie Pfade an Ihr Betriebssystem an. `text`-Blöcke zeigen die erwartete Ausgabe. Vollständige Programme verwenden in der Regel `int main` und einen expliziten Exit-Status; `void main` bleibt für kurze Beispiele gültig, die keinen Status zurückgeben müssen.

`--check` validiert das Programm, ohne `main` der Anwendung aufzurufen. Aktivierte [Skript-Kompilierungserweiterungen](../../../../VeroScript/Resources/Docs/User/de-DE/standard-library/compiler.md) können dennoch unter den Grenzen und Fähigkeitsrichtlinien des Compilers ausgeführt werden.

## Empfohlener Lernpfad

### Stufe 1: Erstes Skript ausführen

- [01: Ihr erstes Skript](getting-started/01-first-script.md)
- [02: Prüfen, Ausführen und Lesen von Argumenten](getting-started/02-cli-and-arguments.md)

### Stufe 2: Das Sprachgerüst kennenlernen

- [03: Werte, Bedingungen und Schleifen](language/03-values-and-control-flow.md)
- [04: Funktionen und Sammlungen](language/04-functions-and-collections.md)
- [05: Structs, Klassen und Schnittstellen](language/05-structs-classes-and-interfaces.md)
- [06: Referenzen, Referenzrückgaben und Lambda-Captures](language/06-references-and-captures.md)
- [07: Module, Importe und der Präprozessor](language/07-modules-and-preprocessor.md)

### Stufe 3: Nützliche Programme erstellen

- [08: Zeichenketten, Dateien und Pfade](standard-library/08-strings-files-and-paths.md)
- [09: Nebenläufigkeit und Ereignisse](standard-library/09-concurrency-and-events.md)
- [20: Ein Binärpaket lesen und kopieren](standard-library/20-managed-memory.md)
- [22: Anwendungstext formatieren und einen Schnappschuss behalten](standard-library/22-application-i18n.md)

### Stufe 4: Ausliefern und integrieren

- [10: Pakete erstellen und eine Anwendung verteilen](toolchain/10-packages-and-distribution.md)
- [11: Debugging und AOT-Generierung](toolchain/11-debugging-and-aot.md)
- [12: Host-Bindungen und Skriptintegration](advanced/12-host-bindings.md)
- [13: Laufzeitreflexion](advanced/13-reflection.md)
- [16: Interaktive Eingabe im WebAssembly-SDK](toolchain/16-web-interactive-input.md)
- [17: Optionale Werte, schwache Referenzen und geteilte Struct-Handles](advanced/17-value-utility-types.md)
- [18: C++-Toolchain-Module auswählen und nutzen](cpp/index.md)
- [Python-Quellwerkzeuge](python/index.md)
- [C#-Quellwerkzeuge](csharp/index.md)
- [Tooling-Workflow: Editor und Debugger verbinden](toolchain/17-tooling-workflow.md)
- [19: Ein Skript in einer mobilen Anwendung ausführen](toolchain/19-mobile-embedding.md)
- [21: Ein lokales Erweiterungspaket installieren](toolchain/21-package-manager.md)
- [23: Eine Bibliothek und Anwendung erstellen](toolchain/23-application-build.md)
- [24: Sammlungen, Navigation und Dialoge](toolchain/24-gui-collections.md)

### Stufe 5: Ein Projekt standardisieren

- [14: Den Standardnamensraum `std` verwenden](advanced/14-standard-namespace.md)
- [15: Arbeitsbereich und Diagnose-Lokalisierung konfigurieren](toolchain/15-workspace-and-localization.md)

## So nutzen Sie diese Tutorials

Arbeiten Sie die ersten beiden Stufen der Reihe nach durch. Die Tutorials in Stufe 3 sind aufgabenorientiert und können nach Bedarf ausgewählt werden; Stufe 4 richtet sich an Skripte, die ausgeliefert oder eingebettet werden sollen.

Jedes Tutorial kann eigenständig gelesen werden, aber überspringen Sie `--check` nicht: Es findet Syntax-, Typ- und Importprobleme vor der Ausführung. Bearbeiten Sie die Übungen, auch wenn die Änderung klein ist; eine angepasste Eingabe oder ein zusätzlicher Zweig genügt, um das Verständnis des Beispiels zu überprüfen.

## Referenzen

- [Sprachgrundlagen](../../../../VeroScript/Resources/Docs/User/de-DE/language-basics/index.md): Syntax und Semantik.
- [Referenz der Standardbibliothek](../../../../VeroScript/Resources/Docs/User/de-DE/standard-library/index.md): Funktionssignaturen und Grenzen.
- [Toolchain](../../User/de-DE/toolchain/index.md): CLI, Pakete, Debugging und Host-Integration.
- [Index ausführbarer Beispiele](../../../../VeroScript/Resources/Docs/User/de-DE/examples.md): die verteilten Beispiele nach Themen gruppiert.

<!-- docs-navigation -->

---

[Tutorials](index.md)

Sprache: [en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
