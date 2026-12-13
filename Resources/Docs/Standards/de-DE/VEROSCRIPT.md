# VeroScript-Codestandards (vorläufig)

Geltungsbereich: [Entwicklung und Beiträge zum VeroScript-Projekt](README.md).

Typlayout und logische Blockgliederung in VeroScript orientieren sich an [CPP.md](CPP.md). Diese Datei definiert nur die derzeit unmittelbar festlegbaren VeroScript-Schreibweisen; sprach- oder formatiererspezifische Details können später ergänzt werden.

## Formatierung

- `else`, `else if`, `catch`, `finally` sowie das abschließende `while` von `do…while` beginnen gemäß den Zeilenumbruchregeln aus [GENERAL.md](GENERAL.md) in einer neuen Zeile; die öffnende geschweifte Klammer eines Blocks steht ebenfalls in einer neuen Zeile auf Höhe der Klausel.
- Jede logische Ebene verwendet einen echten Tabulator bei einer Standard-Anzeigebreite von vier Spalten; es gelten die Einrückungsregeln aus [GENERAL.md](GENERAL.md).
- Namensräume, Typen, Methoden, Bedingungen, Schleifen und lokale Gültigkeitsbereiche erhöhen die Einrückung jeweils um eine Ebene.
- Die öffnende geschweifte Klammer steht in einer eigenen Zeile, die schließende geschweifte Klammer ist an der zugehörigen Deklaration oder Kontrollanweisung ausgerichtet.
- Bedingungen und Schleifen mit Ausführungsrumpf verwenden geschweifte Klammern. Die einzige Ausnahme ist eine einzeilige Guard-Clause, deren Zweigrumpf ausschließlich ein direktes `return` enthält; sie darf nicht mit `else`-Ketten, Protokollierung, Bereinigung oder weiteren Anweisungen kombiniert werden.
- Jedes `switch` muss ein `default` enthalten. Der reguläre Ausführungsinhalt jedes `case` und `default` steht in einem eigenen Block in geschweiften Klammern; besteht ein Zweig nur aus einem direkten `return` zum unmittelbaren Beenden der aktuellen Methode ohne weitere Anweisungen, darf dieser Block entfallen.
- Ein explizites `fallthrough;` muss die letzte direkte Anweisung unter der Marke sein, hinter der schließenden geschweiften Klammer dieses Zweigs stehen und darf nicht in Blöcke, Bedingungen oder Schleifen eingebettet sein. Hier gelten die Sprachvorgaben; der übrige Ausführungsinhalt bleibt im eigenen Block.
- Die Typdeklarationen `class`, `struct`, `interface` und `enum` enden mit einem Semikolon.

## Typlayout

Innerhalb eines Typs gilt folgende Reihenfolge:

1. Typbeziehungen und Aliase;
2. die Bereiche `public`, `protected`, `private` in dieser Reihenfolge;
3. geerbte Methoden in jedem Bereich;
4. innere Typen in der Reihenfolge `enum` → `struct` → sonstige Typen → `class`;
5. eigene Methoden des Typs;
6. Membervariablen.

- Geerbte bzw. Schnittstellenmethoden werden gemäß der Vererbungsreihenfolge von Basisklassen oder Schnittstellen geordnet; bei Bedarf erläutern paarige Kommentare `//~ Begin <Name> Interface` / `//~ End <Name> Interface` die Blöcke.
- Mehrere Top-Level-Typen in derselben Datei werden ohne Konflikte durch Abhängigkeiten auf vollständige Typen ebenfalls in der Reihenfolge `enum` → `struct` → sonstige → `class` angeordnet.
- Dieser Standard schreibt derzeit keine Vorwärtsdeklarationen in VeroScript vor: Eine native Sprachunterstützung hierfür ist noch nicht bestätigt. Vorwärtsdeklarationen dürfen nicht allein deshalb in VeroScript eingeführt werden, weil der C++-Standard eine solche Regel enthält; nach Bestätigung der Syntax wird dies separat ergänzt.

## Benennung und Kommentare

- Typen und Schnittstellen verwenden `PascalCase`; Funktionen, Felder, Parameter und lokale Variablen verwenden `lowerCamelCase`.
- Kommentare folgen [GENERAL.md](GENERAL.md): Sie erläutern Sprachmerkmale, Einschränkungen, Eigentümerschaft oder Beispielzwecke und wiederholen nicht die offensichtliche Bedeutung des Codes.
- Öffentliche Namen der Standardbibliothek und von Host-Bindungen gehören zur Kompatibilitätsoberfläche; Umbenennungen sind gesondert zu prüfen.

## Längen und Indizes

Sammlungslängen, lineare Indizes, Slice-Startpunkte und -Anzahlen sowie Kapazitäten verwenden `int64`. Map-Schlüssel und Task-IDs behalten ihren deklarierten Typ; die Umstellung von Anzahlen auf 64 Bit darf nicht ungeprüft die Typen unbeteiligter APIs erweitern. Vor der Umwandlung in natives `size_t` oder schmalere Backend-Indizes sind Vorzeichen und Wertebereich zu prüfen. Wird `int` benötigt, ist eine bereichsgeprüfte einengende Konvertierung zu verwenden, und Allokationsgrenzen sowie veröffentlichte Sentinel-Werte für fehlende Ergebnisse bleiben erhalten. Bei Änderungen an diesen Verträgen sind Standardbibliotheksdeklarationen, Dokumentation und Regressionstests synchron zu aktualisieren.

## Noch zu ergänzen

Später können Regeln für Import-Reihenfolge, Schreibweise von Standardnamensräumen, Ausnahmen, Referenzen, Nebenläufigkeit, Formatiererverhalten und Beispielveröffentlichung ergänzt werden.
