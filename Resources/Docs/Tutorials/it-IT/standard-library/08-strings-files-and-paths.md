# 08: Stringhe, file e percorsi

Questo tutorial completa una piccola attività: leggere un file di testo, ripulirne il contenuto e scrivere il risultato in un altro file, combinando i moduli string, I/O e path.

## Passaggio 1: preparare la directory di lavoro

Creare `input.txt` accanto allo script:

```text
  VeroScript
  is practical
```

Creare `clean_text.vs`:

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

`io.vs` gestisce file e directory, `path.vs` unisce i percorsi e `string.vs` ripulisce il testo. Mantenere separate queste responsabilità evita logica di percorso scritta a mano e helper di stringa ripetuti.

## Passaggio 2: eseguire e ispezionare il risultato

```powershell
veroscript --check clean_text.vs
veroscript clean_text.vs
Get-Content output/clean.txt
```

Il file di output è privo di spazi bianchi ASCII iniziali e finali. `trim` rimuove i byte da `0x09` a `0x0D` e lo spazio (`0x20`) solo alle estremità, preservando i byte interni e non ASCII. `is_file` segue i collegamenti simbolici e segnala se l'input si risolve in un file regolare. `read_file` e `write_file` risolvono i percorsi relativi dalla directory di lavoro corrente, quindi prestare attenzione a dove viene eseguito il comando nel terminale.

## Passaggio 3: elaborare le singole righe

Quando ciascuna riga richiede un trattamento separato, suddividere e riunire il testo:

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

Il testo su Windows può usare `\r\n`. Se l'input può provenire da più piattaforme, gestire esplicitamente `\r` anziché presumere una sola convenzione di fine riga.

## Passaggio 4: formattare il risultato

Dopo aver elaborato il file, spesso è utile un riepilogo leggibile. `format` usa campi tra parentesi graffe e restituisce una stringa; la forma multi-argomento di `print` usa lo stesso dialetto:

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

Usare `formatf` o `printf` quando servono conversioni in stile printf. Non inserire sintassi `%d` o `%.2f` in una stringa di `format`. Vedere [Comportamento delle stringhe nel linguaggio](../../../../../VeroScript/Resources/Docs/User/it-IT/language-basics/strings.md#formatting) per campi, larghezza, precisione e conversioni.

## Esercizi

1. Cambiare l'estensione di output in `.clean.txt` con `std::filesystem::change_extension`.
2. Stampare `std::filesystem::basename`, `dirname` ed `extension` del file di input.
3. Se l'output esiste, accodare un record di elaborazione con `std::io::append_file`.
4. Generare il riepilogo con `format`, poi provare a usare `formatf` per stampare una durata con due cifre decimali.
5. Eliminare `output/clean.txt`, verificare `output` con `std::filesystem::is_directory`, poi rimuovere la directory vuota con `std::filesystem::remove_dir`.

Confrontare con [`examples/path_helpers.vs`](../../../../../VeroScript/Resources/Scripts/examples/path_helpers.vs). Le API complete si trovano in [I/O](../../../../../VeroScript/Resources/Docs/User/it-IT/standard-library/io.md), [Percorsi](../../../../../VeroScript/Resources/Docs/User/it-IT/standard-library/path.md) e [Stringhe](../../../../../VeroScript/Resources/Docs/User/it-IT/standard-library/string.md).

Successivo: [Concorrenza ed eventi](09-concurrency-and-events.md).

<!-- docs-navigation -->

---

[Tutorial](../index.md)

Lingua: [en-US](../../en-US/standard-library/08-strings-files-and-paths.md) · [de-DE](../../de-DE/standard-library/08-strings-files-and-paths.md) · [es-ES](../../es-ES/standard-library/08-strings-files-and-paths.md) · [fr-FR](../../fr-FR/standard-library/08-strings-files-and-paths.md) · [it-IT](08-strings-files-and-paths.md) · [ja-JP](../../ja-JP/standard-library/08-strings-files-and-paths.md) · [ko-KR](../../ko-KR/standard-library/08-strings-files-and-paths.md) · [pt-BR](../../pt-BR/standard-library/08-strings-files-and-paths.md) · [ru-RU](../../ru-RU/standard-library/08-strings-files-and-paths.md) · [zh-CN](../../zh-CN/standard-library/08-strings-files-and-paths.md) · [zh-TW](../../zh-TW/standard-library/08-strings-files-and-paths.md)
