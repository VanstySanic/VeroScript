# TypeScript- und JavaScript-Codestandards (vorläufig)

Geltungsbereich: [Entwicklung und Beiträge zum VeroScript-Projekt](README.md).

TypeScript/JavaScript folgen den Grundsätzen für Blockgliederung, Kommentare und minimal notwendige Erläuterungen aus [GENERAL.md](GENERAL.md). Die nachfolgenden Regeln zu Klausel-Zeilenumbrüchen sind verbindlich; die übrige Klammeranordnung folgt vorläufig dem bestehenden Stil des jeweiligen Moduls.

## Aktuelle vorläufige Regeln

- `else`, `else if`, `catch`, `finally` sowie das abschließende `while` von `do…while` beginnen gemäß den Zeilenumbruchregeln aus [GENERAL.md](GENERAL.md) in einer neuen Zeile; die öffnende geschweifte Klammer eines Blocks steht ebenfalls in einer neuen Zeile auf Höhe der Klausel.
- Jede logische Ebene verwendet einen echten Tabulator bei einer Standard-Anzeigebreite von vier Spalten; es gelten die Einrückungsregeln aus [GENERAL.md](GENERAL.md).
- Typen, Funktionen, Bedingungen, Schleifen und `switch` werden semantisch gegliedert, ohne sinnlose einzeilige Komprimierung.
- Jedes `switch` muss ein `default` enthalten. Eine Vollständigkeitsprüfung in TypeScript darf im `default`-Zweig umgesetzt werden, `default` darf jedoch nicht wegen statischer Prüfung weggelassen werden; dieser Zweig muss unbekannte Werte explizit behandeln.
- Der Ausführungsinhalt jeder `case`- und `default`-Marke verwendet einen eigenen Block in geschweiften Klammern; implizites Durchfallen wird nicht genutzt. Ist eine gemeinsame Behandlung beabsichtigt, ist diese Absicht durch einen unmittelbar angrenzenden Kommentar auszudrücken. Die einzige Ausnahme ist, wenn der einzige Ausführungspfad der Marke ein direktes `return` zum unmittelbaren Beenden der Funktion ohne weitere Anweisungen ist.
- Alle Kontrollzweige müssen geschweifte Klammern verwenden. Die einzige Ausnahme ist eine einzeilige Guard-Clause, deren Zweigrumpf ausschließlich ein direktes `return` oder `return <Ausdruck>` enthält; sie darf nicht mit `else`-Ketten, Protokollierung, Bereinigung oder weiteren Anweisungen kombiniert werden.
- In TypeScript werden Typen auf Modulebene in der Reihenfolge `enum` → `interface` → `type`/sonstige Typaliase → `class` angeordnet; generische Schnittstellen und generische Klassen zählen jeweils zu ihrer eigenen Kategorie. In JavaScript ohne entsprechende Typdeklarationen ist eine gleichwertig klare Reihenfolge nach Exportbeziehungen und Abhängigkeiten einzuhalten.
- Klasseninhalte orientieren sich an der Gesamtreihenfolge aus C++: zugehörige Aliase/Konstanten, Vererbung oder Schnittstellenimplementierungen, innere Typen, Methoden, Felder; Felder stehen am Ende ihres jeweiligen semantischen Zugriffsbereichs.
- Bei Implementierungen mehrerer Schnittstellen oder Adapterblöcken werden bei Bedarf paarige Kommentare `//~ Begin <Name> Interface` / `//~ End <Name> Interface` verwendet.
- Exportierte Typen, Schnittstellen und Klassen verwenden `PascalCase`; Funktionen, Felder, Parameter und lokale Variablen verwenden `camelCase`; externe Protokollfelder behalten ihre Vertragsnamen.
- Öffentlich exponierte Daten-, Fehler- und Ressourcenfreigabesemantik muss durch Typen oder notwendige Kommentare ausgedrückt werden.

## Noch zu ergänzen

Später können Klammerstil, Anführungszeichen/Semikola/nachgestellte Kommas, `readonly`, asynchroner Abbruch, Wasm-Ressourcenlebenszyklus und Anforderungen an die Typprüfung festgelegt werden.
