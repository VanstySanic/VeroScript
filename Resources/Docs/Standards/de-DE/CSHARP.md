# C#-Codestandards (vorläufig)

Geltungsbereich: [Entwicklung und Beiträge zum VeroScript-Projekt](README.md).

C# folgt den allgemeinen Grundsätzen aus [GENERAL.md](GENERAL.md) und orientiert sich am Strukturprinzip aus [CPP.md](CPP.md) („erst Beziehungen, dann Typen, dann Methoden, zuletzt Daten“); für Punkte ohne direkte Entsprechung in der C#-Syntax ist diese Datei maßgeblich.

## Formatierung

- `else`, `else if`, `catch`, `finally` sowie das abschließende `while` von `do…while` beginnen gemäß den Zeilenumbruchregeln aus [GENERAL.md](GENERAL.md) in einer neuen Zeile; die öffnende geschweifte Klammer eines Blocks steht ebenfalls in einer neuen Zeile auf Höhe der Klausel.
- Jede logische Ebene verwendet einen echten Tabulator bei einer Standard-Anzeigebreite von vier Spalten; es gelten die Einrückungsregeln aus [GENERAL.md](GENERAL.md).
- Typen, Methoden, Eigenschaften, Kontrollzweige und `switch` mit Blockrumpf verwenden dasselbe Allman-Klammerlayout wie C++.
- Member, Eigenschafts-Accessoren und lokale Abbildungen mit genau einem direkten, gut lesbaren Ausdruck dürfen die Ausdrucksform `=>` verwenden; sie darf keine mehrstufige Logik, Ressourcenverwaltung, Protokollierung oder komplexe Ablaufsteuerung verbergen. Bei mehrstufiger Logik ist ein Allman-Block zu verwenden.
- Alle `if`, `else`, Schleifen, `using`, `lock`, `try`, `catch` und `finally` mit Ausführungsrumpf verwenden geschweifte Klammern.
- Die einzige Ausnahme ist eine einzeilige Guard-Clause, deren Zweigrumpf ausschließlich ein direktes `return` oder `return <Ausdruck>` enthält; diese Ausnahme darf nicht mit `else`-Ketten, Protokollierung, Bereinigung oder weiteren Anweisungen kombiniert werden. `break`, `continue`, `throw` und alle anderen Zweige verwenden stets geschweifte Klammern.
- Jede `switch`-Anweisung muss ein `default` enthalten. Ein `switch`-Ausdruck muss seine Eingabe vollständig abdecken: Kann der Compiler die Vollständigkeit der vorangehenden Muster nicht beweisen, muss ein `_`-Auffangzweig verwendet werden; sind die vorangehenden Muster bereits erschöpfend (sodass ein zusätzliches `_` unerreichbar wäre), darf kein `_` aus reiner Formalität erzwungen werden. Unbekannte Werte müssen explizit behandelt werden und dürfen nicht von unklaren Laufzeitfehlern abhängen.
- Der Ausführungsinhalt jeder `case`- und `default`-Marke verwendet einen eigenen Block in geschweiften Klammern; implizites Durchfallen wird nicht genutzt. Ist eine gemeinsame Behandlung beabsichtigt, ist diese Absicht durch einen unmittelbar angrenzenden Kommentar auszudrücken. Die einzige Ausnahme ist, wenn der einzige Ausführungspfad der Marke ein direktes `return` oder `return <Ausdruck>` zum unmittelbaren Beenden der Methode ist, ohne Protokollierung, Bereinigung, lokale Deklarationen, Bedingungen oder weitere Anweisungen.
- Präprozessordirektiven wie `#if` stehen auf derselben logischen Ebene wie der umschlossene Code und fügen keine zusätzliche Einrückungsebene hinzu.

## Typlayout

Für Typen wird folgende Reihenfolge empfohlen:

1. Attribute stehen stets unmittelbar an ihrem Ziel; Basisklassen- und Schnittstellenlisten stehen unmittelbar an der Typdeklaration;
2. Member mit Zugriffsmodifizierern folgen der Gesamtreihenfolge `public` → `protected internal` → `protected` → `internal` → `private protected` → `private`; pro Zugriffsstufe möglichst nur einen zusammenhängenden Bereich beibehalten;
3. innerhalb jedes Bereichs stehen zuerst `override`-Member und Schnittstellenimplementierungen; explizite Schnittstellenimplementierungen tragen keinen Zugriffsmodifizierer und stehen gemäß der Schnittstellen-Vererbungsreihenfolge am Anfang des jeweiligen Implementierungsblocks;
4. danach folgen geschachtelte Typen in der Reihenfolge `enum` → `struct`/`record struct` → sonstige Typen → `class`/`record`;
5. anschließend folgen eigene Member des Typs: Konstruktoren, Methoden, Eigenschaften, Ereignisse;
6. zuletzt stehen Felder. Felder dürfen nicht zwischen Methoden, Eigenschaften oder geschachtelten Typen stehen.

- Explizite Schnittstellenimplementierungen werden nach Schnittstelle gruppiert; bei mehreren Membern oder eingeschränkter Erkennbarkeit werden paarige Kommentare `//~ Begin <Name> Interface` und `//~ End <Name> Interface` verwendet.
- Implementierungsblöcke von Schnittstellen, Basisklassen und eigenem Typ werden nicht verschachtelt oder durchmischt.
- Die Reihenfolge von Memberdeklarationen und Implementierungen in längeren Dateien soll nachvollziehbar bleiben; lokale Hilfstypen oder private statische Hilfsmethoden dürfen an der am besten lesbaren Stelle stehen.
- `file` gilt nur für dateilokale Top-Level-Typen, stellt keinen Member-Zugriffsbereich dar und nimmt nicht an der obigen Member-Reihenfolge teil. Generische Klassen und generische Strukturen werden jeweils als `class` bzw. `struct` eingeordnet und nicht pauschal unter „sonstige Typen“.

## Kommentare und Benennung

- Typen, Methoden, Eigenschaften und Felder werden nur kommentiert, wenn Aufrufer Semantik, Eigentümerschaft, Threading, Ausnahmen oder Protokollbedingungen kennen müssen.
- Öffentliche APIs verwenden XML-Dokumentationskommentare für nicht offensichtliche Verträge; interne kurze Hinweise verwenden `//`.
- Bestehende .NET-Benennung beibehalten: Typen/Member in `PascalCase`, Parameter und lokale Variablen in `camelCase`, private Felder in `_camelCase`.
- Native ABI-, JSON- und Protokollfelder behalten ihre externen Vertragsnamen; Kompatibilität darf nicht zugunsten interner Namenskonsistenz gebrochen werden.

## Noch zu ergänzen

Später können konkrete Regeln für Nullable-Annotationen, Async/Cancellation, Ressourcenfreigabe, Avalonia-ViewModels, Tests und Analyzer ergänzt werden.
