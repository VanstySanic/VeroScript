# C# / MAUI unter Android und iOS

Referenzieren Sie ein mobilfähiges Paket `VeroScript.CSharp`, das zum nativen SDK passt. Es nutzt .NET-10-Ziele für Android und iOS, Android API 26+ (`arm64-v8a`/`x86_64`) und iOS 15+ (`arm64`-Geräte; `arm64`/`x86_64`-Simulatoren). Die RIDs lauten `android-arm64`, `android-x64`, `ios-arm64`, `iossimulator-arm64` und `iossimulator-x64`. Desktop-.NET-8/9-Assemblies können die iOS-spezifische statische P/Invoke-Assembly nicht ersetzen. Diese Integrationen sind weiterhin experimentell; validieren Sie Ihre Anwendung auf Emulator/Simulator und auf echten Geräten.

NuGet importiert native Elemente und MAUI-Ressourcen automatisch. Wenn Sie Quellcode über `ProjectReference` einbinden, importieren Sie `buildTransitive/VeroScript.CSharp.targets` explizit und geben Sie über `VeroScriptMobileNativeRoot` das passende vorbereitete native Stammverzeichnis an. Android stellt Interop und eine kompatible gemeinsam genutzte C++-Laufzeit bereit; iOS linkt das XCFramework statisch und ruft `__Internal` auf. Halten Sie Mindest-OS-Einstellungen und native Abhängigkeiten kompatibel.

MAUI-Paket-Assets sind Streams. Schließen Sie `VeroScriptMobileResources.InstallAsync` ab, bevor Sie Sitzungen erstellen, und verwenden Sie dabei ein absolutes app-eigenes Verzeichnis sowie einen Asset-Öffner. Die Methode prüft SHA-256-Prüfsummen und Pfade, erfordert das exakt groß-/kleingeschriebene `stdlib/core.vs`, schließt Streams und repariert veraltete Dateien bei einem erneuten Versuch. Ein Fehlschlag kann zuvor fertiggestellte Dateien zurücklassen. Verwenden Sie die daraus entstandenen Verzeichnisse `stdlib` und `localization`; Caches müssen beschreibbar sein. Erstellen, konfigurieren, starten und schließen Sie jede `Session` auf einem einzigen Worker-Thread. Geben Sie Ergebnisse anschließend an die Benutzeroberfläche zurück. Die Sprachauswahl gilt prozessweit; wählen Sie sie nach dem Laden der Kataloge aus. Mobile Pakete enthalten keinen nativen JIT.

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

[Sitzung](session.md)

<!-- docs-navigation -->

---

[Benutzerdokumentation](../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../en-US/mobile.md) · [de-DE](mobile.md) · [es-ES](../es-ES/mobile.md) · [fr-FR](../fr-FR/mobile.md) · [it-IT](../it-IT/mobile.md) · [ja-JP](../ja-JP/mobile.md) · [ko-KR](../ko-KR/mobile.md) · [pt-BR](../pt-BR/mobile.md) · [ru-RU](../ru-RU/mobile.md) · [zh-CN](../zh-CN/mobile.md) · [zh-TW](../zh-TW/mobile.md)
