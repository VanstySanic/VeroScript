# Integrierte Funktionen

Siehe [Grundlagen der Standardbibliothek](foundation.md#foundation-imports).

Die Abgrenzung zwischen integrierten Funktionen und den [Modulen der Standardbibliothek](index.md) ist bewusst gewählt: Nutzen Sie integrierte Funktionen für kleinste Laufzeitprimitive und greifen Sie für weiterführende Zeichenketten-, Datei-, Pfad-, Nebenläufigkeits- und Ereignisfunktionen auf die entsprechenden Module zurück.

## Ausgabe

| Funktion | Beschreibung |
| --- | --- |
| `print(value)` | Schreibt einen Wert auf die Standardausgabe. Mit einem Formatstring und weiteren Argumenten wird geschweifte Klammerformatierung verwendet; `{{` und `}}` geben literale geschweifte Klammern aus. |
| `printf(format, ...)` | Schreibt eine Ausgabe im printf-Format; die Formatsyntax unterscheidet sich von `print`. |
| `eprint(value)` | Schreibt einen Wert in den Fehlerstrom. |

```VeroScript
int main()
{
	int score = 97;
	print("score={}", score);
	printf("score=%03d", score);
	eprint("diagnostic");
	return 0;
}
```

Verwenden Sie die Funktionen `format` oder `formatf` der Standardbibliothek, wenn das formatierte Ergebnis in einer Variablen gespeichert werden soll. Siehe [Verhalten von Zeichenketten in der Sprache](../language-basics/strings.md#formatting) und das [Zeichenkettenmodul](string.md) für Felder, Konvertierungen, Breite, Präzision und Fehlergrenzen.

## Konsolenströme

Die Funktionen in `std::console` werden von der Laufzeitumgebung bereitgestellt und erfordern keinen Import. Sie sind ausschließlich über ihren Namespace verfügbar, sodass ihre Stream- und interaktive Terminal-Semantik explizit bleibt:

| Funktion | Beschreibung |
| --- | --- |
| `std::console::write(value)` | Schreibt einen Wert auf die Standardausgabe ohne abschließenden Zeilenumbruch. |
| `std::console::error(value)` | Schreibt einen Wert in den Fehlerstrom ohne abschließenden Zeilenumbruch. |
| `std::console::flush()` | Leert ausstehende Standardausgaben. |
| `std::console::clear()` | Leert die interaktive Ausgabe, sofern der Host dies unterstützt; gibt zurück, ob der Vorgang ausgeführt wurde. |
| `std::console::is_interactive()` | Gibt zurück, ob sowohl Standardeingabe als auch Standardausgabe interaktiv sind. |

Verwenden Sie `std::console::flush()`, wenn ein Fortschrittsfragment vor dem nächsten Zeilenumbruch oder vor der Rückgabe der Kontrolle an ein Host-Werkzeug sichtbar sein muss. Debug-Adapter leiten geleerte Standardausgaben und Fehlerausgaben als getrennte Ausgabeereignisse weiter.

### Terminalsteuerung

| API | |
| --- | --- |
| `supports_color()`, `supports_cursor()`, `supports_clear()`, `is_output_terminal()` | Fähigkeitsabfragen: Farbe, Cursor, Bildschirm-/Zeilenlöschung und Ausgabeterminal. |
| `set_color(string foreground, string background)`, `reset_style()` | Vordergrund-/Hintergrundfarbe setzen; Stil zurücksetzen. |
| `clear_line(string mode)` | Löscht `all`, `before` oder `after` bezogen auf den Cursor einschließlich seiner aktuellen Zelle; der Cursor bleibt an seiner Position. |
| `move_cursor(int column, int row)`, `set_cursor_visible(bool visible)` | Verschiebt den Cursor auf die nullbasierte Position `(column, row)`; zeigt oder verbirgt den Cursor. |
| `width()`, `height()` | Sichtbare Spalten/Zeilen; `0`, wenn unbekannt. |

Steuerungsfunktionen geben `bool` zurück: `false` bedeutet nicht unterstützt oder fehlgeschlagen. Umgeleitete Ausgaben erhalten niemals automatische Terminal-Escape-Sequenzen. Für Ausgabesteuerungen muss die Eingabe nicht interaktiv sein. `clear()` löscht den sichtbaren Bildschirm und setzt den Cursor auf den Ursprung; der Scrollback-Puffer wird dabei nicht gelöscht. Koordinaten müssen Ganzzahlen im Bereich `0..32766` sein; Positionen außerhalb eines bekannten sichtbaren Fensters geben `false` zurück. Ungültige Typen, Farbnamen und Zeilenmodi sind Fehler, selbst auf einem einfachen Stream. Alle ändernden Aufrufe erfordern die Berechtigung zur Konsolenausgabe; Abfragen sind schreibgeschützt.

Unterstützte Farben sind `black`, `red`, `green`, `yellow`, `blue`, `magenta`, `cyan`, `white`, deren `bright_`-Varianten sowie `default`. Geben Sie stets Vordergrund- und Hintergrundfarbe an. An der äußeren Ausführungsgrenze werden geänderter Stil und Cursor-Sichtbarkeit selbst nach Fehlern, Abbruch oder Erschöpfung des Instruktionsbudgets wiederhergestellt. Die Wiederherstellung erfolgt nach bestem Bemühen, falls die Ausgabe selbst fehlschlägt. POSIX- und benutzerdefinierte Hosts stellen den Standardstil und einen sichtbaren Cursor wieder her. Die Windows-VM und alle drei AOT-Ziele stellen den ursprünglichen nativen Zustand wieder her.

Eingebettete Protokoll- oder UI-Senken bieten standardmäßig keine Terminalsteuerung. C++-Hosts können `QueryConsole`/`ExecuteConsole` überschreiben; die Sitzungsoptionen der C-ABI sowie die Optionen für C# und Python bieten entsprechende Abfrage- und Steuerungs-Callbacks. Optionale exakte Text-Callbacks erhalten den Text aus `write()` unmittelbar ohne angehängten Zeilenumbruch. Halten Sie Callbacks bis zur Freigabe der Sitzung gültig; Worker-Callbacks können nebenläufig ausgeführt werden. Mobile und Browser-Erfassungssenken bleiben standardmäßig einfach. Siehe `console_demo.vs` in den Beispielen.

```VeroScript
if (std::console::supports_color())
{
	std::console::set_color("bright_green", "default");
}
std::console::write("Ready\n");
std::console::flush();
std::console::reset_style();
```

<a id="conversions"></a>

## Konvertierungen

| Funktion | Beschreibung |
| --- | --- |
| `to_int(value)` | Konvertiert nach `int`. Gleitkommawerte werden Richtung Null abgeschnitten; Werte außerhalb des Bereichs und nicht-endliche Werte sind Fehler. |
| `to_double(value)` | Konvertiert nach `double`. |
| `to_float(value)` | Konvertiert nach `float`; das Ergebnis wird als binary32 gespeichert. |
| `to_unsigned(value)` | Konvertiert nach `unsigned int` und lehnt negative, bereichsüberschreitende und ungültige Werte ab. Gleitkommawerte werden Richtung Null abgeschnitten. |
| `to_int64(value)` | Konvertiert mit Bereichsprüfung nach `int64`. |
| `to_uint64(value)` | Konvertiert mit Bereichsprüfung nach `uint64`. |
| `to_string(value)` | Konvertiert einen Wert in eine Zeichenkette. |
| `to_wstring(value)` | Konvertiert einen `string`- oder `wstring`-Wert explizit in eine breite Zeichenkette. |

```VeroScript
int main()
{
	int count = to_int(12.75);
	double ratio = to_double(3);
	unsigned int flags = to_unsigned(true);
	string text = to_string(count);
	wstring wide = to_wstring(text);
	print("count={}, ratio={}, flags={}", count, ratio, flags);
	print(wide);
	return 0;
}
```

Konvertierungsfunktionen parsen keinen beliebigen Text als Zahlen. Verwenden Sie `std::io::read_int` oder `std::io::read_double` für numerische Eingaben; definieren Sie für Datei- oder Protokolltext die Parsing-Regeln explizit im Skript.

## Numerische und Sammlungs-Helfer

| Funktion | Beschreibung |
| --- | --- |
| `abs(value)` | Gibt den Absolutwert eines numerischen Werts zurück. |
| `min(a, b)` | Gibt den kleineren von zwei numerischen Werten zurück. |
| `max(a, b)` | Gibt den größeren von zwei numerischen Werten zurück. |
| `len(value)` | Gibt die Elementanzahl einer Zeichenkette, eines Arrays oder eines Standardcontainers zurück. Bei einem Multiset wird die Gesamtanzahl aller Vorkommen zurückgegeben. |
| `range(int64 count)` | Akzeptiert eine `int64`-Anzahl und gibt ein `array<int>` mit `0` bis `count - 1` zurück. Eine negative Anzahl erzeugt ein leeres Array; eine Anzahl größer als `1000000` ist ein Laufzeitfehler. |

```VeroScript
int main()
{
	array<int> values = range(4);
	print("size={}", len(values));
	print("low={}, high={}, distance={}", min(-2, 5), max(-2, 5), abs(-9));
	return 0;
}
```

`len(value)` gibt einen nicht-negativen `int64`-Wert zurück (`0` bis `9223372036854775807`). Nullwerte, nicht unterstützte Typen und nicht darstellbare Längen melden einen Laufzeitfehler. Bestehende Containerabfragen wie `size`, `capacity` und Elementanzahlen geben ebenfalls `int64` zurück. Verwenden Sie `int64` für Längen und lineare Indizes. Die Zuweisung eines Ergebnisses an `int` führt die reguläre geprüfte numerische Konvertierung aus und schlägt fehl, wenn der Wert nicht passt; ein breiterer Typ hebt native Allokations- oder Backend-Containerlimits nicht auf.

## Umgebung, Zeit und Ablaufsteuerung

| Funktion | Beschreibung |
| --- | --- |
| `std::environment::getenv(name)` | Liest eine Umgebungsvariable des Host-Prozesses; eine fehlende Variable liefert eine leere Zeichenkette. Der Name darf nicht leer sein. |
| `std::environment::setenv(name, value)` | `setenv(name, "")` speichert einen vorhandenen leeren Wert. Verwenden Sie `unsetenv` zum Löschen; das Löschen einer nicht vorhandenen Variablen ist erfolgreich. `try_getenv` unterscheidet fehlende von leeren Werten. Namen müssen nicht-leer sein und dürfen kein `=` oder NUL enthalten; Werte dürfen kein NUL enthalten. Windows-Umgebungsnamen behalten die plattformübliche Groß-/Kleinschreibungs-Unabhängigkeit; POSIX-Namen bleiben groß-/kleinschreibungssensitiv. |
| `std::chrono::now()` | Gibt die Anzahl der Sekunden seit der Unix-Epoche gemäß Systemuhr als `double` zurück. |
| `std::chrono::steady_now()` | Gibt einen monotonen Uhrwert in Sekunden zurück. Verwenden Sie Differenzen zwischen Messungen für Zeitspannen; es handelt sich nicht um einen Wanduhr-Zeitstempel. |
| `std::this_thread::sleep(milliseconds)` | Pausiert den aktuellen Skript-Thread für die angegebene Anzahl an Millisekunden. Das Argument muss nicht-negativ sein. |
| `assert(condition[, message])` | Erfordert eine `bool`-Bedingung und eine optionale `string`-Nachricht. Bei `false` wird ein Laufzeitfehler gemeldet; bei `true` erfolgt keine Ausgabe. |
| `exit(code)` | Fordert die Beendigung des Skripts mit dem angegebenen ganzzahligen Exit-Code an. |

```VeroScript
int main()
{
	std::environment::setenv("VERO_MODE", "docs");
	print(std::environment::getenv("VERO_MODE"));

	double started = std::chrono::steady_now();
	std::this_thread::sleep(1);
	assert(std::chrono::steady_now() >= started);
	exit(0);
	return 0;
}
```

`assert` akzeptiert ein oder zwei Argumente. Das erste Argument muss vom Typ `bool` sein; falls vorhanden, muss das zweite Argument vom Typ `string` sein. Im Fehlerfall wird eine nicht-leere Nachricht in die Diagnose aufgenommen. Eine leere Nachricht verwendet die Standard-Assertion-Diagnose. Der Fehler ist ein Laufzeitfehler und keine Skript-Ausnahme, sodass er weder von `catch (...)` noch von einem typisierten Handler abgefangen wird.

Umgebungsvariablen gehören zum Host-Prozess. Ob eine Änderung spätere Host-Logik beeinflusst, hängt von der Host-Plattform und dem Einbettungsmodus ab.

## Standardeingabe

| Funktion | Beschreibung |
| --- | --- |
| `std::io::read_token()` | Liest das nächste durch Leerraum begrenzte Token aus der Standardeingabe. |
| `std::io::read_string()` | Liest das nächste Zeichenketten-Token. |
| `std::io::read_int()` | Liest und parst das nächste Ganzzahl-Token. |
| `std::io::read_double()` | Liest und parst das nächste Gleitkomma-Token. |
| `std::io::read_bool()` | Liest und parst `true` oder `false`. |

Das Eingabeende oder ein ungültiges Token erzeugt eine Diagnose. Diese Funktionen sind für einfache Befehlszeileneingaben vorgesehen; komplexere Eingabeprotokolle gehören in den Host oder in die dateiorientierten APIs der Standardbibliothek.

## Nur für die Implementierung reservierte Namen

Namen, die mit `__` beginnen (zum Beispiel `__read_file` und `__format`), sind für Compiler, Laufzeitumgebung und die Implementierung der Standardbibliothek reserviert. Gewöhnliche Skriptmodule können sie nicht aufrufen; verwenden Sie stattdessen die öffentlichen Funktionen aus der [Referenz der Standardbibliothek](index.md).

- [Grundlagen der Standardbibliothek](foundation.md)

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/standard-library/builtins.md) · [de-DE](builtins.md) · [es-ES](../../es-ES/standard-library/builtins.md) · [fr-FR](../../fr-FR/standard-library/builtins.md) · [it-IT](../../it-IT/standard-library/builtins.md) · [ja-JP](../../ja-JP/standard-library/builtins.md) · [ko-KR](../../ko-KR/standard-library/builtins.md) · [pt-BR](../../pt-BR/standard-library/builtins.md) · [ru-RU](../../ru-RU/standard-library/builtins.md) · [zh-CN](../../zh-CN/standard-library/builtins.md) · [zh-TW](../../zh-TW/standard-library/builtins.md)
