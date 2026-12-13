# Kommentare

Kommentare fügen einer Quelldatei Hinweise hinzu. VeroScript unterstützt einzeilige Kommentare und Blockkommentare.

## Einzeilige Kommentare

Ein einzeiliger Kommentar beginnt mit `//` und endet am Ende der aktuellen Zeile:

```VeroScript
// Explain the purpose of the variable below.
int retry_count = 3;

int value = 1; // A comment may follow a statement.
```

## Blockkommentare

Ein Blockkommentar beginnt mit `/*` und endet mit `*/`. Er kann sich über mehrere Zeilen erstrecken:

```VeroScript
/*
	This note applies to the following code block.
*/
int result = 0;
```

Kommentare sind keine ausführbaren Anweisungen. Ein nicht geschlossener Blockkommentar ist ein lexikalischer Fehler. Der Host kann alle Kommentare, nur Dokumentationskommentare oder gar keine Kommentare beibehalten; Quellcode-Metadaten können daher Kommentare und Dokumentation bereitstellen. Aktivierte Kompiliererweiterungen können beibehaltene Metadaten bei der Codegenerierung nutzen. Annotationsmetadaten sind unabhängig von der Kommentarbeibehaltung.

## Quellcode-Dokumentation für Editor-Werkzeuge

Hover-Hilfen in Werkzeugen lesen zusammenhängende Kommentare unmittelbar vor einer Quelldeklaration. Im Quellcode definierte Vervollständigungseinträge für Präprozessormakros können ebenfalls ihre vorangehenden Kommentare tragen; die Vervollständigungsdokumentation des Hosts stammt aus Binding-Metadaten. Verwenden Sie `//` (einschließlich `///`) oder einen `/* ... */`-Block ohne Leerzeile zwischen Kommentar und Deklaration. Dies ist eine Werkzeugkonvention; für den Compiler bleiben Kommentare gewöhnliche lexikalische Kommentare.

`@param name text` dokumentiert einen Parameter. `@return text` und `@returns text` dokumentieren den Rückgabewert. Hover-Anzeigen stellen diese Tags mit Beschriftungen aus dem aktiven Sprachkatalog dar. Unbekannte Tags bleiben als gewöhnlicher Kommentartext sichtbar. Die Vervollständigungsdokumentation von Makros bewahrt den Kommentartext exakt wie geschrieben.

```VeroScript
// Adds two integers.
// @param left First addend.
// @param right Second addend.
// @return The sum.
int Add(int left, int right)
{
	return left + right;
}
```

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/language-basics/comments.md) · [de-DE](comments.md) · [es-ES](../../es-ES/language-basics/comments.md) · [fr-FR](../../fr-FR/language-basics/comments.md) · [it-IT](../../it-IT/language-basics/comments.md) · [ja-JP](../../ja-JP/language-basics/comments.md) · [ko-KR](../../ko-KR/language-basics/comments.md) · [pt-BR](../../pt-BR/language-basics/comments.md) · [ru-RU](../../ru-RU/language-basics/comments.md) · [zh-CN](../../zh-CN/language-basics/comments.md) · [zh-TW](../../zh-TW/language-basics/comments.md)
