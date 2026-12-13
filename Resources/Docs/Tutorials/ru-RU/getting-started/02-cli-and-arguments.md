# 02: Проверка, запуск и чтение аргументов

Как только скрипт начинает принимать разные входные данные, жёстко прописывать их в коде становится неудобно. В этом пособии мы считаем аргументы командной строки и используем `--check` для проверки программы перед запуском.

## Шаг 1: примите аргументы

Создайте `argv_echo.vs`:

```VeroScript
int main(string[] args)
{
	print("argc=" + to_string(len(args)));
	for (int i = 0; i < len(args); i = i + 1)
	{
		print(args[i]);
	}
	return 0;
}
```

`main(string[] args)` получает аргументы, переданные после пути к скрипту. Имя файла скрипта не включается в `args`, поэтому `len(args)` равно числу значений, переданных скрипту.

## Шаг 2: передайте аргументы

```powershell
veroscript --check argv_echo.vs
veroscript argv_echo.vs red blue
```

Вывод будет похож на:

```text
argc=2
red
blue
```

Аргументы поступают в виде строк. Числовые преобразования вроде `to_int` принимают числовые или логические значения; они не разбирают строки. Если аргумент должен содержать число, определите и проверьте его текстовый формат перед вычислениями. См. [Функции преобразования](../../../../../VeroScript/Resources/Docs/User/ru-RU/standard-library/builtins.md#conversions).

## Шаг 3: создайте утилиту приветствия

Сохраните следующую программу как `greet.vs` в том же каталоге, что и `argv_echo.vs`:

```VeroScript
int main(string[] args)
{
	string name = "world";
	if (len(args) > 0)
	{
		name = args[0];
	}

	print("hello, " + name);
	return 0;
}
```

Проверьте программу, затем запустите её без аргументов и с аргументом:

```powershell
veroscript --check greet.vs
veroscript greet.vs
veroscript greet.vs VeroScript
```

Первый запуск использует значение по умолчанию; второй — первый переданный аргумент.

## Шаг 4: выберите бэкенд выполнения

Обычное выполнение по умолчанию использует бэкенд `mixed`. Вы можете указать бэкенд явно при сравнении режимов выполнения:

```powershell
veroscript --vm-backend=vs-bytecode --backend=vm argv_echo.vs one two
veroscript --jit-backend="/path/to/Jit" --backend=jit argv_echo.vs one two
```

Используйте команду VM со встроенным интерпретатором среды выполнения. Перед запуском команды JIT замените `/path/to/Jit` на совместимый бэкенд; ошибка загрузки остановит выполнение до запуска скрипта. При успехе обе команды передадут `one` и `two` в `argv_echo.vs`, как и раньше. О значениях по умолчанию проекта, автоматическом выборе и отключении JIT см. [справочник политики бэкендов CLI](../../../../../VeroScriptCli/Resources/Docs/User/ru-RU/index.md#cli-backend-policy).

Отладка использует путь отладки VM. Пока запомните рабочий процесс: используйте `--check` при разработке, а бэкенд выбирайте только тогда, когда есть причина сравнить или ограничить выполнение.

## Упражнения

1. Если аргумент не передан, выведите `usage: greet.vs <name>` и верните ненулевой код.
2. Прочитайте второй аргумент, проверьте его наличие и выведите его длину с помощью `len`.
3. Сравните диагностику с `--lang en-US` и `--lang zh-CN`.

Далее: [Значения, условия и циклы](../language/03-values-and-control-flow.md).

Полный пример: [`examples/argv_echo.vs`](../../../../../VeroScript/Resources/Scripts/examples/argv_echo.vs). Подробнее о параметрах см. [справочник CLI](../../../../../VeroScriptCli/Resources/Docs/User/ru-RU/index.md).

Для сравнения производительности используйте обычный запуск с фиксированными входными данными и бэкендом и предусматривайте прогрев. Отладка, удерживаемая инициализация и ограниченная очистка используют VM; подходящие обычные функции в постоянных сессиях могут использовать выбранный JIT. Кэш байткода сокращает затраты на компиляцию при запуске. Поведение и ограничения кэша JIT в сессии описаны в [руководстве по встраиванию в C++](../../../../../Extensions/Language/Cpp/Resources/Docs/User/ru-RU/embedding.md#threads-and-hot-reload).

<!-- docs-navigation -->

---

[Учебные пособия](../index.md)

Язык: [en-US](../../en-US/getting-started/02-cli-and-arguments.md) · [de-DE](../../de-DE/getting-started/02-cli-and-arguments.md) · [es-ES](../../es-ES/getting-started/02-cli-and-arguments.md) · [fr-FR](../../fr-FR/getting-started/02-cli-and-arguments.md) · [it-IT](../../it-IT/getting-started/02-cli-and-arguments.md) · [ja-JP](../../ja-JP/getting-started/02-cli-and-arguments.md) · [ko-KR](../../ko-KR/getting-started/02-cli-and-arguments.md) · [pt-BR](../../pt-BR/getting-started/02-cli-and-arguments.md) · [ru-RU](02-cli-and-arguments.md) · [zh-CN](../../zh-CN/getting-started/02-cli-and-arguments.md) · [zh-TW](../../zh-TW/getting-started/02-cli-and-arguments.md)
