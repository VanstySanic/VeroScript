# VeroScript-Dokumentation

[Quellcode auf GitHub](https://github.com/VanstySanic/VeroScript)

VeroScript ist eine einbettbare Skriptsprache. Wählen Sie ein Tutorial, um eine Aufgabe zu erlernen, oder eine Referenz, um Syntax, öffentliche APIs, Konfiguration und Grenzen nachzuschlagen.

Die plattformübergreifende Bereitstellung umfasst Desktop-Runtime- und Core-SDK-Pakete für Windows, Linux und macOS, Host-Sprach-SDKs und -Adapter (C++, C Interop, Python, C#, Desktop-Java, JavaScript, TypeScript, Lua, Rust und Visual Basic), experimentelle native und mehrsprachige Android-/iOS-Mobile-Einbettung sowie ein WebAssembly-SDK für Browser und WebAssembly-Hosts. Wählen Sie das Paket für Zielbetriebssystem und CPU-Architektur; jeder Modulleitfaden definiert seine Abhängigkeiten und verfügbaren Backends.

## Einstieg

[Tutorials](../../Tutorials/de-DE/index.md) · [Einführung](../../../../VeroScript/Resources/Docs/User/de-DE/introduction.md) · [Sprachgrundlagen](../../../../VeroScript/Resources/Docs/User/de-DE/language-basics/index.md) · [Standardbibliothek](../../../../VeroScript/Resources/Docs/User/de-DE/standard-library/index.md) · [Sprachreferenz](../../../../VeroScript/Resources/Docs/User/de-DE/language-reference/index.md) · [Beispiele](../../../../VeroScript/Resources/Docs/User/de-DE/examples.md) · [Toolchain](toolchain/index.md)

Beispiele im Beispielindex sind vollständige Skripte. Kurze Referenzausschnitte benötigen möglicherweise umgebende Deklarationen. Folgen Sie dem Leitfaden des ausgewählten Moduls für erforderliche Komponenten, Versionen und unterstützte Ziele.

## Modulreferenzen

| Bereich | Referenzen |
| --- | --- |
| Sprache und Werkzeuge | [VeroScript](../../../../VeroScript/Resources/Docs/User/de-DE/index.md) · [CLI](../../../../VeroScriptCli/Resources/Docs/User/de-DE/index.md) · [Tooling](../../../../VeroScriptTooling/Resources/Docs/User/de-DE/index.md) |
| Host-SDKs | [Interop](../../../../VeroScriptInterop/Resources/Docs/User/de-DE/index.md) · [C++](../../../../Extensions/Language/Cpp/Resources/Docs/User/de-DE/index.md) · [Python](../../../../Extensions/Language/Python/Resources/Docs/User/de-DE/index.md) · [C#](../../../../Extensions/Language/CSharp/Resources/Docs/User/de-DE/index.md) · [Java](../../../../Extensions/Language/Java/Resources/Docs/User/de-DE/index.md) · [Sprachadapter](toolchain/source-adapters.md) · [WebAssembly](../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/de-DE/index.md) |
| Ausführungs-Engines | [Bytecode VM](../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/User/de-DE/index.md) · [AsmJit](../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/User/de-DE/index.md) |
| Pakete und Anwendungen | [PackageManager](../../../../VeroScriptPackageManager/Resources/Docs/User/de-DE/index.md) · [Application](../../../../VeroScriptApplication/Resources/Docs/User/de-DE/index.md) · [Build](../../../../VeroScriptBuild/Resources/Docs/User/de-DE/index.md) · [Installer](../../../../VeroScriptInstaller/Resources/Docs/User/de-DE/index.md) |
| Editoren | [VS Code](../../../../Extensions/Editor/VSCode/VeroScriptVSCode/Resources/Docs/User/de-DE/index.md) · [VS Code GUI](../../../../Extensions/Editor/VSCode/VeroScriptGuiVSCode/Resources/Docs/User/de-DE/index.md) · [JetBrains](../../../../Extensions/Editor/JetBrains/VeroScriptJetBrains/Resources/Docs/User/de-DE/index.md) · [JetBrains GUI](../../../../Extensions/Editor/JetBrains/VeroScriptGuiJetBrains/Resources/Docs/User/de-DE/index.md) |
| Eingebettete Plattformen | [Mobile](../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/User/de-DE/index.md) · [Android](../../../../Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Docs/User/de-DE/index.md) · [iOS](../../../../Extensions/Platform/Mobile/VeroScriptIOS/Resources/Docs/User/de-DE/index.md) |
| Daten und Netzwerk | [JSON](../../../../Modules/Network/VeroScriptJson/Resources/Docs/User/de-DE/index.md) · [Network](../../../../Modules/Network/VeroScriptNetwork/Resources/Docs/User/de-DE/index.md) · [HTTP](../../../../Modules/Network/VeroScriptHttp/Resources/Docs/User/de-DE/index.md) · [WebSocket](../../../../Modules/Network/VeroScriptWebSocket/Resources/Docs/User/de-DE/index.md) · [Boost](../../../../Modules/Network/Backend/VeroScriptBoost/Resources/Docs/User/de-DE/index.md) · [Curl](../../../../Modules/Network/Backend/VeroScriptCurl/Resources/Docs/User/de-DE/index.md) · [P2P](../../../../Modules/Network/VeroScriptP2P/Resources/Docs/User/de-DE/index.md) · [DataChannel](../../../../Modules/Network/Backend/VeroScriptDataChannel/Resources/Docs/User/de-DE/index.md) |
| Multimedia und GUI | [Platform](../../../../Modules/Multimedia/VeroScriptPlatform/Resources/Docs/User/de-DE/index.md) · [Graphics](../../../../Modules/Multimedia/VeroScriptGraphics/Resources/Docs/User/de-DE/index.md) · [Audio](../../../../Modules/Multimedia/VeroScriptAudio/Resources/Docs/User/de-DE/index.md) · [Image](../../../../Modules/Multimedia/VeroScriptImage/Resources/Docs/User/de-DE/index.md) · [Font](../../../../Modules/Multimedia/VeroScriptFont/Resources/Docs/User/de-DE/index.md) · [Gui](../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/User/de-DE/index.md) · [Sdl3](../../../../Modules/Multimedia/Backend/VeroScriptSdl3/Resources/Docs/User/de-DE/index.md) · [Stb](../../../../Modules/Multimedia/Backend/VeroScriptStb/Resources/Docs/User/de-DE/index.md) · [FontBackend](../../../../Modules/Multimedia/Backend/VeroScriptFontBackend/Resources/Docs/User/de-DE/index.md) · [RmlUi](../../../../Modules/Multimedia/Backend/VeroScriptRmlUi/Resources/Docs/User/de-DE/index.md) · [Media](../../../../Modules/Multimedia/VeroScriptMedia/Resources/Docs/User/de-DE/index.md) · [MediaGStreamer](../../../../Modules/Multimedia/Backend/VeroScriptMediaGStreamer/Resources/Docs/User/de-DE/index.md) · [CEF](../../../../Modules/Multimedia/VeroScriptCEF/Resources/Docs/User/de-DE/index.md) · [WebView](../../../../Modules/Multimedia/VeroScriptWebView/Resources/Docs/User/de-DE/index.md) · [WebViewBackend](../../../../Modules/Multimedia/Backend/VeroScriptWebViewBackend/Resources/Docs/User/de-DE/index.md) · [GuiMedia](../../../../Modules/Multimedia/VeroScriptGuiMedia/Resources/Docs/User/de-DE/index.md) · [GuiCEF](../../../../Modules/Multimedia/VeroScriptGuiCEF/Resources/Docs/User/de-DE/index.md) · [GuiWebView](../../../../Modules/Multimedia/VeroScriptGuiWebView/Resources/Docs/User/de-DE/index.md) |

[Hinweise zu Drittanbietern und Originallizenzen](../../../Licenses/README.md)

<!-- docs-navigation -->

---

[Benutzerdokumentation](index.md)

Sprache: [en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
