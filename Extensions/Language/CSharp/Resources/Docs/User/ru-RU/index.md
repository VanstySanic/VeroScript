# C# SDK

`VeroScriptCSharp` — это совместимый с NativeAOT адаптер .NET для стабильного C ABI
VeroScript Interop. Он предоставляет управляемые сеансы, значения, обратные вызовы,
привязки хоста, пакеты, рефлексию, локализацию и диагностику JIT без дублирования
компилятора или ВМ.

Управляемый пакет нацелен на приложения, использующие .NET 8 или .NET 9. Нативная
библиотека `VeroScriptInterop` является отдельным доверенным входным артефактом
развёртывания и должна соответствовать архитектуре процесса. Исходный код и пакеты
VeroScript не зависят от C# или .NET.

Текущий Interop ABI — `0x00000102` (ABI 0.1.2). Управляемый адаптер требует точного совпадения версии ABI. Проверяйте `VeroScriptRuntime.AbiVersion` перед созданием сеанса и развёртывайте управляемый пакет и нативную библиотеку Interop из совпадающих выпусков.

## Минимальный хост

```CSharp
using System;
using VeroScript;

using var session = new VeroScriptSession(new()
{
	Print = Console.WriteLine,
	Diagnostic = Console.Error.WriteLine,
});
session.ApplyConfiguration(new VeroScriptConfiguration
{
	ExecutionBackend = VeroScriptExecutionBackend.Mixed,
});

var loaded = session.LoadSource("""
    int Add(int left, int right)
    {
        return left + right;
    }

    int main()
    {
        print(Add(20, 22));
        return 0;
    }
    """, "main.vs");
if (!loaded.Success)
{
	throw new VeroScriptException(VeroScriptStatus.EngineError, "load failed");
}

var run = session.Run();
if (!run.Success)
{
	throw new VeroScriptException(VeroScriptStatus.EngineError, "execution failed");
}
```

`VeroScriptSessionOptions.Print` получает строки вывода скрипта, а `VeroScriptSessionOptions.Diagnostic` получает строки диагностики. Оба параметра необязательны. См. [время жизни обратных вызовов при освобождении](session.md#session-disposal).

## Карта документации

- [Сеансы и среда выполнения](session.md): развёртывание, конфигурация, выполнение, диагностика, политика JIT и многопоточность.
- [Значения и владение](values.md): скалярные значения, контейнеры, заимствованные представления обратных вызовов и вызываемые объекты.
- [Привязки хоста](host-bindings.md): нативные типы, функции, классы, протоколы, перехват и обратные вызовы мутации.
- [Пакеты, рефлексия и локализация](packages.md): передача пакетов, границы доверия, метаданные, сериализация и каталоги.
- [C# AOT](aot.md): генерируемый исходный код C#, детерминированные пакеты, развёртывание NativeAOT и неподдерживаемые конструкции.
- [Фронтенд C#](frontend.md): семантические объявления на базе Roslyn и отображение типов.
- [C# BindGen](bindgen.md): Binding Catalog, исходный код живой регистрации, справочники API и мосты AOT.
- [Транспилятор C#](transpiler.md): семантическое преобразование поддерживаемого подмножества C# в исходный код VeroScript.

Синтаксис VeroScript см. в справочнике языка. Этот модуль документирует управляемую
границу C# и правила времени жизни, накладываемые Interop ABI.

- [Android и iOS / MAUI](mobile.md)

## Управляемая память

Загруженная среда выполнения должна объявлять возможность `VeroScriptCapabilities.Memory`; более старые совместимые среды выполнения выбрасывают `NotSupportedException` до нативных вызовов или закрепления памяти. Используйте `context.Memory` в обратных вызовах и `session.Memory` в состоянии простоя. Пользовательские менеджеры `Memory<byte>` должны поддерживать `Pin` и допускать `Unpin` в потоке окончательного освобождения; неудачная регистрация снимает закрепление.

Операции памяти в обратном вызове и `GetArgumentAddress` должны выполняться в управляемом потоке обратного вызова; межпоточный доступ сообщает `WrongThread`. Аренду можно освободить в другом потоке после завершения её использования.

API хоста: `session.Memory` / `SetMemoryLimits`. См. справочник [`std::memory`](../../../../../../../VeroScript/Resources/Docs/User/ru-RU/standard-library/memory.md) по вопросам владения, квот, срока действия представлений и аренд.

- [Управляемая память со стороны хоста](memory.md)

## Язык диагностики инструментов исходного кода

Фронтенд C# и инструменты C# BindGen/Transpiler в настоящее время выводят собственную справку и диагностику на английском языке; диагностики Roslyn захватываются с инвариантной культурой. CLI BindGen и Transpiler не принимают `--lang`. Параметр `--language-version` выбирает версию синтаксиса C#, а не язык отображения. Язык диагностики нативной среды выполнения, настраиваемый через `VeroScriptRuntime.CurrentLanguage`, является отдельной настройкой.

## variant

См. [Interop SDK — variant](../../../../../../../VeroScriptInterop/Resources/Docs/User/ru-RU/index.md#exported-value-lifetime).

```csharp
using var payload = new VeroScriptValue();
payload.Set(42);
using var box = session.CreateVariant("int", payload);
string type = box.VariantTypeName;
using var extracted = box.GetVariantValue();
```

Загружайте приложение с помощью `VeroScriptSession.LoadApplication(absolutePath, optionsJson)` и проверяйте результат перед вызовом `Run()`. Пути в параметрах хоста должны быть абсолютными. Следуйте [контракту загрузки приложений](../../../../../../../VeroScriptApplication/Resources/Docs/User/ru-RU/index.md) для настройки окружения, подписей и доверия.

<!-- docs-navigation -->

---

[Документация пользователя](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/ru-RU/index.md)

Язык: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
