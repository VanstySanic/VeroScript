# 01: Генерация артефактов привязок C#

Сгенерируйте каталог привязок, справочник API, исходный код живой регистрации и мост AOT из одних и тех же управляемых объявлений. Семантический фронтенд анализирует исходный код на этапе сборки; он не создаёт сессию скрипта.

Используйте совместимые инструменты `veroscript-csharp-bindgen` и `veroscript` в PATH, доступный для записи рабочий каталог урока и проект хоста .NET, совместимый с выбранным SDK. Выполняйте все команды из этого каталога. Генерация создаёт входные файлы сборки; компиляция хоста и регистрация обратных вызовов выполняются отдельными шагами.

Приведённый ниже запуск AOT использует сгенерированный проект `net8.0`. Установите .NET SDK, способный собрать эту цель, и совместимую среду выполнения .NET для её запуска.

## Шаг 1: подготовьте входные файлы

Сохраните объявление хоста как `HostApi.cs`:

```csharp
public sealed class HostApi
{
	public static int Add(int left, int right)
	{
		return left + right;
	}
}
```

Сохраните вызывающий скрипт как `app.vs`:

```VeroScript
int main()
{
	print(HostApi::Add(20, 22));
	return 0;
}
```

## Шаг 2: сгенерируйте живую регистрацию

```powershell
veroscript-csharp-bindgen HostApi.cs `
	--catalog generated/bindings.json `
	--registration generated/Bindings.g.cs `
	--api-reference generated/Bindings.vs.txt
veroscript bindings validate generated/bindings.json
```

Ожидайте появления `bindings.json`, `Bindings.g.cs` и `Bindings.vs.txt`. Скомпилируйте исходный код регистрации вместе с управляемым C# SDK и исходным `HostApi.cs` и вызовите сгенерированную точку входа регистрации до загрузки скрипта. Каталог описывает интерфейс; он не предоставляет обратные вызовы времени выполнения. Настроенный хост при запуске этого скрипта выведет `42` и вернёт ноль.

В настроенном хосте VM вызовите эту сгенерированную точку входа перед загрузкой `app.vs`; `session` — существующий экземпляр `VeroScriptSession` хоста:

```csharp
VeroScript.GeneratedBindings.VeroScriptCSharpBindings.Register(session);
```

## Шаг 3: сгенерируйте мост AOT

```powershell
veroscript-csharp-bindgen HostApi.cs `
	--catalog generated/bindings.json `
	--aot-bridge generated/Bindings.Aot.g.cs
veroscript aot --target=csharp app.vs `
	--binding-catalog generated/bindings.json `
	--output-dir generated/app --bundle-name App
```

Скомпилируйте `HostApi.cs`, `Bindings.Aot.g.cs` и все сгенерированные единицы приложения в одном проекте .NET. Мост выполняет прямые управляемые вызовы без `VeroScriptInterop`. Сохраните зависимости времени выполнения сгенерированного проекта; одна лишь генерация исходников не создаёт исполняемый файл.

Сгенерированный `generated/app/App.csproj` задаёт `EnableDefaultCompileItems=false` и явно перечисляет сгенерированные единицы. Добавьте следующий элемент `ItemGroup` внутрь элемента `Project`, сохранив существующие элементы. Пути указаны относительно `App.csproj`:

```xml
<ItemGroup>
	<Compile Include="../../HostApi.cs" />
	<Compile Include="../Bindings.Aot.g.cs" />
</ItemGroup>
```

Запустите управляемое приложение из каталога урока. Ожидаемый вывод — `42` с кодом возврата ноль:

```powershell
dotnet run --project generated/app/App.csproj --configuration Release
```

Используйте `Bindings.Aot.g.cs` в этом проекте AOT. `Bindings.g.cs` относится к хосту VM из шага 2. Повторная генерация пакета заменяет `App.csproj`; повторно примените эти дополнительные включения после перегенерации.

## Шаг 4: сгенерируйте целый проект

Создайте `Models/State.cs` со следующим объявлением; сохраните `HostApi.cs` из шага 1:

```csharp
public enum HostState
{
	Ready,
	Done
}
```

```powershell
veroscript-csharp-bindgen HostApi.cs Models/State.cs `
	--catalog generated/bindings.json `
	--registration generated/Bindings.g.cs `
	--aot-bridge generated/Bindings.Aot.g.cs `
	--api-reference-dir generated/api `
	--manifest generated/bindings.manifest.json
```

Передайте оба файла вместе, затем используйте каталог, регистрацию, мост, справочники и манифест из одного запуска. Частичные (`partial`) и связанные объявления объединяются до вывода. Файлы с одинаковым базовым именем получают стабильные суффиксы хеша пути.

Если вы пересобираете приложение AOT после этого шага генерации проекта, сначала повторите команду AOT из шага 3 с новым объединённым каталогом. Снова добавьте входные файлы проекта, включая `<Compile Include="../../Models/State.cs" />`, перед сборкой. Храните каталог, мост, объявления хоста и сгенерированное приложение из одного и того же набора входных данных.

## Шаг 5: проверьте границу

Сравните имена функций и сигнатуры в каталоге с исходным кодом хоста и изучите сгенерированный справочник API. По умолчанию рассматриваются публичные объявления. Чтобы выбирать помеченные типы, определите/используйте `[VeroScriptBinding]` и передайте `--require-attribute`; `[VeroScriptIgnore]` исключает объявление. Неподдерживаемые nullable-, указательные или специфичные для адаптера сигнатуры завершаются диагностикой. Используйте явную обёртку вместо редактирования сгенерированных метаданных для скрытия несоответствия.

## Упражнения

1. Добавьте поддерживаемое свойство только для чтения и изучите его сгенерированный контракт.
2. Определите атрибут привязки, пометьте один тип и сравните вывод с `--require-attribute`.
3. Объясните, какой хост использует живую регистрацию, а какой — мост AOT.
4. Добавьте неподдерживаемую nullable-сигнатуру, прочитайте диагностику, затем восстановите поддерживаемый API.

[Справочник BindGen](../../../../../Extensions/Language/CSharp/Resources/Docs/User/ru-RU/bindgen.md) · [C# AOT](../../../../../Extensions/Language/CSharp/Resources/Docs/User/ru-RU/aot.md) · [Преобразование исходного кода C#](../../../../../Extensions/Language/CSharp/Resources/Docs/User/ru-RU/transpiler.md) · [Значения среды выполнения и владение](../../../../../Extensions/Language/CSharp/Resources/Docs/User/ru-RU/index.md)

<!-- docs-navigation -->

---

[Учебные пособия](../index.md)

Язык: [en-US](../../en-US/csharp/01-csharp-source-tools.md) · [de-DE](../../de-DE/csharp/01-csharp-source-tools.md) · [es-ES](../../es-ES/csharp/01-csharp-source-tools.md) · [fr-FR](../../fr-FR/csharp/01-csharp-source-tools.md) · [it-IT](../../it-IT/csharp/01-csharp-source-tools.md) · [ja-JP](../../ja-JP/csharp/01-csharp-source-tools.md) · [ko-KR](../../ko-KR/csharp/01-csharp-source-tools.md) · [pt-BR](../../pt-BR/csharp/01-csharp-source-tools.md) · [ru-RU](01-csharp-source-tools.md) · [zh-CN](../../zh-CN/csharp/01-csharp-source-tools.md) · [zh-TW](../../zh-TW/csharp/01-csharp-source-tools.md)
