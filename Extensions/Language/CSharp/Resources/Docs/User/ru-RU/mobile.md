# C# / MAUI на Android и iOS

Подключите пакет `VeroScript.CSharp` с поддержкой мобильных платформ, соответствующий нативному SDK. Он использует цели .NET 10 для Android/iOS, Android API 26+ (arm64-v8a/x86_64) и iOS 15+ (устройства arm64; симуляторы arm64/x86_64). Идентификаторы RID: `android-arm64`, `android-x64`, `ios-arm64`, `iossimulator-arm64`, `iossimulator-x64`. Настольные сборки .NET 8/9 не могут заменить специфичную для iOS сборку статического P/Invoke. Эти интеграции остаются экспериментальными; проверяйте приложение на эмуляторе/симуляторе и на реальном устройстве.

NuGet автоматически импортирует нативные элементы и ресурсы MAUI. При подключении исходного кода через `ProjectReference` явно импортируйте `buildTransitive/VeroScript.CSharp.targets` и укажите соответствующий подготовленный корень нативных файлов через `VeroScriptMobileNativeRoot`. Android развёртывает Interop и одну совместимую разделяемую среду выполнения C++; iOS статически компонует XCFramework и вызывает `__Internal`. Сохраняйте совместимость настроек минимальной версии ОС и нативных зависимостей.

Ресурсы пакета MAUI представляют собой потоки. Завершите `VeroScriptMobileResources.InstallAsync` до создания сеансов, передав абсолютный путь к каталогу приложения и функцию открытия ресурсов. Метод проверяет SHA-256 и пути, требует точного совпадения регистра для `stdlib/core.vs`, закрывает потоки и восстанавливает устаревшие файлы при повторной попытке. При сбое ранее завершённые файлы могут остаться. Используйте его каталоги `stdlib` и `localization`; каталоги кэша должны быть доступны для записи. Создавайте, настраивайте, запускайте и освобождайте каждый `VeroScriptSession` в одном рабочем потоке. Возвращайте результаты в UI после завершения. Выбор языка действует на уровне всего процесса; задавайте его после загрузки каталогов. Мобильные пакеты не содержат нативный JIT.

```csharp
using VeroScript;

string root = await VeroScriptMobileResources.InstallAsync(
	Path.Combine(FileSystem.AppDataDirectory, "veroscript-0.7.1"),
	(name, _) => FileSystem.OpenAppPackageFileAsync(name));

string output = await Task.Run(() =>
{
	VeroScriptRuntime.LoadCatalogDirectory(Path.Combine(root, "localization"));
	VeroScriptRuntime.CurrentLanguage = "zh-CN";
	var lines = new List<string>();
	using var session = new VeroScriptSession(new()
	{
		Print = lines.Add
	});
	session.SetMemoryLimits(new(16UL * 1024 * 1024, 32UL * 1024 * 1024));
	session.ApplyConfiguration(new()
	{
		ExecutionBackend = VeroScriptExecutionBackend.Vm,
		StandardLibrarySearchPaths = [Path.Combine(root, "stdlib")],
		MaxInstructions = 100_000, TimeoutMilliseconds = 5_000,
		MaxCallDepth = 256, EnableExecutionControl = true,
		CapabilityPolicyEnabled = true,
		AllowedScriptCapabilities = VeroScriptScriptCapabilities.ConsoleOutput
	});
	var loaded = session.LoadSource("import \"core.vs\"; void main() { print(42); }");
	if (!loaded.Success || !session.Run().Success)
	{
		throw new InvalidOperationException(session.GetLastError());
	}
	return string.Join("\n", lines);
});
```

[Сеансы и среда выполнения](session.md)

<!-- docs-navigation -->

---

[Документация пользователя](../../../../../../../Resources/Docs/User/ru-RU/index.md)

[en-US](../en-US/mobile.md) · [de-DE](../de-DE/mobile.md) · [es-ES](../es-ES/mobile.md) · [fr-FR](../fr-FR/mobile.md) · [it-IT](../it-IT/mobile.md) · [ja-JP](../ja-JP/mobile.md) · [ko-KR](../ko-KR/mobile.md) · [pt-BR](../pt-BR/mobile.md) · [ru-RU](mobile.md) · [zh-CN](../zh-CN/mobile.md) · [zh-TW](../zh-TW/mobile.md)
