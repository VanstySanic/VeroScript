# Leitfaden zu Core 0.2.1

Dieser Leitfaden behandelt Änderungen im Quellcode von Core 0.2.1 und den zugehörigen Produkten. Jedes Produkt hat seine eigene Version und kann nach einem eigenen Zeitplan erscheinen. Prüfen Sie vor einem Upgrade die [Downloads](https://github.com/VanstySanic/VeroScript/releases) und das Release-Manifest für das von Ihnen genutzte Produkt und Ziel. Die Tabelle führt die zu Core 0.2.1 gehörenden Produktversionen auf.

## Änderungen für Skriptautoren

- Maps und Sets – einschließlich geordneter Varianten und Varianten mit doppelten Schlüsseln – können Instanzen von Skriptklassen als Schlüssel verwenden. Aliase derselben Instanz teilen sich einen Schlüssel. Unterschiedliche Instanzen mit gleichen Feldern behalten unterschiedliche Schlüssel. Null- und schnittstellentypisierte Schlüssel werden abgelehnt. Siehe [Containerschlüssel-Regeln](../../../../VeroScript/Resources/Docs/User/de-DE/language-basics/containers.md).
- `yield;`, `yield value;` und `await expression` unterstützen hostgesteuertes Aussetzen, wenn die C++-Session dies aktiviert und die ausgewählte VM es unterstützt. Die gewöhnlichen CLI- und Interop-Ausführungsaufrufe bleiben synchron. `task.await()` bleibt ein blockierender Aufruf. Siehe die [Sprachregeln](../../../../VeroScript/Resources/Docs/User/de-DE/standard-library/concurrent.md#host-driven-coroutines) und das [C++-Host-Tutorial](../../Tutorials/de-DE/standard-library/09-concurrency-and-events.md#host-driven-coroutine-example).
- `context.declarations(target, module, owner)` filtert Deklarationen in Kompilierzeit-Prozessoren. `context.has_top_level_function(name)` prüft auf eine Top-Level-Funktion im aktuellen Modul. Siehe den [Leitfaden für Compiler-Erweiterungen](../../../../VeroScript/Resources/Docs/User/de-DE/standard-library/compiler.md).

## Vor dem Upgrade

1. Installieren Sie einen kompatiblen Satz aus Werkzeugen, SDKs und nativen Anbietern für Ihr Ziel. Verwenden Sie Header und Bibliotheken aus demselben Build mit kompatibler Architektur und C++-Runtime-Einstellung.
2. Prüfen Sie `.vs`-Quellen erneut und erstellen Sie `.vsbc`-Caches, `.vsapp`-Anwendungen und `.vslib`-Bibliotheken mit der passenden Toolchain neu. Generieren Sie eingesetzte AOT-Ausgaben neu. Core und Bytecode verwenden in diesem Release `0.2.1`. Die C-Interop- und WebAssembly-ABIs bleiben jeweils auf `0.1.1`. Siehe [Versionierung und Kompatibilität](../../../../VeroScript/Resources/Docs/User/de-DE/language-reference/versioning.md).

## Produkte und Werkzeuge

| Produkt | Registrierte Version | Weiterführende Hinweise |
| --- | --- | --- |
| Runtime | 0.2.1 | [Änderungen an CLI, Debugging und Anwendungsbereitstellung](runtime-0.2.1.md) |
| Core SDK | 0.2.1 | [Deklarationsinspektion und Build-Integration](../../../../VeroScript/Resources/Docs/Releases/de-DE/0.2.1.md) |
| C++ SDK | 0.2.1 | [Session-Coroutinen, Reload und Host-Werte](../../../../Extensions/Language/Cpp/Resources/Docs/Releases/de-DE/0.2.1.md) |
| Interop SDK | 0.2.1 | [C-ABI, Objektschlüssel und Session-Eigentümerschaft](../../../../VeroScriptInterop/Resources/Docs/Releases/de-DE/0.2.1.md) |
| Bytecode VM | 0.2.1 | [Aussetzungsfähigkeit und Backend-Auswahl](../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/Releases/de-DE/0.2.1.md) |
| AsmJit | 0.2.1 | [Native Ausführung und Diagnosen](../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/Releases/de-DE/0.2.1.md) |
| C# SDK | 0.2.1 | [Verwaltete Lebensdauer, NuGet und AOT-Ausgabe](../../../../Extensions/Language/CSharp/Resources/Docs/Releases/de-DE/0.2.1.md) |
| GUI | 0.2.1 | [Markup-Importe, Frame-Wiederverwendung und Animation](../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/Releases/de-DE/0.2.1.md) |
| RmlUi | 0.2.1 | [Textbearbeitung und Eingabeverarbeitung](../../../../Modules/Multimedia/Backend/VeroScriptRmlUi/Resources/Docs/Releases/de-DE/0.2.1.md) |
| Python SDK | 0.2.1 | [SDK-Leitfaden](../../../../Extensions/Language/Python/Resources/Docs/User/de-DE/index.md). Der Quellcode schützt beibehaltene Werte während nativer Aufrufe und behandelt Objektschlüssel konsistent in [Python AOT](../../../../Extensions/Language/Python/Resources/Docs/User/de-DE/aot.md). |
| WebAssembly SDK | 0.2.1 | [SDK-Leitfaden](../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/de-DE/index.md). Das Ergebnis-JSON ersetzt ungültiges UTF-8 durch `U+FFFD`. Stellen Sie Loader, Wasm, Bindungen und Deklarationen aus demselben Build bereit. |
| VS-Code-Erweiterungen | je 0.2.1 | Vorbereitetes Debugging in [VeroScript](../../../../Extensions/Editor/VSCode/VeroScriptVSCode/CHANGELOG.md#021) sowie Aufgaben mit absoluten Pfaden ohne aktiven Arbeitsbereich sowohl in VeroScript als auch in [VeroScript GUI](../../../../Extensions/Editor/VSCode/VeroScriptGuiVSCode/CHANGELOG.md#021). |
| JetBrains-Plugins | je 0.2.1 | [VeroScript](../../../../Extensions/Editor/JetBrains/VeroScriptJetBrains/Resources/Docs/User/de-DE/index.md) ergänzt vorbereitete Debug-Modi für kompatible Hosts. [VeroScript GUI](../../../../Extensions/Editor/JetBrains/VeroScriptGuiJetBrains/Resources/Docs/User/de-DE/index.md) verbessert die Validierung von Anwendungsnamen und die Diagnosenavigation. |
| Resources | 0.2.1 | [Benutzerhandbuch und Tutorials](../../User/de-DE/index.md) sowie Skriptbeispiele besitzen eine eigene Resources-Distribution für die Offline-Nutzung. |

Prüfen Sie den Release-Index für die auf Ihrem Ziel verfügbaren Produkte. Prüfen Sie die protokollierten Abhängigkeitsversionen, ABI und Build-Identität jedes Pakets.

Prüfen Sie den [Installationsleitfaden](../../../../VeroScriptInstaller/Resources/Docs/User/de-DE/index.md) für das benötigte Produkt. Optionale Module haben eigene Distributionseinträge und Zielanforderungen. Die Android- und iOS-Adapter sind unter Version `0.2.1` registriert.

---

[Versionshinweise](index.md)

<!-- locale-navigation -->

[English](../en-US/core-0.2.1.md) · **Deutsch** · [Español](../es-ES/core-0.2.1.md) · [Français](../fr-FR/core-0.2.1.md) · [Italiano](../it-IT/core-0.2.1.md) · [日本語](../ja-JP/core-0.2.1.md) · [한국어](../ko-KR/core-0.2.1.md) · [Português](../pt-BR/core-0.2.1.md) · [Русский](../ru-RU/core-0.2.1.md) · [简体中文](../zh-CN/core-0.2.1.md) · [繁體中文](../zh-TW/core-0.2.1.md)
