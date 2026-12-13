# 11: Отладка и генерация AOT

Это пособие охватывает две задачи этапа поставки: использование отладчика для инспекции скрипта и выбор цели AOT для автономной или нативной сборки.

## Шаг 1: подготовьте скрипт для наблюдения

```VeroScript
int calculate(int value)
{
	int result = value * 2;
	return result + 1;
}

int main()
{
	int input = 20;
	int output = calculate(input);
	print(output);
	return 0;
}
```

Сохраните его как `debug_demo.vs`, затем проверьте обычным способом:

```powershell
veroscript --check debug_demo.vs
```

## Шаг 2: запустите сессию отладки DAP

Режим стандартного ввода/вывода подходит для запуска и управления со стороны редактора или другого клиента отладки:

```powershell
veroscript --debug debug_demo.vs
```

Для клиента, подключающегося по TCP:

```powershell
veroscript --debug --dap-port=4711 --dap-bind=127.0.0.1 debug_demo.vs
```

Настройте точки останова, пошаговое выполнение и просмотр переменных в клиенте. Отладка использует путь отладки VM, поэтому не используйте поведение под отладкой для замеров производительности обычного выполнения.

Устанавливайте точки останова на активном коде. В клиенте DAP отправляйте их через `setBreakpoints`. Точка останова, установленная до запуска, находится в состоянии ожидания; после загрузки программы клиент получает событие `breakpoint` с `reason: "changed"` и тем же идентификатором точки останова. Всегда используйте возвращённое состояние подтверждения и номер строки. Строка, исключённая через `#if`, выходящая за пределы исходника или не имеющая исполняемого кода, остаётся неподтверждённой.

## Шаг 3: сгенерируйте исходный код AOT

Когда скрипту не нужна динамическая загрузка, выберите целевой язык генерации, соответствующий хосту развёртывания. По умолчанию используется C++17:

```powershell
veroscript aot debug_demo.vs -o generated.cpp
```

`generated.cpp` не является скомпонованным исполняемым файлом. Проекту хоста по-прежнему требуются совместимый компилятор C++17 и поддержка среды выполнения VeroScript. Изучите сгенерированный файл и соберите его в целевом проекте, а не пытайтесь запускать его напрямую.

Для автономной программы Python выберите Python явно. Сгенерированная программа требует CPython 3.11–3.15 и не загружает VM VeroScript:

```powershell
veroscript aot --target=python debug_demo.vs -o generated.py
python generated.py
```

Для сгенерированного проекта C# или развёртывания NativeAOT выберите C# и создайте пакет:

```powershell
veroscript aot --target=csharp debug_demo.vs --output-dir generated-csharp --bundle-name Demo
dotnet publish generated-csharp/Demo.csproj -c Release
```

Прочитайте [Python AOT](../../../../../Extensions/Language/Python/Resources/Docs/User/ru-RU/aot.md) и [C# AOT](../../../../../Extensions/Language/CSharp/Resources/Docs/User/ru-RU/aot.md) о поддерживаемых подмножествах и намеренных исключениях. Преобразование AOT завершается диагностикой, если выбранная цель не может сохранить семантику конструкции.

## Выбор режима

- Быстрые итерации, горячая перезагрузка и интерактивная отладка: VM или бэкенд `mixed` по умолчанию.
- Точки останова и инспекция переменных: `--debug`.
- Интеграция в нативную сборку: используйте C++ AOT и проверьте привязки хоста и поведение многопоточности в целевом проекте.
- Автономный исходный код Python: используйте `--target=python` и протестируйте с целевой версией Python.
- Сгенерированный исходный код .NET или NativeAOT: используйте `--target=csharp` и соберите сгенерированный пакет.

## Упражнения

1. Установите точку останова внутри `calculate` и проверьте `input` и `result`.
2. Измените входное значение и сравните обычный и отладочный вывод.
3. Сгенерируйте C++ AOT для скрипта, использующего массивы, и убедитесь, что целевой проект его компилирует.
4. Сгенерируйте вывод Python или C# для того же скрипта и сравните диагностику поддерживаемых границ каждой цели.

См. [Отладку](../../../../../VeroScriptTooling/Resources/Docs/User/ru-RU/debugging.md), [C++ AOT](../../../../../Extensions/Language/Cpp/Resources/Docs/User/ru-RU/aot.md), [Python AOT](../../../../../Extensions/Language/Python/Resources/Docs/User/ru-RU/aot.md) и [C# AOT](../../../../../Extensions/Language/CSharp/Resources/Docs/User/ru-RU/aot.md). Далее: [Привязки хоста и интеграция скриптов](../advanced/12-host-bindings.md).

<!-- docs-navigation -->

---

[Учебные пособия](../index.md)

Язык: [en-US](../../en-US/toolchain/11-debugging-and-aot.md) · [de-DE](../../de-DE/toolchain/11-debugging-and-aot.md) · [es-ES](../../es-ES/toolchain/11-debugging-and-aot.md) · [fr-FR](../../fr-FR/toolchain/11-debugging-and-aot.md) · [it-IT](../../it-IT/toolchain/11-debugging-and-aot.md) · [ja-JP](../../ja-JP/toolchain/11-debugging-and-aot.md) · [ko-KR](../../ko-KR/toolchain/11-debugging-and-aot.md) · [pt-BR](../../pt-BR/toolchain/11-debugging-and-aot.md) · [ru-RU](11-debugging-and-aot.md) · [zh-CN](../../zh-CN/toolchain/11-debugging-and-aot.md) · [zh-TW](../../zh-TW/toolchain/11-debugging-and-aot.md)
