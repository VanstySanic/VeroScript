# Zeichenketten

VeroScript bietet zwei Texttypen: `string` und `wstring`. Beide stellen Textwerte dar, sind jedoch unterschiedliche Typen und können bei Zuweisung, Vergleich oder Verkettung nicht ohne explizite Konvertierung gemischt werden. Diese Seite beschreibt das Verhalten von Zeichenketten sowie die gebräuchlichen Hilfsfunktionen in `string.vs`; die Literalsyntax wird unter [Literale](literals.md) behandelt.

## Texttypen

Gewöhnliche Zeichenkettenliterale haben den Typ `string`, während breite Zeichenkettenliterale den Typ `wstring` haben:

```VeroScript
string name = "VeroScript";
wstring title = L"Language reference";
```

Sowohl `string` als auch `wstring` unterstützen `len`, Gleichheitsvergleiche und die Verkettung mit Werten desselben Texttyps. Die Operanden einer Verkettung müssen zum selben Texttyp gehören:

```VeroScript
string message = "Hello, " + name;
wstring heading = L"Vero" + L"Script";
```

Verwenden Sie `to_wstring` oder `to_string` für eine explizite Konvertierung zwischen beiden Texttypen:

```VeroScript
wstring wide_name = to_wstring(name);
string narrow_name = to_string(wide_name);
```

Verwenden Sie `to_string` auch bei der Konvertierung numerischer oder boolescher Werte in Text. So bleibt die Konvertierung explizit, statt sich auf implizite gemischttypige Verkettung zu verlassen:

```VeroScript
string summary = "count=" + to_string(3);
```

## Standardbibliothek für Zeichenketten

Hilfsfunktionen für Zeichenketten werden durch `string.vs` bereitgestellt. Importieren Sie das Modul vor der Verwendung:

```VeroScript
import "string.vs";
```

Häufig verwendete Funktionen umfassen:

| Funktion | Beschreibung |
| --- | --- |
| `std::strings::substring(s, start, count)` | Extrahiert eine angegebene Anzahl von Zeichen ab `start`. |
| `std::strings::find(s, needle)` | Sucht eine Teilzeichenkette und gibt ihre Position zurück; gibt einen negativen Wert zurück, wenn sie nicht gefunden wird. |
| `std::strings::char_code(s, index)` | Gibt den Zeichencode an einem Index zurück. |
| `std::strings::contains(s, sub)` | Prüft, ob eine Teilzeichenkette vorhanden ist. |
| `std::strings::starts_with(s, prefix)` | Prüft, ob eine Zeichenkette mit einem Präfix beginnt. |
| `std::strings::ends_with(s, suffix)` | Prüft, ob eine Zeichenkette mit einem Suffix endet. |
| `std::strings::trim_left(s)` / `std::strings::trim_right(s)` | Entfernt Leerraum auf der linken oder rechten Seite. |
| `std::strings::trim(s)` | Entfernt Leerraum auf beiden Seiten. |
| `std::strings::split(s, separator)` | Zerlegt eine Zeichenkette in ein `array<string>`. |
| `std::strings::join(parts, separator)` | Fügt ein Zeichenketten-Array mit einem Trennzeichen zusammen. |
| `std::strings::to_lower(s)` / `std::strings::to_upper(s)` | Wandelt Text in Klein- oder Großbuchstaben um. |
| `std::strings::replace(s, from, to)` | Ersetzt passende Teilzeichenketten durch den angegebenen Text. |
| `std::strings::last_find(s, needle)` | Gibt den letzten passenden Byte-Offset zurück, oder `-1` falls nicht vorhanden. |
| `std::strings::repeat(s, count)` | Wiederholt `s`; eine negative Anzahl ist ein Laufzeitfehler. |
| `std::strings::remove_prefix(s, prefix)` / `std::strings::remove_suffix(s, suffix)` | Entfernt ein passendes Präfix oder Suffix, gibt sonst `s` zurück. |

Diese Funktionen geben neue Werte zurück und verändern die Eingabezeichenkette nicht. Beispiel:

```VeroScript
import "string.vs";

string raw = "  red,green,blue  ";
array<string> colors = std::strings::split(std::strings::trim(raw), ",");
string normalized = std::strings::join(colors, " | ");
print(normalized);
```

`trim_left`, `trim_right` und `trim` entfernen die ASCII-Leerraumbytes `0x09` bis `0x0D` sowie das Leerzeichen (`0x20`). Zeichenkettenindizes sind nullbasierte UTF-8-Byte-Offsets, keine Unicode-Codepoint-Indizes. `len`, `find` und `last_find` geben `int64` zurück; kein Treffer liefert `-1`. Ausschnitts-Offsets/-Anzahlen, `char_code`-Indizes und `repeat`-Anzahlen verwenden `int64`. Siehe [Zeichenketten-Modul](../standard-library/string.md) für Grenzen und Rückgabetypen.

<a id="formatting"></a>

## Formatierung

VeroScript bietet zwei unabhängige Formatierungsdialekte. `format` verwendet Felder in geschweiften Klammern; `formatf` und `printf` verwenden Konvertierungen im `printf`-Stil. Mischen Sie beide Dialekte nicht in derselben Formatzeichenkette.

### Formatierung mit geschweiften Klammern

Die öffentliche Signatur in `string.vs` lautet:

```text
string format(string fmt, array<string> args);
```

Skriptcode übergibt skalare Argumente normalerweise direkt. Der Compiler wandelt `string`, Wahrheitswerte, Gleitkommawerte sowie vorzeichenbehaftete und vorzeichenlose Ganzzahlen in Zeichenketten um und sammelt sie im Argument-Array:

```VeroScript
import "string.vs";

string message = format("name={}, score={}", "Ada", 97);
print(message);
```

Wenn bereits ein `array<string>` vorliegt, kann es direkt als zweites Argument übergeben werden:

```VeroScript
import "string.vs";

array<string> args = array<string>();
args.push("Ada");
args.push("97");
string message = format("name={}, score={}", args);
```

Die Feldformen sind:

| Form | Bedeutung |
| --- | --- |
| `{}` | Verwendet das nächste automatische Argument, beginnend bei Index `0`. |
| `{N}` | Verwendet einen expliziten nullbasierten Argumentindex, wie `{0}`. |
| `{:spec}` | Verwendet das nächste automatische Argument mit einer Formatspezifikation. |
| `{N:spec}` | Verwendet einen expliziten Index mit einer Formatspezifikation. |
| `{{` / `}}` | Gibt ein wörtliches `{` / `}` aus. |

Die Formatspezifikation hat die Form `[alignment][width][.precision][type]`:

| Teil | Akzeptierte Werte | Bedeutung |
| --- | --- | --- |
| Ausrichtung (`alignment`) | `<`, `>`, `^` | Linksbündige, rechtsbündige oder zentrierte Ausrichtung; rechtsbündig ist Standard. |
| Breite (`width`) | Dezimale Ganzzahl von `0` bis `1024` | Füllt ein kurzes Ergebnis mit Leerzeichen auf; schneidet den Wert niemals ab. |
| Genauigkeit (`precision`) | `.decimal-integer`, von `0` bis `1024` | Parst einen endlichen numerischen Wert und gibt Festkomma-Ausgabe mit so vielen Nachkommastellen aus. |
| Typ (`type`) | `x`, `X` | Konvertiert eine dezimale Ganzzahl in hexadezimale Klein- oder Großbuchstaben. |

Die `x`/`X`-Konvertierung in `format` parst eine vorzeichenbehaftete 32-Bit-Dezimalganzzahl und gibt deren 32-Bit-Hexadezimaldarstellung aus. Verwenden Sie `%x` oder `%X` mit `formatf`, wenn der vollständige vorzeichenlose 64-Bit-Wertebereich benötigt wird.

Beispiel:

```VeroScript
import "string.vs";

string right = format("{:>6}", "ok");   // "    ok"
string left = format("{:<6}", "ok");    // "ok    "
string center = format("{:^6}", "ok");  // "  ok  "
string fixed = format("{:.2}", "1.5");  // "1.50"
string hex = format("{:X}", "255");     // "FF"
string repeated = format("{0} / {0}", "same");
string braces = format("{{value}}", array<string>()); // "{value}"
```

Der automatische Index rückt nur vor, wenn ein automatisches Feld verwendet wird. Um überraschende Ergebnisse zu vermeiden, verwenden Sie innerhalb einer Formatzeichenkette durchgehend entweder automatische oder explizite Indizierung. Fehlende Argumente, unausgeglichene geschweifte Klammern, ungültige Spezifikationen und Werte, die für eine numerische Spezifikation nicht geparst werden können, verursachen Laufzeitfehler. Zusätzliche Argumente, auf die kein Feld verweist, werden ignoriert.

### `printf`-Formatierung

Die öffentliche Signatur von `formatf` lautet:

```text
string formatf(string fmt, array<string> args);
```

Skriptcode kann skalare Argumente ebenfalls direkt übergeben. `printf` verwendet dieselbe Grammatik, schreibt aber direkt auf die Standardausgabe. Eine Konvertierung hat folgenden Aufbau:

```text
%[flags][width][.precision][length]conversion
```

| Teil | Akzeptierte Werte oder Grenzen |
| --- | --- |
| Flags | `-` richtet linksbündig aus, `+` zeigt ein positives Vorzeichen, ein Leerzeichen stellt positiven Zahlen ein Leerzeichen voran, `#` aktiviert alternative Präfixe, und `0` aktiviert Auffüllen mit Nullen. |
| Breite (`width`) | Dezimale Ganzzahl von `0` bis `1024`; dynamische Breite `*` wird nicht unterstützt. |
| Genauigkeit (`precision`) | `.digits`, von `0` bis `1024`; dynamische Genauigkeit `.*` wird nicht unterstützt. |
| Länge (`length`) | `h`, `hh`, `l`, `ll`, `j`, `z` und `t` werden zur Quellcode-Kompatibilität akzeptiert, ändern jedoch weder VeroScript-Wertbreite noch ABI. |
| Konvertierung (`conversion`) | `d`, `i`, `u`, `o`, `x`, `X`, `f`, `F`, `e`, `E`, `g`, `G`, `c` und `s`. |

Die Konvertierungen erfordern folgende Argumentformen:

| Konvertierung | Argument und Ergebnis |
| --- | --- |
| `%d`, `%i` | Vorzeichenbehaftete Ganzzahl. |
| `%u` | Nicht-negative Ganzzahl. |
| `%o` | Oktale Ganzzahl. |
| `%x`, `%X` | Hexadezimale Ganzzahl in Klein- oder Großbuchstaben. |
| `%f`, `%F` | Festkomma-Gleitkommazahl; Standardgenauigkeit ist `6`. |
| `%e`, `%E` | Wissenschaftliche Notation; Großbuchstaben-Varianten verwenden Großbuchstaben. |
| `%g`, `%G` | Standard-Gleitkommadarstellung; Großbuchstaben-Varianten verwenden Großbuchstaben. |
| `%c` | Eine Ganzzahl von `0` bis `255` oder eine Ein-Byte-Zeichenkette; Genauigkeit ist ungültig. |
| `%s` | Eine Zeichenkette; Genauigkeit begrenzt die Anzahl der ausgegebenen Bytes. |
| `%%` | Gibt ein wörtliches `%` aus, ohne ein Argument zu verbrauchen. |

`%c` und `%s` erlauben nur das Flag `-` und eine Breite; bei numerischen Konvertierungen hat die Genauigkeit Vorrang vor dem Auffüllen von Ganzzahlen mit Nullen. Ein abschließendes `%`, fehlende Argumente, nicht unterstützte Konvertierungen oder Werte, die für die angeforderte Konvertierung nicht geparst werden können, verursachen Laufzeitfehler. Gleitkommakonvertierungen erfordern endliche numerische Werte. Zusätzliche Argumente, die von keiner Konvertierung verbraucht werden, werden ignoriert.

```VeroScript
import "string.vs";

string text = formatf("d=%+06d x=%#08X f=%.2f s=%-5.3s c=%c", -42, 255, 3.14159, "abcdef", 65);
printf("%s%% done", text);
```

### Zusammenhang mit Ausgabefunktionen

```VeroScript
import "string.vs";

print("name={}, score={}", "Ada", 97); // print's multi-argument form uses braces
printf("score=%03d", 7);                // printf always uses printf syntax
string value = format("score={}", 7);   // use format when a string is needed
```

Mit einem einzelnen Wert schreibt `print` ihn direkt aus; mit einer Formatzeichenkette und weiteren Argumenten verwendet es die Formatierung mit geschweiften Klammern. `format` und `formatf` geben Zeichenketten zurück, während `printf` auf die Standardausgabe schreibt. `format`, `formatf` und `printf` akzeptieren weder Referenzargumente noch `void`-Ausdrücke als Formatierungsargumente.

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/language-basics/strings.md) · [de-DE](strings.md) · [es-ES](../../es-ES/language-basics/strings.md) · [fr-FR](../../fr-FR/language-basics/strings.md) · [it-IT](../../it-IT/language-basics/strings.md) · [ja-JP](../../ja-JP/language-basics/strings.md) · [ko-KR](../../ko-KR/language-basics/strings.md) · [pt-BR](../../pt-BR/language-basics/strings.md) · [ru-RU](../../ru-RU/language-basics/strings.md) · [zh-CN](../../zh-CN/language-basics/strings.md) · [zh-TW](../../zh-TW/language-basics/strings.md)
