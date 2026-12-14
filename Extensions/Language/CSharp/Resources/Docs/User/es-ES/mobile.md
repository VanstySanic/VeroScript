# C# / MAUI en Android e iOS

Haz referencia a un paquete `VeroScript.CSharp` con soporte móvil que coincida con el SDK nativo. Utiliza destinos .NET 10 para Android/iOS, Android API 26+ (arm64-v8a/x86_64) e iOS 15+ (dispositivos arm64; simuladores arm64/x86_64). Los RID son `android-arm64`, `android-x64`, `ios-arm64`, `iossimulator-arm64`, `iossimulator-x64`. Los ensamblados de escritorio .NET 8/9 no pueden sustituir al ensamblado P/Invoke estático específico de iOS. Estas integraciones siguen siendo experimentales; valida tu aplicación en emulador/simulador y en dispositivo.

NuGet importa automáticamente los elementos de recursos nativos y de MAUI. Al consumir código fuente mediante `ProjectReference`, importa explícitamente `buildTransitive/VeroScript.CSharp.targets` y proporciona la raíz nativa preparada correspondiente con `VeroScriptMobileNativeRoot`. Android despliega Interop y un tiempo de ejecución compartido de C++ compatible; iOS enlaza estáticamente el XCFramework y llama a `__Internal`. Mantén compatibles los ajustes mínimos de SO y las dependencias nativas.

Los activos del paquete MAUI son flujos. Completa `VeroScriptMobileResources.InstallAsync` antes de crear sesiones, usando un directorio absoluto propiedad de la aplicación y un abridor de activos. Verifica SHA-256 y las rutas, exige `stdlib/core.vs` con distinción entre mayúsculas y minúsculas, cierra los flujos y repara archivos obsoletos al reintentar. Un fallo puede dejar archivos completados anteriormente. Usa sus directorios `stdlib` y `localization`; las cachés deben ser escribibles. Crea, configura, ejecuta y libera cada sesión en un único hilo de trabajo. Devuelve los resultados a la interfaz de usuario después. La selección de idioma es a nivel de proceso; selecciónalo después de cargar los catálogos. Los paquetes móviles no incluyen JIT nativo.

```csharp
using VeroScript;

string root = await VeroScriptMobileResources.InstallAsync(
	Path.Combine(FileSystem.AppDataDirectory, "veroscript-0.8.1"),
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

[Sesión](session.md)

<!-- docs-navigation -->

---

[Documentación de usuario](../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../en-US/mobile.md) · [de-DE](../de-DE/mobile.md) · [es-ES](mobile.md) · [fr-FR](../fr-FR/mobile.md) · [it-IT](../it-IT/mobile.md) · [ja-JP](../ja-JP/mobile.md) · [ko-KR](../ko-KR/mobile.md) · [pt-BR](../pt-BR/mobile.md) · [ru-RU](../ru-RU/mobile.md) · [zh-CN](../zh-CN/mobile.md) · [zh-TW](../zh-TW/mobile.md)
