# Python-Transpiler

`VeroScriptPythonTranspiler` konvertiert eine strenge, statisch typisierte
Python-3.11-Teilmenge in VeroScript-Quelltext. Er teilt sich die
Deklarationsanalyse mit `VeroScriptPythonFrontend` und ist unabhängig vom
Python-Laufzeit-Binding sowie vom VeroScript-zu-Python-AOT-Backend.

## Unterstützte Teilmenge

Die aktuelle Teilmenge umfasst typisierte Funktionen, gewöhnliche Klassen,
Ganzzahl-Enums, annotierte Felder und lokale Variablen, Konstruktoren und
Methoden, Skalar- und Containerliterale, Aufrufe, Zuweisungen, Bedingungen,
`while`-Schleifen sowie gewöhnliche Ausdrücke. Gewöhnliche Python-Klassen werden
zu VeroScript-`class`-Deklarationen, sodass Referenz- und Aliasing-Verhalten
explizit bleiben.

`@dataclass` wird abgelehnt, da generierte Konstruktoren, Gleichheit und
anderes Laufzeitverhalten nicht implementiert sind. Klassen-Schlüsselwortargumente,
einschließlich `metaclass`, werden ebenfalls abgelehnt, da ihr Laufzeitverhalten
nicht implementiert ist. Verwenden Sie gewöhnliche Klassen mit expliziten
Konstruktoren und Methoden innerhalb der unterstützten Teilmenge. Die eingebaute
Konvertierung `str(...)` wird abgelehnt, da Python-Formatierungssemantik nicht
implementiert ist. Benutzerklassen und -funktionen namens `str` bleiben
aufrufbar, wenn sie im aktuellen Modul deklariert oder explizit dorthin
importiert wurden.

Numerische Annotationen wählen VeroScript-Typen fester Breite aus; Pythons
Ganzzahlen beliebiger Genauigkeit und Floor-Division-Semantik werden nicht
stillschweigend emuliert. Dynamische Importe, asynchroner Code, Comprehensions,
Generatoren, Deskriptoren, Properties, Mehrfachvererbung, Reflection und nicht
annotierte lokale Deklarationen werden mit Diagnosen abgelehnt. Vergleiche mit
statisch bekannten Containern und Dictionary-Views melden eine Quelldiagnose.
Dies gilt ebenso für Vergleiche, die an eine Python-Rich-Comparison-Methode
delegieren können oder eine 64-Bit-Ganzzahl mit einem Gleitkommawert mischen.

<a id="print-and-right-shift"></a>

Verwenden Sie das eingebaute `print()` als Anweisung mit Positionsargumenten.
Unterstützte Werte sind Zeichenketten, bekannte Ganzzahlen fester Breite und
Booleans sowie `None` und Gleitkommaliterale (einschließlich Vorzeichen). Der
Aufruf wertet seine Argumente von links nach rechts aus, trennt sie durch ein
einzelnes Leerzeichen und endet mit einem Zeilenumbruch. `print()` allein
schreibt einen Zeilenumbruch. `print("{}", 42)` gibt `{} 42` aus.
Schlüsselwortargumente wie `sep` und `end`, Unpacking, die Verwendung des
Ergebnisses als Wert sowie nicht unterstützte Argumenttypen melden
Quelldiagnosen.

Für `>>` und `>>=` müssen Wert und Verschiebungsanzahl statisch bekannte
Ganzzahltypen fester Breite oder Booleans sein. Die Verschiebung verwendet 32
Bit für schmale Werte und 64 Bit für 64-Bit-Werte. Eine nicht-negative Anzahl
auf oder über dieser Breite ergibt `-1` für einen negativen vorzeichenbehafteten
Wert und ansonsten `0`. Eine negative Anzahl schlägt zur Laufzeit fehl. Bei
zusammengesetzten Zuweisungen werden Empfänger bzw. indiziertes Ziel und Anzahl
jeweils genau einmal ausgewertet. Diese Regeln gelten für transpiliertes Python.
Die Verschiebungsregeln von nativem VeroScript bleiben unverändert.

## Einzeldatei-Befehl

Feldstandardwerte im Klassenrumpf akzeptieren unveränderliche Skalarliterale,
unterstützte reine literale Konstantenausdrücke und bekannte
Ganzzahl-Enum-Mitglieder. Gemeinsame Container, Objekte, beliebige
Namensreferenzen und Funktionsaufrufe werden abgelehnt. Initialisieren Sie
Instanzwerte in einem expliziten `__init__`; erstellen Sie für Container
zunächst eine typisierte lokale Variable und weisen Sie sie anschließend dem
Instanzfeld zu.

```powershell
python -m veroscript_python_transpiler input.py `
  -o input.vs `
  --source-map input.vs.map.json `
  --veroscript veroscript
```

Der generierte Quelltext wird standardmäßig mit dem echten VeroScript-Compiler
validiert. Verwenden Sie `--no-validate` nur, wenn bewusst eine externe
Validierungsstufe für den generierten Quelltext zuständig ist. Keine Ausgabe
wird ersetzt, bevor Parsen, Lowering und abschließende Validierung erfolgreich
sind. `--timeout <seconds>` hat den Standardwert `120.0`, begrenzt jede externe
Validierung einzeln statt der gesamten Projektdauer und muss endlich und positiv
sein; die Bibliothek stellt dieselbe Einstellung als `timeout_seconds` auf
beiden Transpiler-Optionstypen bereit.

## Projektbefehl

```powershell
python -m veroscript_python_transpiler package/models.py package/service.py `
  --project-root . `
  --output-dir generated/veroscript `
  --veroscript veroscript
```

Der Projektmodus löst bereitgestellte relative Importe auf, bewahrt das
Paketlayout, erzeugt explizite VeroScript-Importe und exportierte Deklarationen,
validiert den vollständigen generierten Modulgraphen und schreibt Source Maps
sowie `transpile.manifest.json` mittels zwischengespeicherter Schreibvorgänge
und Best-Effort-Rollback. Unaufgelöste Importe und mehrdeutige
modulübergreifende Deklarationen schlagen vor der Ausgabe fehl.

Projektimporte, die ein Modul oder eine Deklaration mit `as` umbenennen, werden
abgelehnt; verwenden Sie die ursprünglichen Namen. Metadaten-Importe wie
`import typing as t` bleiben unterstützt.

## Bibliotheksgrenze

Die Bibliothek stellt `transpile`, `transpile_source`, `transpile_file` und
`transpile_files` mit Ergebnisdatensätzen für generierte Dateien, Source Maps
und Diagnosen bereit. Das Werkzeug ist ein Quelltextkonverter, keine
Python-Laufzeit: Generiertes VeroScript muss weiterhin mit der
VeroScript-Toolchain geprüft und ausgeführt werden.

`len(str)` zählt Unicode-Codepoints, einschließlich ergänzender Zeichen und
kombinierender Markierungen, statt UTF-8-Bytes. Längen von
Zeichenkettenliteralen benötigen keine Laufzeitabhängigkeit. Andere deklarierte
Zeichenkettenwerte verwenden einen linearen Core-UTF-8-Pufferhelfer und
importieren `string.vs` aus der Standardbibliothek. Dies benötigt O(n) Zeit und
O(n) temporären Speicher statt Pythons O(1)-Längenabfrage; es erfordert die
Core-Laufzeit und wird von eigenständigem Python AOT derzeit abgelehnt.
Generierte oder vorhandene `string.vs`-Dateien dürfen diese Abhängigkeit nicht
überdecken. Containerlängen behalten ihre direkten Core-Operationen bei.
Verwenden Sie eine annotierte lokale Variable, falls der Zeichenketten- oder
Containertyp eines Ausdrucks nicht ermittelt werden kann.

Python-Bindings namens `print`, `len`, `abs`, `min` oder `max` werden an
Aufrufen abgelehnt, an denen Core sie als Builtins abfangen würde; gewöhnliche
Methoden und deklariertes `str` bleiben aufrufbar. Nur über Annotationen
deklarierte Felder müssen vor dem Lesen explizit initialisiert werden. Pythons
Semantik für fehlende Attribute und vollständige Definite-Assignment-Prüfung
liegen außerhalb dieser Teilmenge.

<!-- docs-navigation -->

---

[Benutzerdokumentation](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../en-US/transpiler.md) · [de-DE](transpiler.md) · [es-ES](../es-ES/transpiler.md) · [fr-FR](../fr-FR/transpiler.md) · [it-IT](../it-IT/transpiler.md) · [ja-JP](../ja-JP/transpiler.md) · [ko-KR](../ko-KR/transpiler.md) · [pt-BR](../pt-BR/transpiler.md) · [ru-RU](../ru-RU/transpiler.md) · [zh-CN](../zh-CN/transpiler.md) · [zh-TW](../zh-TW/transpiler.md)
