# Python AOT und Paketierung

## Eigenständiger Emitter

`VeroScriptPythonAot` erzeugt ein lesbares Python-Modul, das seine kleine
Kompatibilitäts-Laufzeit enthält und weder die VeroScript-VM noch die
Interop-Bibliothek oder die CPython-Erweiterung lädt. Der Steuerungs-Wrapper
kann eine vom Benutzer bereitgestellte CLI über einen ausführbaren Pfad, ein
SDK-Stammverzeichnis, ein `bin`-Verzeichnis, Umgebungsvariablen oder `PATH`
auffinden.

SDK-Aufrufe mit `FCodegenOptions` übernehmen Annotationsdefinitionen aus
`Bindings` in die Verarbeitung, einschließlich der `CaseSensitive`-Namensregeln.
Reine Annotationsmetadaten fügen keine Laufzeitabhängigkeit hinzu;
Host-Funktionen und -Typen zur Laufzeit werden nicht unterstützt.

## Bundle-Vertrag

Der Bundle-Modus schreibt `__main__.py`, `__init__.py`,
`_veroscript_runtime.py`, `_veroscript_program.py` und
`python-aot.manifest.json`. Der vollständige Importgraph wird als ein Programm
geprüft. Dateien werden vor dem Ersetzen zwischengespeichert; ein Ersetzen ist
nur für ein leeres reguläres Verzeichnis oder ein Verzeichnis mit einem
strukturell gültigen VeroScript-Manifest ohne fremde Inhalte zulässig; erkannte
Interpreter-`__pycache__`-Dateien werden als generierter Inhalt toleriert.

Abschließende symbolische Links und Windows-Junctions werden abgelehnt. Während
des Commits wird das alte Verzeichnis beiseitegeschoben, sodass der Ausgabepfad
kurzzeitig fehlen kann. Ein fehlgeschlagener Commit versucht, es wiederherzustellen.

## Distributionsvertrag

Wheel und Quellverteilung enthalten die versionsgleiche native Erweiterung, die
Interop-Bibliothek, Python-Quellen, Typinformationen, die Standardbibliothek und
Sprachkataloge. `VeroScriptVersion.h`, Paketmetadaten und die importierte
Laufzeitversion müssen übereinstimmen. Die Release-Validierung prüft die
unterstützte CPython- und Plattformmatrix, die Typoberfläche des installierten
Pakets sowie den Neuaufbau aus der Quellverteilung.

Die eigenständige Python-Laufzeit bildet mathematische Definitionsbereichs- und
Überlauffälle auf Core-Gleitkommaergebnisse ab, statt Python-`ValueError` oder
`OverflowError` durchzureichen: Logarithmen von Null ergeben negativ unendlich,
Potenzüberlauf bewahrt den Fall ungerader ganzzahliger Vorzeichen und
floor/ceil/trunc bewahren das vorzeichenbehaftete Null-Ergebnis. Von Python und
C# generierter NaN-Text folgt der Zielplattform, einschließlich der
Darwin-Schreibweise. Halten Sie diese Emitter-Details in Backend-Regressionstests
fest; die öffentlichen Prüfungen auf endliche Ergebnisse gehören zu [Math](../../../../../../../VeroScript/Resources/Docs/User/de-DE/standard-library/math.md#floating-results).

<!-- docs-navigation -->

---

[Entwicklerdokumentation](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/de-DE/index.md)

Sprache: [en-US](../en-US/aot-and-packaging.md) · [de-DE](aot-and-packaging.md) · [es-ES](../es-ES/aot-and-packaging.md) · [fr-FR](../fr-FR/aot-and-packaging.md) · [it-IT](../it-IT/aot-and-packaging.md) · [ja-JP](../ja-JP/aot-and-packaging.md) · [ko-KR](../ko-KR/aot-and-packaging.md) · [pt-BR](../pt-BR/aot-and-packaging.md) · [ru-RU](../ru-RU/aot-and-packaging.md) · [zh-CN](../zh-CN/aot-and-packaging.md) · [zh-TW](../zh-TW/aot-and-packaging.md)
