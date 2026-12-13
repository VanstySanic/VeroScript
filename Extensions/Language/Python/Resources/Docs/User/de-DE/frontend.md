# Python-Frontend

`VeroScriptPythonFrontend` ist das statische Deklarations-Frontend, das vom
Python-Binding-Generator und vom Python-zu-VeroScript-Transpiler gemeinsam
genutzt wird. Es parst typisierten Python-Quelltext, ohne das Eingabemodul zu
importieren oder auszuführen, und erzeugt ein stabiles, von VeroScript
verwaltetes Deklarationsmodell.

## Grenze und unterstützte Oberfläche

Das Frontend erfasst Quellpositionen, Modul- und Importinformationen, typisierte
Funktionen, Klassen, Dataclasses, Ganzzahl-Enums, annotierte Felder, Parameter,
Dekoratoren, Dokumentation und normalisierte Typannotationen. Außerdem bewahrt
es qualifizierte Namen und das projektrelative Modullayout.

Die akzeptierte Eingabe ist bewusst enger als Python. Top-Level-Ausführung,
nicht unterstützte ausführbare Anweisungen, verschachtelte Anweisungen in
Klassenrümpfen, dynamische oder unaufgelöste Typen sowie Konstrukte, deren
Semantik von den nachgelagerten VeroScript-Werkzeugen nicht abgebildet werden
kann, erzeugen Diagnosen. Die Eingabe wird niemals importiert, sodass das
Parsen keine Nebeneffekte in der Anwendung hat.

## Einzeldatei-Befehl

```powershell
python -m veroscript_python_frontend input.py -o input.python-ast.json
```

Verwenden Sie `--module-name`, wenn der logische Modulname der Quelldatei
explizit angegeben werden muss. `--lang` wählt die Diagnosesprache aus und
`--version` gibt die Werkzeugversion aus. Die Ausgabe ist UTF-8 und wird erst
ersetzt, nachdem das Parsen erfolgreich war.

## Projektbefehl

```powershell
python -m veroscript_python_frontend package/models.py package/service.py `
  --project-root . --output-dir generated/frontend
```

Der Projektmodus parst alle Eingaben als eine gemeinsame Deklarationsmenge,
bewahrt das Paketlayout, löst dateiübergreifende Deklarationen auf und schreibt
eine `*.python-ast.json` pro Eingabe sowie `frontend.manifest.json`. Doppelte
Eingaben, doppelte Modulnamen und Dateien außerhalb von `--project-root`
schlagen fehl, bevor irgendeine Ausgabe ersetzt wird. `--output-dir` kann nicht
mit `-o` oder `--module-name` kombiniert werden.

## Bibliotheksgrenze

Die Python-API stellt `parse_source`, `parse_file` und `parse_files` zusammen
mit Deklarations- und Diagnosedatensätzen bereit. Verwenden Sie das Frontend,
wenn ein anderes Werkzeug Struktur benötigt; verwenden Sie BindGen, wenn das
Ergebnis ein Host-Binding-Katalog werden soll, oder den Transpiler, wenn der
Quelltext selbst zu VeroScript werden soll.

Diagnosen bewahren Quellpositionen und stabile Diagnosecodes. Die Lokalisierung
verwendet die VeroScript-Kataloge, sofern verfügbar, und fällt auf maßgeblichen
englischen Text zurück.

## Diagnose-Fallback

Verwenden Sie `--lang`, um die Diagnosesprache zu wählen; es überschreibt
`VERO_LANG` und das Systemgebietsschema. Fehlende oder unbrauchbare übersetzte
Meldungen fallen auf Englisch zurück. Diagnosecodes und Quellpositionen bleiben
in jeder Sprache identisch.

`--lang` gilt für Werkzeugmeldungen aus den VeroScript-Katalogen. Es übersetzt
weder `argparse`-Hilfetexte noch Fehler des Argument-Parsers oder Texte, die von
Python, dem Betriebssystem oder einem externen Compiler weitergeleitet werden;
diese behalten ihr eigenes Sprachverhalten bei.

<!-- docs-navigation -->

---

[Benutzerdokumentation](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../en-US/frontend.md) · [de-DE](frontend.md) · [es-ES](../es-ES/frontend.md) · [fr-FR](../fr-FR/frontend.md) · [it-IT](../it-IT/frontend.md) · [ja-JP](../ja-JP/frontend.md) · [ko-KR](../ko-KR/frontend.md) · [pt-BR](../pt-BR/frontend.md) · [ru-RU](../ru-RU/frontend.md) · [zh-CN](../zh-CN/frontend.md) · [zh-TW](../zh-TW/frontend.md)
