# Sprachgrundlagen

Dieser Abschnitt beschreibt die grundlegenden Sprachregeln von VeroScript nach Themen gegliedert. Jede Seite behandelt ein relativ eigenständiges Thema und nutzt kleine Beispiele, um Syntax und Verhalten zu definieren. Vollständige APIs und Laufzeitmechanismen sind separat dokumentiert.

## Quellcode, Module und Gültigkeitsbereich

- [Grundlegende Syntax](basic-syntax.md): Quelldateien, Anweisungen, Blöcke, Bezeichner und Schlüsselwörter.
- [Kommentare](comments.md): Einzeilige Kommentare und Blockkommentare.
- [Gültigkeitsbereich](scope.md): Modul-, Namensraum-, Funktions- und Block-Gültigkeitsbereiche.
- [Namensräume](namespaces.md): Namensraumdeklarationen, qualifizierte Namen und `using namespace`.
- [Der Namensraum `std`](standard-namespace.md): Die vollständige Liste der eingebauten Typen, Laufzeitfunktionen und Kompatibilitätsaliase.
- [Module](modules.md): Modulimporte, Exporte, Re-Exporte und Importe von Bibliothekspaketen.
- [Präprozessor](preprocessor.md): Makros, bedingte Kompilierung, Stringifizierung, Token-Verkettung und Moduleinbindung.
- [Annotationen und Quellcode-Metadaten](annotations.md): Präfix-Annotationen an Deklarationen, Aufzählungsmitgliedern und Parametern sowie Reflexions-Metadaten.

## Werte und Typen

- [Literale](literals.md): Ganzzahlen, Gleitkommawerte, Zeichenketten, breite Zeichenketten, Wahrheitswerte und Nullwerte.
- [Datentypen](data-types.md): Eingebaute Typen, Ganzzahlen fester Breite, Container und Typinferenz.
- [Werthilfstypen](value-utility-types.md): Optionale Werte, schwache Referenzen, gemeinsam genutzte Struktur-Handles und Map-Eintragspaare.
- [Variablen](variables.md): Deklarationen, Initialisierung, definitive Zuweisung, Zuweisung und abgeleitete Variablen.
- [Konstanten](constants.md): `const`-Variablen, zweistufige `const`-Handles und konstante Member.
- [Deklarationen](declarations.md): `using`, `typedef Type Alias;`, generische Typaliase, `= default` und `= delete`.
- [Strukturen](structs.md): Werttypen, Felder, Methoden, Konstruktion und Kopiersemantik von Strukturen.
- [Klassen](classes.md): Gemeinsame Identität, Member-Zugriff, Konstruktion, Vererbung und virtuelle Methoden.
- [Schnittstellen](interfaces.md): Methodenverträge, Standardimplementierungen, Schnittstellenvererbung und Konvertierungen.
- [Aufzählungen](enums.md): Enumeratoren, Gültigkeitsbereich, zugrunde liegende Ganzzahltypen und Aufzählungswerte.
- [Arrays](arrays.md): Dynamische Arrays, native Arrays fester Größe, Indizierung und Bereichsiteration.
- [Container](containers.md): Maps, Sets, Queues, Stacks, Deques und Channels.
- [Zeichenketten](strings.md): `string`, `wstring`, Zeichenkettenoperationen und Hilfsfunktionen der Standardbibliothek.
- [Referenzen](references.md): Referenzparameter, schreibgeschützte Referenzen und Bereichsiteration mit Referenzen.
- [Reflexion](reflection.md): `type<T>`, Feld- und Methodeninformationen, Aufzählungsinformationen und Deklarationsmetadaten.
- [Statische Member](static-members.md): Statische Hilfstypen, Felder auf Typebene, statische Methoden und unabhängiger Speicher in generischen Typen.

## Ausdrücke und Operatoren

- [Operatoren](operators.md): Arithmetische, Vergleichs-, logische, bitweise, Zuweisungs- und überladene Operatoren.

## Generics, Funktionen und Kontrollfluss

- [Generics](generics.md): Generische Typen, generische Funktionen, Standard-Typargumente und `where`-Einschränkungen.
- [Funktionen](functions.md): Deklarationen, Parameter, Rückgabewerte, Standardwerte und Überladungen.
- [Lambdas und Funktionswerte](lambdas.md): Funktionstypen, Lambda-Ausdrücke, Captures und Referenzparameter.
- [Kontrollfluss](control-flow.md): Bedingungen, Schleifen, `switch`, Sprünge und Rückgaben.

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/language-basics/index.md) · [de-DE](index.md) · [es-ES](../../es-ES/language-basics/index.md) · [fr-FR](../../fr-FR/language-basics/index.md) · [it-IT](../../it-IT/language-basics/index.md) · [ja-JP](../../ja-JP/language-basics/index.md) · [ko-KR](../../ko-KR/language-basics/index.md) · [pt-BR](../../pt-BR/language-basics/index.md) · [ru-RU](../../ru-RU/language-basics/index.md) · [zh-CN](../../zh-CN/language-basics/index.md) · [zh-TW](../../zh-TW/language-basics/index.md)
