# 08: Строки, файлы и пути

В этом пособии решается небольшая практическая задача: прочитать текстовый файл, очистить его содержимое и записать результат в другой файл. Для этого совместно используются модули строк, ввода-вывода и путей.

## Шаг 1: подготовьте рабочий каталог

Создайте `input.txt` рядом со скриптом:

```text
  VeroScript
  is practical
```

Создайте `clean_text.vs`:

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

`io.vs` работает с файлами и каталогами, `path.vs` объединяет пути, а `string.vs` очищает текст. Разделение этих обязанностей избавляет от ручной логики работы с путями и дублирующихся строковых помощников.

## Шаг 2: запустите и проверьте результат

```powershell
veroscript --check clean_text.vs
veroscript clean_text.vs
Get-Content output/clean.txt
```

В выходном файле удалены начальные и конечные пробельные символы ASCII. `trim` удаляет байты с `0x09` по `0x0D` и пробел (`0x20`) только по краям, сохраняя внутренние и не-ASCII байты. `is_file` следует по символическим ссылкам и сообщает, разрешается ли входной путь в обычный файл. `read_file` и `write_file` разрешают относительные пути от текущего рабочего каталога, поэтому обращайте внимание на каталог запуска команды в терминале.

## Шаг 3: обработайте отдельные строки

Когда каждую строку нужно обработать отдельно, разбейте и снова объедините текст:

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

В Windows текст может использовать `\r\n`. Если входные данные могут поступать с разных платформ, обрабатывайте `\r` явно вместо допущения одного формата переводов строк.

## Шаг 4: отформатируйте результат

После обработки файла часто полезно вывести читаемую сводку. `format` использует поля в фигурных скобках и возвращает строку; многоаргументная форма `print` использует тот же диалект:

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

Используйте `formatf` или `printf`, когда требуются преобразования в стиле `printf`. Не помещайте синтаксис `%d` или `%.2f` в строку `format`. Подробнее о полях, ширине, точности и преобразованиях см. в [Поведении строк в языке](../../../../../VeroScript/Resources/Docs/User/ru-RU/language-basics/strings.md#formatting).

## Упражнения

1. Измените расширение выходного файла на `.clean.txt` с помощью `std::filesystem::change_extension`.
2. Выведите `std::filesystem::basename`, `dirname` и `extension` входного файла.
3. Если выходной файл существует, допишите запись об обработке с помощью `std::io::append_file`.
4. Сформируйте сводку с помощью `format`, затем попробуйте использовать `formatf` для вывода длительности с двумя знаками после запятой.
5. Удалите `output/clean.txt`, проверьте `output` с помощью `std::filesystem::is_directory`, затем удалите пустой каталог с помощью `std::filesystem::remove_dir`.

Сравните с [`examples/path_helpers.vs`](../../../../../VeroScript/Resources/Scripts/examples/path_helpers.vs). Полные API см. в [Вводе-выводе](../../../../../VeroScript/Resources/Docs/User/ru-RU/standard-library/io.md), [Путях](../../../../../VeroScript/Resources/Docs/User/ru-RU/standard-library/path.md) и [Строках](../../../../../VeroScript/Resources/Docs/User/ru-RU/standard-library/string.md).

Далее: [Конкурентность и события](09-concurrency-and-events.md).

<!-- docs-navigation -->

---

[Учебные пособия](../index.md)

Язык: [en-US](../../en-US/standard-library/08-strings-files-and-paths.md) · [de-DE](../../de-DE/standard-library/08-strings-files-and-paths.md) · [es-ES](../../es-ES/standard-library/08-strings-files-and-paths.md) · [fr-FR](../../fr-FR/standard-library/08-strings-files-and-paths.md) · [it-IT](../../it-IT/standard-library/08-strings-files-and-paths.md) · [ja-JP](../../ja-JP/standard-library/08-strings-files-and-paths.md) · [ko-KR](../../ko-KR/standard-library/08-strings-files-and-paths.md) · [pt-BR](../../pt-BR/standard-library/08-strings-files-and-paths.md) · [ru-RU](08-strings-files-and-paths.md) · [zh-CN](../../zh-CN/standard-library/08-strings-files-and-paths.md) · [zh-TW](../../zh-TW/standard-library/08-strings-files-and-paths.md)
