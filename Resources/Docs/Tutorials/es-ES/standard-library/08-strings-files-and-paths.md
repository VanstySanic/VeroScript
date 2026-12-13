# 08: Cadenas, archivos y rutas

Este tutorial realiza una pequeña tarea: leer un archivo de texto, limpiar su contenido y escribir el resultado en otro archivo. Utiliza conjuntamente los módulos de cadenas, E/S y rutas.

## Paso 1: preparar el directorio de trabajo

Crea `input.txt` junto al script:

```text
  VeroScript
  is practical
```

Crea `clean_text.vs`:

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

`io.vs` gestiona archivos y directorios, `path.vs` une rutas y `string.vs` limpia texto. Mantener separadas esas responsabilidades evita lógica manual de rutas y funciones repetidas de cadenas.

## Paso 2: ejecutar e inspeccionar el resultado

```powershell
veroscript --check clean_text.vs
veroscript clean_text.vs
Get-Content output/clean.txt
```

El archivo de salida tiene eliminados los espacios en blanco ASCII iniciales y finales. `trim` elimina los bytes `0x09` a `0x0D` y el espacio (`0x20`) únicamente en los extremos; conserva los bytes interiores y los no ASCII. `is_file` sigue enlaces simbólicos e informa si la entrada se resuelve en un archivo regular. `read_file` y `write_file` resuelven las rutas relativas desde el directorio de trabajo actual, así que presta atención al directorio desde el que se ejecuta el comando.

## Paso 3: procesar líneas individuales

Cuando cada línea requiere un tratamiento independiente, divide y vuelve a unir el texto:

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

El texto en Windows puede usar `\r\n`. Si la entrada puede proceder de varias plataformas, gestiona explícitamente `\r` en lugar de suponer una única convención de salto de línea.

## Paso 4: formatear el resultado

Después de procesar el archivo suele ser útil mostrar un resumen legible. `format` usa campos con llaves y devuelve una cadena; la forma de varios argumentos de `print` usa el mismo dialecto:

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

Usa `formatf` o `printf` cuando necesites conversiones al estilo `printf`. No pongas sintaxis `%d` o `%.2f` dentro de una cadena de `format`. Consulta [Comportamiento de cadenas en el lenguaje](../../../../../VeroScript/Resources/Docs/User/es-ES/language-basics/strings.md#formatting) para campos, ancho, precisión y conversiones.

## Ejercicios

1. Cambia la extensión de salida a `.clean.txt` con `std::filesystem::change_extension`.
2. Imprime `std::filesystem::basename`, `dirname` y `extension` del archivo de entrada.
3. Si la salida existe, añade un registro de procesamiento con `std::io::append_file`.
4. Genera el resumen con `format` y prueba luego `formatf` para imprimir una duración con dos decimales.
5. Elimina `output/clean.txt`, comprueba `output` con `std::filesystem::is_directory` y elimina el directorio vacío con `std::filesystem::remove_dir`.

Compara con [`examples/path_helpers.vs`](../../../../../VeroScript/Resources/Scripts/examples/path_helpers.vs). Las API completas están en [E/S](../../../../../VeroScript/Resources/Docs/User/es-ES/standard-library/io.md), [Rutas](../../../../../VeroScript/Resources/Docs/User/es-ES/standard-library/path.md) y [Cadenas](../../../../../VeroScript/Resources/Docs/User/es-ES/standard-library/string.md).

Siguiente: [Concurrencia y eventos](09-concurrency-and-events.md).

<!-- docs-navigation -->

---

[Tutoriales](../index.md)

Idioma: [en-US](../../en-US/standard-library/08-strings-files-and-paths.md) · [de-DE](../../de-DE/standard-library/08-strings-files-and-paths.md) · [es-ES](08-strings-files-and-paths.md) · [fr-FR](../../fr-FR/standard-library/08-strings-files-and-paths.md) · [it-IT](../../it-IT/standard-library/08-strings-files-and-paths.md) · [ja-JP](../../ja-JP/standard-library/08-strings-files-and-paths.md) · [ko-KR](../../ko-KR/standard-library/08-strings-files-and-paths.md) · [pt-BR](../../pt-BR/standard-library/08-strings-files-and-paths.md) · [ru-RU](../../ru-RU/standard-library/08-strings-files-and-paths.md) · [zh-CN](../../zh-CN/standard-library/08-strings-files-and-paths.md) · [zh-TW](../../zh-TW/standard-library/08-strings-files-and-paths.md)
