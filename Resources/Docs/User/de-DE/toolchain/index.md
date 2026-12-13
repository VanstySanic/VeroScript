# Toolchain

Die VeroScript-Toolchain deckt das Prüfen und Ausführen von Skripten, die Paketerstellung, das Debugging, die AOT-Generierung, Bindungskataloge, Host-Integration sowie SDKs für Browser und sprachübergreifende Hosts ab.

## Dokumentationsübersicht

- [Beispielindex](../../../../../VeroScript/Resources/Docs/User/de-DE/examples.md): ausführbare Beispiele, gegliedert nach Sprache, Standardbibliothek und Toolchain-Themen.
- [C++-SDK](../../../../../Extensions/Language/Cpp/Resources/Docs/User/de-DE/index.md): native Einbettung, Host-Bindungen, AOT, C++-Frontend, BindGen und Transpiler.
- [Befehlszeilenwerkzeug](../../../../../VeroScriptCli/Resources/Docs/User/de-DE/index.md): Ausführung, Prüfung, Importpfade, Makros, Backends und Umgebungsvariablen.
- [Pakete und Verteilung](../../../../../VeroScriptCli/Resources/Docs/User/de-DE/packages.md): `.vsapp`, `.vslib`, Paketversionen, Inspektion und Verteilungsregeln.
- [Debugging](../../../../../VeroScriptTooling/Resources/Docs/User/de-DE/debugging.md): DAP über Standardeingabe/-ausgabe, TCP-Debugging und Editor-Sitzungen.
- [Tooling-Modul](../../../../../VeroScriptTooling/Resources/Docs/User/de-DE/index.md): Analyzer, Formatierer, Sprachserver, Arbeitsbereichsabfragen und Debug-Transport.
- [Language Server Protocol](../../../../../VeroScriptTooling/Resources/Docs/User/de-DE/lsp.md): Transport, Lebenszyklus, Fähigkeiten, Synchronisation, Konfiguration und Lokalisierung.
- [WebAssembly/WASM-SDK](../../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/de-DE/index.md): TypeScript-Wrapper, Erkennung von Sprachkatalogen, virtuelle Dateien, C-ABI und Browser-Grenzen.
- [Python-SDK](../../../../../Extensions/Language/Python/Resources/Docs/User/de-DE/index.md): CPython-Sitzung, Werte, Host-Bindungen, Pakete, Reflexion und Lokalisierungsgrenze.
- [C#-SDK](../../../../../Extensions/Language/CSharp/Resources/Docs/User/de-DE/index.md): verwaltete .NET-Sitzung, Werte, Host-Bindungen, Pakete, Reflexion und Eigentumsregeln.
- [Java-SDK](../../../../../Extensions/Language/Java/Resources/Docs/User/de-DE/index.md): Desktop-JVM-JNI-Sitzung (JDK 17+), Werte, Host-Bindungen, Pakete, Reflexion und Java-Quellwerkzeuge.
- [Sprachadapter](source-adapters.md): Desktop- und Mobile-Host-Adapter sowie Quellwerkzeuge für JavaScript, TypeScript, Lua, Rust und Visual Basic.
- [Interop-SDK](../../../../../VeroScriptInterop/Resources/Docs/User/de-DE/index.md): sprachübergreifende Sitzungen, Wert-Handles, Bindungen, Pakete, Callbacks und Thread-Regeln.
- Mobile-Einbettung: native Einbettungssitzungen und Runner für [Mobile](../../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/User/de-DE/index.md), [Android](../../../../../Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Docs/User/de-DE/index.md) und [iOS](../../../../../Extensions/Platform/Mobile/VeroScriptIOS/Resources/Docs/User/de-DE/index.md).
- Ausführungs-Engines: Runtime-Backends [Bytecode VM](../../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/User/de-DE/index.md) und [AsmJit](../../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/User/de-DE/index.md).
- Paketierung und Anwendungen: [Application](../../../../../VeroScriptApplication/Resources/Docs/User/de-DE/index.md), [Build](../../../../../VeroScriptBuild/Resources/Docs/User/de-DE/index.md), [PackageManager](../../../../../VeroScriptPackageManager/Resources/Docs/User/de-DE/index.md) und [Installer](../../../../../VeroScriptInstaller/Resources/Docs/User/de-DE/index.md).
- [Diagnose-Lokalisierung](../../../../../VeroScript/Resources/Docs/User/de-DE/localization.md): dynamische Kulturverzeichnisse, BCP-47-Abgleich, benutzerdefinierte Kataloge, SDK-Grenzen und Fallback-Verhalten.

Halten Sie Toolchain-Befehle und Sprachversionen kompatibel. Verwenden Sie `veroscript --version`, um die installierte Version zu prüfen; wählen Sie die Diagnosesprache mit `--lang` oder `VERO_LANG`.

<!-- docs-navigation -->

---

[Benutzerdokumentation](../index.md) · [VeroScript](../index.md)

Sprache: [en-US](../../en-US/toolchain/index.md) · [de-DE](index.md) · [es-ES](../../es-ES/toolchain/index.md) · [fr-FR](../../fr-FR/toolchain/index.md) · [it-IT](../../it-IT/toolchain/index.md) · [ja-JP](../../ja-JP/toolchain/index.md) · [ko-KR](../../ko-KR/toolchain/index.md) · [pt-BR](../../pt-BR/toolchain/index.md) · [ru-RU](../../ru-RU/toolchain/index.md) · [zh-CN](../../zh-CN/toolchain/index.md) · [zh-TW](../../zh-TW/toolchain/index.md)
