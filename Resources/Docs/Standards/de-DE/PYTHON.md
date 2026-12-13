# Python-Codestandards (vorläufig)

Geltungsbereich: [Entwicklung und Beiträge zum VeroScript-Projekt](README.md).

Python folgt den Prinzipien für Struktur, Kommentare und minimal notwendige Erläuterungen aus [GENERAL.md](GENERAL.md). Da Python weder geschweifte Klammern noch Zugriffsmodifizierer besitzt, wird die entsprechende Hierarchie durch die Deklarationsreihenfolge in Modulen und Klassen ausgedrückt.

## Formatierung

- Jede logische Ebene verwendet einen echten Tabulator bei einer Standard-Anzeigebreite von vier Spalten; es gelten die Einrückungsregeln aus [GENERAL.md](GENERAL.md).
- [Der Python-Parser expandiert Tabulatoren an Acht-Spalten-Grenzen](https://docs.python.org/3/reference/lexical_analysis.html#indentation), unabhängig von der Anzeigebreite des Editors. Die Ebeneneinrückung von Codeblöcken verwendet einheitlich Tabulatoren; bei Migrationen bleiben ursprüngliche Blockgrenzen erhalten und dürfen nicht mechanisch anhand der Bildschirm-Spaltenbreite ersetzt werden.
- Der Ausführungsrumpf jedes `class`, `def`, jeder Bedingung, Schleife, jedes `try` und jedes Kontextmanagers muss korrekt eingerückt sein; einzeilige zusammengesetzte Anweisungen zur Komprimierung von Logik werden nicht verwendet.
- Die Ausführungsrümpfe von `if`, `for`, `while`, `try` usw. müssen eigene eingerückte Blöcke verwenden; Python nutzt nicht die einzeilige `return`-Guard-Clause-Ausnahme aus C++.
- Wird `match` für `switch`-artige Verzweigungen verwendet, muss `case _` als Standardzweig enthalten sein; dieser Zweig muss unbekannte oder nicht unterstützte Eingaben explizit behandeln.
- Bedingte Importe oder Versionszweige verbleiben im selben logischen Bereich wie der von ihnen gesteuerte Code und zerreißen keinen zusammenhängenden semantischen Block.

## Modul- und Typlayout

Für Module wird folgende Reihenfolge empfohlen:

1. Modul-Docstring und `__future__`-Importe;
2. Standardbibliotheks-, Drittanbieter- und Projektimporte;
3. Konstanten, Typaliase und Protokolle;
4. `Enum`;
5. `dataclass` oder andere Datentypen;
6. sonstige Hilfstypen;
7. Klassen;
8. Modulfunktionen und Befehlszeilen-Einstiegspunkt.

Für Klassen wird folgende Reihenfolge empfohlen:

1. Klassenkonstanten und klassenbezogene Typen;
2. durch Vererbung/Protokolle erforderliche Methoden;
3. innere `Enum`, Datentypen, sonstige Typen, Klassen;
4. `__init__`, alternative Konstruktoren, öffentliche Methoden und Eigenschaften;
5. geschützte und private Hilfsmethoden;
6. Klassenvariablen; Instanzzustand wird zentral in `__init__` aufgebaut und nicht verstreut zwischen Methoden neu angelegt.

- Implementierungen mehrerer Basisklassen/Protokolle werden gemäß der Vererbungsliste gruppiert; bei Bedarf werden paarige Kommentare im Stil `#~ Begin <Name> Interface` / `#~ End <Name> Interface` oder idiomatischere kurze Python-Kommentare verwendet.
- Die Benennung folgt Python-Konventionen: `snake_case` für Module/Funktionen/Variablen, `PascalCase` für Klassen, `UPPER_SNAKE_CASE` für Konstanten, führender Unterstrich für interne Implementierungen.

## Kommentare

- Nicht offensichtliche Verträge von Modulen, öffentlichen Klassen und öffentlichen Funktionen werden über Docstrings dokumentiert.
- Lokale Begründungen verwenden `#`; Variablen oder Funktionen, deren Name bereits eindeutig ist, werden nicht redundant kommentiert.
- Typannotationen drücken öffentliche Eingaben, Ausgaben und komplexe Datenstrukturen aus; der Strengegrad kann später separat ergänzt werden.

## Noch zu ergänzen

Später können Regeln für Ausnahmen, Datei-E/A, Pfade, Sicherheitsgrenzen, Test-Frameworks, Formatierungswerkzeuge und statische Typprüfung ergänzt werden.
