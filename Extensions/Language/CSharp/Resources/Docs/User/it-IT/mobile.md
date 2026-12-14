# C# / MAUI su Android e iOS

Fai riferimento a un pacchetto `VeroScript.CSharp` abilitato per mobile corrispondente all'SDK nativo. Utilizza i target .NET 10 Android/iOS, Android API 26+ (arm64-v8a/x86_64) e iOS 15+ (dispositivi arm64; simulatori arm64/x86_64). I RID sono `android-arm64`, `android-x64`, `ios-arm64`, `iossimulator-arm64`, `iossimulator-x64`. Gli assembly desktop .NET 8/9 non possono sostituire l'assembly P/Invoke statico specifico per iOS. Queste integrazioni rimangono sperimentali; convalida la tua applicazione su emulatore/simulatore e dispositivo reale.

NuGet importa automaticamente gli elementi nativi e le risorse MAUI. Quando consumi i sorgenti tramite `ProjectReference`, importa esplicitamente `buildTransitive/VeroScript.CSharp.targets` e fornisci la radice nativa preparata corrispondente tramite `VeroScriptMobileNativeRoot`. Android distribuisce Interop e un runtime C++ condiviso compatibile; iOS collega staticamente l'XCFramework e chiama `__Internal`. Mantieni compatibili le impostazioni minime del sistema operativo e le dipendenze native.

Gli asset dei pacchetti MAUI sono stream. Completa `VeroScriptMobileResources.InstallAsync` prima di creare sessioni, utilizzando una directory assoluta di proprietà dell'app e un opener di asset. Verifica SHA-256 e percorsi, richiede `stdlib/core.vs` con distinzione tra maiuscole e minuscole, chiude gli stream e ripara i file obsoleti al nuovo tentativo. Un errore può lasciare file completati in precedenza. Usa le relative directory `stdlib` e `localization`; le cache devono essere scrivibili. Crea, configura, esegui ed elimina ogni Session su un singolo thread worker. Restituisci i risultati alla UI solo successivamente. La selezione della lingua è a livello di processo; selezionala dopo il caricamento dei cataloghi. I pacchetti mobile non includono un JIT nativo.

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

[Sessione](session.md)

<!-- docs-navigation -->

---

[Documentazione utente](../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../en-US/mobile.md) · [de-DE](../de-DE/mobile.md) · [es-ES](../es-ES/mobile.md) · [fr-FR](../fr-FR/mobile.md) · [it-IT](mobile.md) · [ja-JP](../ja-JP/mobile.md) · [ko-KR](../ko-KR/mobile.md) · [pt-BR](../pt-BR/mobile.md) · [ru-RU](../ru-RU/mobile.md) · [zh-CN](../zh-CN/mobile.md) · [zh-TW](../zh-TW/mobile.md)
