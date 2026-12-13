# Documentação do VeroScript

[Código-fonte no GitHub](https://github.com/VanstySanic/VeroScript)

VeroScript é uma linguagem de script incorporável. Escolha um tutorial para aprender uma tarefa ou uma referência para consultar sintaxe, APIs públicas, configuração e limites.

A implantação multiplataforma inclui pacotes de Runtime de desktop e Core SDK para Windows, Linux e macOS, SDKs e adaptadores de linguagens host (C++, C Interop, Python, C#, Java para desktop, JavaScript, TypeScript, Lua, Rust e Visual Basic), incorporação móvel nativa e multilíngue experimental para Android/iOS e um WebAssembly SDK para navegadores e hosts WebAssembly. Escolha o pacote para o sistema operacional e arquitetura de CPU de destino; cada guia de módulo define suas dependências e backends disponíveis.

## Comece a ler

[Tutoriais](../../Tutorials/pt-BR/index.md) · [Introdução](../../../../VeroScript/Resources/Docs/User/pt-BR/introduction.md) · [Fundamentos da linguagem](../../../../VeroScript/Resources/Docs/User/pt-BR/language-basics/index.md) · [Biblioteca padrão](../../../../VeroScript/Resources/Docs/User/pt-BR/standard-library/index.md) · [Referência da linguagem](../../../../VeroScript/Resources/Docs/User/pt-BR/language-reference/index.md) · [Exemplos](../../../../VeroScript/Resources/Docs/User/pt-BR/examples.md) · [Cadeia de ferramentas](toolchain/index.md)

Os exemplos no índice de exemplos são scripts completos. Trechos curtos de referência podem exigir declarações ao redor. Siga o guia do módulo selecionado para componentes obrigatórios, versões e alvos suportados.

## Referências de módulos

| Área | Referências |
| --- | --- |
| Linguagem e ferramentas | [VeroScript](../../../../VeroScript/Resources/Docs/User/pt-BR/index.md) · [CLI](../../../../VeroScriptCli/Resources/Docs/User/pt-BR/index.md) · [Tooling](../../../../VeroScriptTooling/Resources/Docs/User/pt-BR/index.md) |
| SDKs de host | [Interop](../../../../VeroScriptInterop/Resources/Docs/User/pt-BR/index.md) · [C++](../../../../Extensions/Language/Cpp/Resources/Docs/User/pt-BR/index.md) · [Python](../../../../Extensions/Language/Python/Resources/Docs/User/pt-BR/index.md) · [C#](../../../../Extensions/Language/CSharp/Resources/Docs/User/pt-BR/index.md) · [Java](../../../../Extensions/Language/Java/Resources/Docs/User/pt-BR/index.md) · [Adaptadores de linguagem](toolchain/source-adapters.md) · [WebAssembly](../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/pt-BR/index.md) |
| Motores de execução | [Bytecode VM](../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/User/pt-BR/index.md) · [AsmJit](../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/User/pt-BR/index.md) |
| Pacotes e aplicativos | [PackageManager](../../../../VeroScriptPackageManager/Resources/Docs/User/pt-BR/index.md) · [Application](../../../../VeroScriptApplication/Resources/Docs/User/pt-BR/index.md) · [Build](../../../../VeroScriptBuild/Resources/Docs/User/pt-BR/index.md) · [Installer](../../../../VeroScriptInstaller/Resources/Docs/User/pt-BR/index.md) |
| Editores | [VS Code](../../../../Extensions/Editor/VSCode/VeroScriptVSCode/Resources/Docs/User/pt-BR/index.md) · [VS Code GUI](../../../../Extensions/Editor/VSCode/VeroScriptGuiVSCode/Resources/Docs/User/pt-BR/index.md) · [JetBrains](../../../../Extensions/Editor/JetBrains/VeroScriptJetBrains/Resources/Docs/User/pt-BR/index.md) · [JetBrains GUI](../../../../Extensions/Editor/JetBrains/VeroScriptGuiJetBrains/Resources/Docs/User/pt-BR/index.md) |
| Plataformas embarcadas | [Mobile](../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/User/pt-BR/index.md) · [Android](../../../../Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Docs/User/pt-BR/index.md) · [iOS](../../../../Extensions/Platform/Mobile/VeroScriptIOS/Resources/Docs/User/pt-BR/index.md) |
| Dados e rede | [JSON](../../../../Modules/Network/VeroScriptJson/Resources/Docs/User/pt-BR/index.md) · [Network](../../../../Modules/Network/VeroScriptNetwork/Resources/Docs/User/pt-BR/index.md) · [HTTP](../../../../Modules/Network/VeroScriptHttp/Resources/Docs/User/pt-BR/index.md) · [WebSocket](../../../../Modules/Network/VeroScriptWebSocket/Resources/Docs/User/pt-BR/index.md) · [Boost](../../../../Modules/Network/Backend/VeroScriptBoost/Resources/Docs/User/pt-BR/index.md) · [Curl](../../../../Modules/Network/Backend/VeroScriptCurl/Resources/Docs/User/pt-BR/index.md) · [P2P](../../../../Modules/Network/VeroScriptP2P/Resources/Docs/User/pt-BR/index.md) · [DataChannel](../../../../Modules/Network/Backend/VeroScriptDataChannel/Resources/Docs/User/pt-BR/index.md) |
| Multimídia e GUI | [Platform](../../../../Modules/Multimedia/VeroScriptPlatform/Resources/Docs/User/pt-BR/index.md) · [Graphics](../../../../Modules/Multimedia/VeroScriptGraphics/Resources/Docs/User/pt-BR/index.md) · [Audio](../../../../Modules/Multimedia/VeroScriptAudio/Resources/Docs/User/pt-BR/index.md) · [Image](../../../../Modules/Multimedia/VeroScriptImage/Resources/Docs/User/pt-BR/index.md) · [Font](../../../../Modules/Multimedia/VeroScriptFont/Resources/Docs/User/pt-BR/index.md) · [Gui](../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/User/pt-BR/index.md) · [Sdl3](../../../../Modules/Multimedia/Backend/VeroScriptSdl3/Resources/Docs/User/pt-BR/index.md) · [Stb](../../../../Modules/Multimedia/Backend/VeroScriptStb/Resources/Docs/User/pt-BR/index.md) · [FontBackend](../../../../Modules/Multimedia/Backend/VeroScriptFontBackend/Resources/Docs/User/pt-BR/index.md) · [RmlUi](../../../../Modules/Multimedia/Backend/VeroScriptRmlUi/Resources/Docs/User/pt-BR/index.md) · [Media](../../../../Modules/Multimedia/VeroScriptMedia/Resources/Docs/User/pt-BR/index.md) · [MediaGStreamer](../../../../Modules/Multimedia/Backend/VeroScriptMediaGStreamer/Resources/Docs/User/pt-BR/index.md) · [CEF](../../../../Modules/Multimedia/VeroScriptCEF/Resources/Docs/User/pt-BR/index.md) · [WebView](../../../../Modules/Multimedia/VeroScriptWebView/Resources/Docs/User/pt-BR/index.md) · [WebViewBackend](../../../../Modules/Multimedia/Backend/VeroScriptWebViewBackend/Resources/Docs/User/pt-BR/index.md) · [GuiMedia](../../../../Modules/Multimedia/VeroScriptGuiMedia/Resources/Docs/User/pt-BR/index.md) · [GuiCEF](../../../../Modules/Multimedia/VeroScriptGuiCEF/Resources/Docs/User/pt-BR/index.md) · [GuiWebView](../../../../Modules/Multimedia/VeroScriptGuiWebView/Resources/Docs/User/pt-BR/index.md) |

[Avisos de terceiros e licenças originais](../../../Licenses/README.md)

<!-- docs-navigation -->

---

[Documentação do usuário](index.md)

Idioma: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
