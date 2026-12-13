# E/A-Modul

Moduldatei: `io.vs`

Importieren mit:

```VeroScript
import "io.vs";
```

## Dateien und Verzeichnisse

| Funktion | Beschreibung |
| --- | --- |
| `std::io::read_file(string path)` | Liest eine vollständige Textdatei. |
| `std::io::write_file(string path, string content)` | Überschreibt eine Textdatei. |
| `std::io::append_file(string path, string content)` | Hängt Text an und erstellt die Datei, falls sie fehlt. |
| `std::io::read_bytes(string path)` | Liest die vollständige Datei in einen eigenen Bytepuffer. |
| `std::io::read_bytes(string path, int64 max_bytes)` | Liest Bytes mit explizitem Maximum; überschüssige Eingaben sind ein Fehler. |
| `std::io::write_bytes(string path, region source)` | Überschreibt mit Bytes aus einem Puffer oder einer Ansicht. |
| `std::io::append_bytes(string path, region source)` | Hängt Bytes aus einem Puffer oder einer Ansicht an. |
| `std::filesystem::exists(string path)` | Prüft, ob ein Pfad existiert. |
| `std::filesystem::delete_file(string path)` | Löscht eine Datei. |
| `std::filesystem::is_file(string path)` | Prüft, ob der Pfad auf eine reguläre Datei verweist. |
| `std::filesystem::is_directory(string path)` | Prüft, ob der Pfad auf ein Verzeichnis verweist. |
| `std::filesystem::remove_dir(string path)` | Entfernt ein einzelnes leeres Verzeichnis. |
| `std::filesystem::list_dir(string path)` | Gibt ein Array mit den Namen der Verzeichniseinträge zurück. |
| `std::filesystem::mkdir(string path)` | Erstellt ein Verzeichnis samt übergeordneten Verzeichnissen. |
| `std::filesystem::cwd()` | Gibt das aktuelle Arbeitsverzeichnis zurück. |
| `std::filesystem::chdir(string path)` | Ändert das aktuelle Arbeitsverzeichnis. |

Der zugängliche Dateisystembereich hängt von den Host-Berechtigungen und dem aktuellen Arbeitsverzeichnis ab. Fehler beim Lesen, Schreiben, Löschen, Erstellen oder Wechseln eines Verzeichnisses werden zur Laufzeit gemeldet.
`std::filesystem::exists` gibt nur dann `false` zurück, wenn der Pfad nicht vorhanden ist; Prüffehler werden gemeldet. `std::filesystem::delete_file` akzeptiert Dateien und symbolische Links, lehnt jedoch tatsächliche Verzeichnisse ab. `std::filesystem::chdir` ändert das Arbeitsverzeichnis des Host-Prozesses und wirkt sich damit auf andere Sitzungen und Host-Code aus. Es erfordert sowohl die Berechtigung zum Schreiben von Umgebungsvariablen als auch zum Ändern des Prozessverzeichnisses. Native C++-Hosts setzen `FScriptCapabilities::bAllowProcessDirectoryChange`; C-, C#- und Python-Hosts gewähren `PROCESS_DIRECTORY_CHANGE` über ihre Skript-Fähigkeitsmaske.

`std::filesystem::is_file` und `std::filesystem::is_directory` folgen symbolischen Links, geben `false` für fehlende Pfade zurück und erfordern Dateileserechte. Andere Prüffehler werden gemeldet. `std::filesystem::remove_dir` erfordert Dateilöschrechte, gibt `false` für einen fehlenden Pfad zurück und lehnt Dateien, nicht-leere Verzeichnisse sowie symbolische Links auf Verzeichnisse ab. Inhalte werden nicht rekursiv gelöscht.

## Standardeingabe

| Funktion | Beschreibung |
| --- | --- |
| `std::io::read_line()` | Liest eine Zeile ohne abschließenden Zeilenumbruch; gibt bei EOF eine leere Zeichenkette zurück. |
| `std::io::try_read_line()` | Gibt nur bei normalem EOF ein leeres `optional` zurück. |
| `std::io::try_read_token()` | Gibt das nächste Token zurück, oder ein leeres `optional` bei normalem EOF. |
| `std::io::pause()` | Wartet auf eine Eingabezeile; kehrt bei EOF in einem nicht-interaktiven Host sofort zurück. |
| `std::io::read_token()` | Liest das nächste durch Leerraum getrennte Token. |
| `std::io::read_string()` | Liest ein Zeichenketten-Token. |
| `std::io::read_int()` | Liest ein Ganzzahl-Token. |
| `std::io::read_double()` | Liest ein Gleitkomma-Token. |
| `std::io::read_bool()` | Liest ein Wahrheitswert-Token. |

Token-Eingabefunktionen lesen durch Leerraum getrennte Werte ein. Verwenden Sie `std::io::read_line`, wenn die gesamte Zeile relevant ist, und eine typisierte `read_*`-Funktion, wenn Werte einzeln gelesen werden sollen.


- [Grundlagen der Standardbibliothek](foundation.md)

`region` bezeichnet die Überladungen für `buffer`, `view` und `readonly_view`. Dateilesevorgänge lehnen Verzeichnisse einschließlich leerer Verzeichnisse ab. Byte-E/A-Limits, das Verhalten bei expliziter Null und EOF-Verträge sind in der [Grundlagenreferenz](foundation.md#io-contract) festgelegt.

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/de-DE/index.md)

Sprache: [en-US](../../en-US/standard-library/io.md) · [de-DE](io.md) · [es-ES](../../es-ES/standard-library/io.md) · [fr-FR](../../fr-FR/standard-library/io.md) · [it-IT](../../it-IT/standard-library/io.md) · [ja-JP](../../ja-JP/standard-library/io.md) · [ko-KR](../../ko-KR/standard-library/io.md) · [pt-BR](../../pt-BR/standard-library/io.md) · [ru-RU](../../ru-RU/standard-library/io.md) · [zh-CN](../../zh-CN/standard-library/io.md) · [zh-TW](../../zh-TW/standard-library/io.md)
