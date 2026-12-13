# Documentazione di VeroScript

[Codice sorgente su GitHub](https://github.com/VanstySanic/VeroScript)

VeroScript è un linguaggio di scripting incorporabile. Scegliere un tutorial per imparare un'attività oppure un riferimento per consultare sintassi, API pubbliche, configurazione e limiti.

La distribuzione multipiattaforma comprende pacchetti desktop Runtime e Core SDK per Windows, Linux e macOS, SDK e adattatori per linguaggi host (C++, C Interop, Python, C#, Java desktop, JavaScript, TypeScript, Lua, Rust e Visual Basic), incorporamento mobile nativo e multilinguaggio sperimentale per Android/iOS e un SDK WebAssembly per browser e host WebAssembly. Scegliere il pacchetto per il sistema operativo e l'architettura CPU di destinazione; la guida di ciascun modulo definisce le relative dipendenze e i backend disponibili.

## Iniziare a leggere

[Tutorial](../../Tutorials/it-IT/index.md) · [Introduzione](../../../../VeroScript/Resources/Docs/User/it-IT/introduction.md) · [Basi del linguaggio](../../../../VeroScript/Resources/Docs/User/it-IT/language-basics/index.md) · [Libreria standard](../../../../VeroScript/Resources/Docs/User/it-IT/standard-library/index.md) · [Riferimento del linguaggio](../../../../VeroScript/Resources/Docs/User/it-IT/language-reference/index.md) · [Esempi](../../../../VeroScript/Resources/Docs/User/it-IT/examples.md) · [Toolchain](toolchain/index.md)

Gli esempi nell'indice degli esempi sono script completi. I brevi frammenti di riferimento possono richiedere dichiarazioni circostanti. Seguire la guida del modulo selezionato per componenti richiesti, versioni e target supportati.

## Riferimenti dei moduli

| Area | Riferimenti |
| --- | --- |
| Linguaggio e strumenti | [VeroScript](../../../../VeroScript/Resources/Docs/User/it-IT/index.md) · [CLI](../../../../VeroScriptCli/Resources/Docs/User/it-IT/index.md) · [Tooling](../../../../VeroScriptTooling/Resources/Docs/User/it-IT/index.md) |
| SDK host | [Interop](../../../../VeroScriptInterop/Resources/Docs/User/it-IT/index.md) · [C++](../../../../Extensions/Language/Cpp/Resources/Docs/User/it-IT/index.md) · [Python](../../../../Extensions/Language/Python/Resources/Docs/User/it-IT/index.md) · [C#](../../../../Extensions/Language/CSharp/Resources/Docs/User/it-IT/index.md) · [Java](../../../../Extensions/Language/Java/Resources/Docs/User/it-IT/index.md) · [Adattatori di linguaggio](toolchain/source-adapters.md) · [WebAssembly](../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/it-IT/index.md) |
| Motori di esecuzione | [Bytecode VM](../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/User/it-IT/index.md) · [AsmJit](../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/User/it-IT/index.md) |
| Pacchetti e applicazioni | [PackageManager](../../../../VeroScriptPackageManager/Resources/Docs/User/it-IT/index.md) · [Application](../../../../VeroScriptApplication/Resources/Docs/User/it-IT/index.md) · [Build](../../../../VeroScriptBuild/Resources/Docs/User/it-IT/index.md) · [Installer](../../../../VeroScriptInstaller/Resources/Docs/User/it-IT/index.md) |
| Editor | [VS Code](../../../../Extensions/Editor/VSCode/VeroScriptVSCode/Resources/Docs/User/it-IT/index.md) · [VS Code GUI](../../../../Extensions/Editor/VSCode/VeroScriptGuiVSCode/Resources/Docs/User/it-IT/index.md) · [JetBrains](../../../../Extensions/Editor/JetBrains/VeroScriptJetBrains/Resources/Docs/User/it-IT/index.md) · [JetBrains GUI](../../../../Extensions/Editor/JetBrains/VeroScriptGuiJetBrains/Resources/Docs/User/it-IT/index.md) |
| Piattaforme embedded | [Mobile](../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/User/it-IT/index.md) · [Android](../../../../Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Docs/User/it-IT/index.md) · [iOS](../../../../Extensions/Platform/Mobile/VeroScriptIOS/Resources/Docs/User/it-IT/index.md) |
| Dati e rete | [JSON](../../../../Modules/Network/VeroScriptJson/Resources/Docs/User/it-IT/index.md) · [Network](../../../../Modules/Network/VeroScriptNetwork/Resources/Docs/User/it-IT/index.md) · [HTTP](../../../../Modules/Network/VeroScriptHttp/Resources/Docs/User/it-IT/index.md) · [WebSocket](../../../../Modules/Network/VeroScriptWebSocket/Resources/Docs/User/it-IT/index.md) · [Boost](../../../../Modules/Network/Backend/VeroScriptBoost/Resources/Docs/User/it-IT/index.md) · [Curl](../../../../Modules/Network/Backend/VeroScriptCurl/Resources/Docs/User/it-IT/index.md) · [P2P](../../../../Modules/Network/VeroScriptP2P/Resources/Docs/User/it-IT/index.md) · [DataChannel](../../../../Modules/Network/Backend/VeroScriptDataChannel/Resources/Docs/User/it-IT/index.md) |
| Multimedia e GUI | [Platform](../../../../Modules/Multimedia/VeroScriptPlatform/Resources/Docs/User/it-IT/index.md) · [Graphics](../../../../Modules/Multimedia/VeroScriptGraphics/Resources/Docs/User/it-IT/index.md) · [Audio](../../../../Modules/Multimedia/VeroScriptAudio/Resources/Docs/User/it-IT/index.md) · [Image](../../../../Modules/Multimedia/VeroScriptImage/Resources/Docs/User/it-IT/index.md) · [Font](../../../../Modules/Multimedia/VeroScriptFont/Resources/Docs/User/it-IT/index.md) · [Gui](../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/User/it-IT/index.md) · [Sdl3](../../../../Modules/Multimedia/Backend/VeroScriptSdl3/Resources/Docs/User/it-IT/index.md) · [Stb](../../../../Modules/Multimedia/Backend/VeroScriptStb/Resources/Docs/User/it-IT/index.md) · [FontBackend](../../../../Modules/Multimedia/Backend/VeroScriptFontBackend/Resources/Docs/User/it-IT/index.md) · [RmlUi](../../../../Modules/Multimedia/Backend/VeroScriptRmlUi/Resources/Docs/User/it-IT/index.md) · [Media](../../../../Modules/Multimedia/VeroScriptMedia/Resources/Docs/User/it-IT/index.md) · [MediaGStreamer](../../../../Modules/Multimedia/Backend/VeroScriptMediaGStreamer/Resources/Docs/User/it-IT/index.md) · [CEF](../../../../Modules/Multimedia/VeroScriptCEF/Resources/Docs/User/it-IT/index.md) · [WebView](../../../../Modules/Multimedia/VeroScriptWebView/Resources/Docs/User/it-IT/index.md) · [WebViewBackend](../../../../Modules/Multimedia/Backend/VeroScriptWebViewBackend/Resources/Docs/User/it-IT/index.md) · [GuiMedia](../../../../Modules/Multimedia/VeroScriptGuiMedia/Resources/Docs/User/it-IT/index.md) · [GuiCEF](../../../../Modules/Multimedia/VeroScriptGuiCEF/Resources/Docs/User/it-IT/index.md) · [GuiWebView](../../../../Modules/Multimedia/VeroScriptGuiWebView/Resources/Docs/User/it-IT/index.md) |

[Avvisi di terze parti e licenze originali](../../../Licenses/README.md)

<!-- docs-navigation -->

---

[Guida utente](index.md)

Lingua: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
