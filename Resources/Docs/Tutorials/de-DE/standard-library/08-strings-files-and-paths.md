# 08: Zeichenketten, Dateien und Pfade

Dieses Tutorial erledigt eine kleine Aufgabe: eine Textdatei lesen, ihren Inhalt bereinigen und das Ergebnis in eine andere Datei schreiben. Dabei werden die Module für Zeichenketten, E/A und Pfade gemeinsam eingesetzt.

## Schritt 1: Das Arbeitsverzeichnis vorbereiten

Erstellen Sie `input.txt` neben dem Skript:

```text
  VeroScript
  is practical
```

Erstellen Sie `clean_text.vs`:

```VeroScript
import "io.vs";
import "path.vs";
import "string.vs";

int main()
{
	string input_path = "input.txt";
	string output_path = std::filesystem::join_path("output", "clean.txt");

	if (!std::filesystem::is_file(input_path))
	{
		print("missing: " + input_path);
		return 1;
	}

	std::filesystem::mkdir(std::filesystem::dirname(output_path));
	string content = std::io::read_file(input_path);
	string cleaned = std::strings::trim(content);
	std::io::write_file(output_path, cleaned + "\n");

	print("wrote " + output_path);
	return 0;
}
```

`io.vs` verwaltet Dateien und Verzeichnisse, `path.vs` setzt Pfade zusammen und `string.vs` bereinigt Text. Diese klare Trennung vermeidet handgeschriebene Pfadlogik und wiederholte Zeichenketten-Hilfsfunktionen.

## Schritt 2: Ausführen und Ergebnis prüfen

```powershell
veroscript --check clean_text.vs
veroscript clean_text.vs
Get-Content output/clean.txt
```

In der Ausgabedatei wurden führende und nachfolgende ASCII-Leerzeichen entfernt. `trim` entfernt Bytes von `0x09` bis `0x0D` sowie Leerzeichen (`0x20`) nur an den Rändern; innere Bytes und Nicht-ASCII-Bytes bleiben unverändert. `is_file` folgt symbolischen Links und meldet, ob die Eingabe auf eine reguläre Datei verweist. `read_file` und `write_file` lösen relative Pfade vom aktuellen Arbeitsverzeichnis aus auf – achten Sie also darauf, in welchem Verzeichnis der Terminalbefehl ausgeführt wird.

## Schritt 3: Einzelne Zeilen verarbeiten

Wenn jede Zeile separat behandelt werden muss, zerlegen Sie den Text und setzen ihn wieder zusammen:

```VeroScript
import "io.vs";
import "string.vs";

int main()
{
	string content = std::io::read_file("input.txt");
	array<string> lines = std::strings::split(content, "\n");
	array<string> cleaned = array<string>();

	for (string line : lines)
	{
		if (std::strings::trim(line) != "")
		{
			cleaned.push(std::strings::trim(line));
		}
	}

	std::io::write_file(
		"clean-lines.txt",
		std::strings::join(cleaned, "\n") + "\n");
	return 0;
}
```

Textdateien unter Windows verwenden häufig `\r\n`. Wenn Eingaben von mehreren Plattformen stammen können, behandeln Sie `\r` explizit, statt eine einzelne Zeilenumbruchkonvention vorauszusetzen.

## Schritt 4: Das Ergebnis formatieren

Nach der Verarbeitung der Datei ist oft eine gut lesbare Zusammenfassung hilfreich. `format` verwendet geschweifte Platzhalter und gibt eine Zeichenkette zurück; die mehrargumentige Form von `print` nutzt denselben Dialekt:

```VeroScript
import "string.vs";

int main()
{
	string path = "output/clean.txt";
	int line_count = 2;
	string summary = format("wrote {}, lines={}", path, line_count);
	print(summary);
	printf("status=%s%%\n", "100");
	return 0;
}
```

Verwenden Sie `formatf` oder `printf`, wenn Konvertierungen im `printf`-Stil erforderlich sind. Schreiben Sie keine `%d`- oder `%.2f`-Syntax in eine `format`-Zeichenkette. Siehe [Sprachverhalten von Zeichenketten](../../../../../VeroScript/Resources/Docs/User/de-DE/language-basics/strings.md#formatting) für Felder, Breite, Genauigkeit und Konvertierungen.

## Übungen

1. Ändern Sie die Ausgabeendung mit `std::filesystem::change_extension` auf `.clean.txt`.
2. Geben Sie `std::filesystem::basename`, `dirname` und `extension` der Eingabedatei aus.
3. Wenn die Ausgabedatei existiert, hängen Sie mit `std::io::append_file` einen Verarbeitungsvermerk an.
4. Erzeugen Sie die Zusammenfassung mit `format` und geben Sie anschließend mit `formatf` eine Dauer mit zwei Nachkommastellen aus.
5. Löschen Sie `output/clean.txt`, prüfen Sie `output` mit `std::filesystem::is_directory` und entfernen Sie das leere Verzeichnis anschließend mit `std::filesystem::remove_dir`.

Vergleichen Sie [`examples/path_helpers.vs`](../../../../../VeroScript/Resources/Scripts/examples/path_helpers.vs). Die vollständigen APIs finden Sie unter [E/A](../../../../../VeroScript/Resources/Docs/User/de-DE/standard-library/io.md), [Pfade](../../../../../VeroScript/Resources/Docs/User/de-DE/standard-library/path.md) und [Zeichenketten](../../../../../VeroScript/Resources/Docs/User/de-DE/standard-library/string.md).

Weiter: [Nebenläufigkeit und Ereignisse](09-concurrency-and-events.md).

<!-- docs-navigation -->

---

[Tutorials](../index.md)

Sprache: [en-US](../../en-US/standard-library/08-strings-files-and-paths.md) · [de-DE](08-strings-files-and-paths.md) · [es-ES](../../es-ES/standard-library/08-strings-files-and-paths.md) · [fr-FR](../../fr-FR/standard-library/08-strings-files-and-paths.md) · [it-IT](../../it-IT/standard-library/08-strings-files-and-paths.md) · [ja-JP](../../ja-JP/standard-library/08-strings-files-and-paths.md) · [ko-KR](../../ko-KR/standard-library/08-strings-files-and-paths.md) · [pt-BR](../../pt-BR/standard-library/08-strings-files-and-paths.md) · [ru-RU](../../ru-RU/standard-library/08-strings-files-and-paths.md) · [zh-CN](../../zh-CN/standard-library/08-strings-files-and-paths.md) · [zh-TW](../../zh-TW/standard-library/08-strings-files-and-paths.md)
