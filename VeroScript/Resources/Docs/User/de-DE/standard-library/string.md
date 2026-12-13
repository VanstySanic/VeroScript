# Zeichenkettenmodul

Moduldatei: `string.vs`

Importieren mit:

```VeroScript
import "string.vs";
```

## Abfragen und Zuschneiden (Slicing)

| Funktion | Beschreibung |
| --- | --- |
| `std::strings::substring(string s, int64 start, int64 count)` | Gibt bis zu `count` UTF-8-Bytes ab dem Byte-Offset `start` zurück. |
| `std::strings::find(string haystack, string needle)` | Gibt den ersten passenden UTF-8-Byte-Offset als `int64` zurück, oder `-1`, wenn nicht vorhanden. |
| `std::strings::char_code(string s, int64 index)` | Gibt das Byte an Position `index` als `int` (`0`–`255`) zurück. |
| `std::strings::contains(string s, string sub)` | Prüft, ob eine Teilzeichenkette enthalten ist. |
| `std::strings::starts_with(string s, string prefix)` | Prüft, ob eine Zeichenkette mit einem Präfix beginnt. |
| `std::strings::ends_with(string s, string suffix)` | Prüft, ob eine Zeichenkette mit einem Suffix endet. |

Zeichenkettenindizes sind nullbasierte UTF-8-Byte-Offsets und keine Unicode-Codepoint-Indizes. Ein Index außerhalb des gültigen Bereichs löst einen Laufzeitfehler aus. `std::strings::find`, `std::strings::last_find`, `std::strings::substring` und `std::strings::char_code` folgen demselben Byte-Offset-Vertrag.

## Aufteilen, Verbinden und Transformieren

| Funktion | Beschreibung |
| --- | --- |
| `std::strings::split(string s, string separator)` | Teilt eine Zeichenkette in ein `array<string>` auf. |
| `std::strings::join(array<string> parts, string separator)` | Verbindet ein Zeichenketten-Array mit einem Trennzeichen. |
| `std::strings::trim_left(string s)` | Entfernt ASCII-Leerraum am Anfang (Tabulator, LF, vertikaler Tabulator, Seitenvorschub, CR, Leerzeichen). |
| `std::strings::trim_right(string s)` | Entfernt Leerraum am Ende. |
| `std::strings::trim(string s)` | Entfernt Leerraum an beiden Enden. |
| `std::strings::to_lower(string s)` | Wandelt Text in Kleinbuchstaben um. |
| `std::strings::to_upper(string s)` | Wandelt Text in Großbuchstaben um. |
| `std::strings::replace(string s, string from, string to)` | Ersetzt passende Teilzeichenketten; gibt die ursprüngliche Zeichenkette zurück, wenn `from` leer ist. |
| `std::strings::last_find(string haystack, string needle)` | Gibt den Byte-Offset des letzten Vorkommens zurück, oder `-1`, wenn nicht vorhanden. Ein leeres `needle` gibt `len(haystack)` zurück. |
| `std::strings::repeat(string value, int64 count)` | Wiederholt eine Zeichenkette `count`-mal. Eine negative Anzahl ist ein Laufzeitfehler. |
| `std::strings::remove_prefix(string value, string prefix)` | Entfernt `prefix`, falls vorhanden; gibt andernfalls die ursprüngliche Zeichenkette zurück. |
| `std::strings::remove_suffix(string value, string suffix)` | Entfernt `suffix`, falls vorhanden; gibt andernfalls die ursprüngliche Zeichenkette zurück. |

`std::strings::to_lower` und `std::strings::to_upper` ändern nur ASCII-Buchstaben und lassen alle anderen UTF-8-Bytes unverändert; sie führen kein Unicode-Case-Folding durch.

## Formatierung

Dieses Modul stellt zwei Formatierungsfunktionen bereit: `format` verwendet Felder in geschweiften Klammern und `formatf` verwendet Konvertierungen im printf-Stil. Beide Grammatiken sind unabhängig voneinander und sollten nicht gemischt werden.

Die öffentlichen Signaturen lauten:

```text
string format(string fmt, array<string> args);
string formatf(string fmt, array<string> args);
```

Skriptcode kann `string`, Wahrheitswerte, Gleitkommawerte sowie vorzeichenbehaftete oder vorzeichenlose Ganzzahlen direkt übergeben; der Compiler konvertiert diese Skalare in Zeichenketten und fasst sie zu einem `array<string>` zusammen. Ein vorhandenes `array<string>` kann ebenfalls direkt als zweites Argument übergeben werden.

```VeroScript
import "string.vs";

string text = format("value={}, name={}", 42, "VeroScript");
string hex = format("{:8X}", 255);
string legacy = formatf("value=%d", 42);
```

### `format`-Felder

| Form | Bedeutung |
| --- | --- |
| `{}` | Verwendet das nächste automatische Argument. |
| `{N}` | Verwendet einen expliziten nullbasierten Index. |
| `{:spec}` / `{N:spec}` | Verwendet eine Spezifikation der Form `[alignment][width][.precision][type]`. |
| `{{` / `}}` | Gibt literale geschweifte Klammern aus. |

Die Ausrichtung ist `<`, `>` oder `^`, wobei Rechtsausrichtung der Standard ist. Breite und Präzision sind auf Werte von `0` bis `1024` begrenzt und nutzen Leerzeichen zum Auffüllen. Die einzigen Typcodes sind `x` und `X` für kleingeschriebene bzw. großgeschriebene Hexadezimaldarstellung. Die Präzision parst einen endlichen numerischen Wert und gibt Festkommaziffern aus. Mischen Sie keine automatischen und expliziten Indizes; fehlende Argumente, nicht passende Klammern und ungültige Spezifikationen erzeugen Laufzeitfehler.

<a id="integer-formatting"></a>

`format` `x`/`X` verarbeitet nun vollständige 64-Bit-Dezimalganzzahlen: positive Werte bis `UINT64_MAX`, negative Werte bis `INT64_MIN`, mit 64-Bit-Zweierkomplement für negative Werte. Somit wird `-1` zu 16 `f`-Zeichen. `printf`-Ganzzahlkonvertierungen verwenden ebenfalls direktes 64-Bit-Parsing. Breite und Präzision bleiben auf `1024` begrenzt.

### `formatf`-Konvertierungen

Das Konvertierungsformat lautet `%[flags][width][.precision][length]conversion`. Unterstützte Flags sind `-`, `+`, Leerzeichen, `#` und `0`; Breite und Präzision sind auf Werte von `0` bis `1024` begrenzt, und dynamisches `*` wird nicht unterstützt. Längenmodifikatoren `h`, `hh`, `l`, `ll`, `j`, `z` und `t` werden zur Quellcode-Kompatibilität akzeptiert, ändern jedoch weder die VeroScript-Wertbreite noch die ABI.

Unterstützte Konvertierungen sind:

| Konvertierung | Bedeutung |
| --- | --- |
| `%d`, `%i` | Vorzeichenbehaftete Ganzzahl. |
| `%u`, `%o`, `%x`, `%X` | Nicht-negative dezimale, oktale oder klein-/großgeschriebene hexadezimale Ganzzahl. |
| `%f`, `%F`, `%e`, `%E`, `%g`, `%G` | Gleitkommazahl; Standardpräzision ist `6`. |
| `%c` | Eine Ganzzahl von `0` bis `255` oder eine Ein-Byte-Zeichenkette; eine Präzision ist ungültig. |
| `%s` | Zeichenkette; die Präzision begrenzt die ausgegebenen Bytes. |
| `%%` | Literales `%`, ohne ein Argument zu verbrauchen. |

`printf` verwendet dieselbe Konvertierungsgrammatik wie `formatf` und schreibt direkt auf die Standardausgabe. Die Mehrfachargument-Form von `print` verwendet die geschweifte Klammergrammatik von `format`. Zusätzliche Argumente, die von keiner Konvertierung verbraucht werden, werden ignoriert. Die vollständigen Regeln und Fehlergrenzen finden Sie unter [Verhalten von Zeichenketten in der Sprache](../language-basics/strings.md#formatting).
`std::strings::trim_left`, `std::strings::trim_right` und `std::strings::trim` entfernen ASCII-Bytes von `0x09` bis `0x0D` sowie das Leerzeichen (`0x20`) an den jeweiligen Enden; innere und Nicht-ASCII-Bytes bleiben erhalten.

`len(s)`, `std::strings::find` und `std::strings::last_find` geben `int64` zurück; ein fehlender Treffer ist `-1`. `std::strings::substring` verwendet einen `int64`-Byte-Offset und eine `int64`-Anzahl: `start` darf gleich `len(s)` sein, `count` muss nicht-negativ sein, und eine Anzahl jenseits der verbleibenden Bytes wird auf das verfügbare Suffix begrenzt. `std::strings::char_code` erwartet einen `int64`-Byte-Index und gibt den Bytewert als `int` (`0`–`255`) zurück. `std::strings::repeat` erwartet eine `int64`-Anzahl und lehnt Längen außerhalb des `int64`-Bereichs ab; Allokationslimits gelten weiterhin.

- [Grundlagen der Standardbibliothek](foundation.md)

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/standard-library/string.md) · [de-DE](string.md) · [es-ES](../../es-ES/standard-library/string.md) · [fr-FR](../../fr-FR/standard-library/string.md) · [it-IT](../../it-IT/standard-library/string.md) · [ja-JP](../../ja-JP/standard-library/string.md) · [ko-KR](../../ko-KR/standard-library/string.md) · [pt-BR](../../pt-BR/standard-library/string.md) · [ru-RU](../../ru-RU/standard-library/string.md) · [zh-CN](../../zh-CN/standard-library/string.md) · [zh-TW](../../zh-TW/standard-library/string.md)
