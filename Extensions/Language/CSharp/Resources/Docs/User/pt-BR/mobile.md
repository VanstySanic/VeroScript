# C# / MAUI no Android e iOS

Faça referência a um pacote `VeroScript.CSharp` com suporte móvel compatível com o SDK nativo. Ele usa alvos Android/iOS do .NET 10, Android API 26+ (arm64-v8a/x86_64) e iOS 15+ (dispositivos arm64; simuladores arm64/x86_64). Os RIDs são `android-arm64`, `android-x64`, `ios-arm64`, `iossimulator-arm64`, `iossimulator-x64`. Assemblies desktop .NET 8/9 não podem substituir o assembly P/Invoke estático específico do iOS. Essas integrações permanecem experimentais; valide sua aplicação em emulador/simulador e dispositivo.

O NuGet importa automaticamente os itens nativos e de recursos MAUI. Ao consumir código-fonte por meio de `ProjectReference`, importe explicitamente `buildTransitive/VeroScript.CSharp.targets` e forneça a raiz nativa preparada correspondente com `VeroScriptMobileNativeRoot`. O Android implanta o Interop e um runtime C++ compartilhado compatível; o iOS vincula estaticamente o XCFramework e chama `__Internal`. Mantenha compatíveis as configurações mínimas de sistema operacional e as dependências nativas.

Os ativos de pacotes MAUI são streams. Conclua `VeroScriptMobileResources.InstallAsync` antes de criar sessões, usando um diretório absoluto pertencente à aplicação e um abridor de ativos. Ele verifica SHA-256 e caminhos, exige o arquivo sensível a maiúsculas e minúsculas `stdlib/core.vs`, fecha streams e repara arquivos obsoletos em novas tentativas. Uma falha pode deixar arquivos concluídos anteriormente. Use seus diretórios `stdlib` e `localization`; os caches devem ser graváveis. Crie, configure, execute e descarte cada `Session` em uma única thread de trabalho. Retorne os resultados à interface do usuário posteriormente. A seleção de idioma tem escopo de processo; selecione-o após carregar os catálogos. Pacotes móveis não incluem JIT nativo.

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

[Sessão](session.md)

<!-- docs-navigation -->

---

[Documentação do usuário](../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../en-US/mobile.md) · [de-DE](../de-DE/mobile.md) · [es-ES](../es-ES/mobile.md) · [fr-FR](../fr-FR/mobile.md) · [it-IT](../it-IT/mobile.md) · [ja-JP](../ja-JP/mobile.md) · [ko-KR](../ko-KR/mobile.md) · [pt-BR](mobile.md) · [ru-RU](../ru-RU/mobile.md) · [zh-CN](../zh-CN/mobile.md) · [zh-TW](../zh-TW/mobile.md)
