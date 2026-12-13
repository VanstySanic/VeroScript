# Documentación de VeroScript

[Código fuente en GitHub](https://github.com/VanstySanic/VeroScript)

VeroScript es un lenguaje de scripting integrable. Elige un tutorial para aprender una tarea o una referencia para consultar sintaxis, API públicas, configuración y límites.

El despliegue multiplataforma incluye paquetes de Runtime de escritorio y Core SDK para Windows, Linux y macOS, SDK y adaptadores de lenguajes anfitriones (C++, C Interop, Python, C#, Java de escritorio, JavaScript, TypeScript, Lua, Rust y Visual Basic), integración móvil experimental nativa y multilenguaje para Android/iOS, y un SDK de WebAssembly para navegadores y anfitriones WebAssembly. Elige el paquete para el sistema operativo y la arquitectura de CPU de destino; cada guía de módulo define sus dependencias y backends disponibles.

## Comenzar a leer

[Tutoriales](../../Tutorials/es-ES/index.md) · [Introducción](../../../../VeroScript/Resources/Docs/User/es-ES/introduction.md) · [Fundamentos del lenguaje](../../../../VeroScript/Resources/Docs/User/es-ES/language-basics/index.md) · [Biblioteca estándar](../../../../VeroScript/Resources/Docs/User/es-ES/standard-library/index.md) · [Referencia del lenguaje](../../../../VeroScript/Resources/Docs/User/es-ES/language-reference/index.md) · [Ejemplos](../../../../VeroScript/Resources/Docs/User/es-ES/examples.md) · [Cadena de herramientas](toolchain/index.md)

Los ejemplos del índice de ejemplos son scripts completos. Los fragmentos cortos de referencia pueden necesitar declaraciones adicionales. Sigue la guía del módulo seleccionado para ver los componentes necesarios, versiones y destinos admitidos.

## Referencias de módulos

| Área | Referencias |
| --- | --- |
| Lenguaje y herramientas | [VeroScript](../../../../VeroScript/Resources/Docs/User/es-ES/index.md) · [CLI](../../../../VeroScriptCli/Resources/Docs/User/es-ES/index.md) · [Tooling](../../../../VeroScriptTooling/Resources/Docs/User/es-ES/index.md) |
| SDK de lenguajes anfitriones | [Interop](../../../../VeroScriptInterop/Resources/Docs/User/es-ES/index.md) · [C++](../../../../Extensions/Language/Cpp/Resources/Docs/User/es-ES/index.md) · [Python](../../../../Extensions/Language/Python/Resources/Docs/User/es-ES/index.md) · [C#](../../../../Extensions/Language/CSharp/Resources/Docs/User/es-ES/index.md) · [Java](../../../../Extensions/Language/Java/Resources/Docs/User/es-ES/index.md) · [Adaptadores de lenguajes](toolchain/source-adapters.md) · [WebAssembly](../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/es-ES/index.md) |
| Motores de ejecución | [Bytecode VM](../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/User/es-ES/index.md) · [AsmJit](../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/User/es-ES/index.md) |
| Paquetes y aplicaciones | [PackageManager](../../../../VeroScriptPackageManager/Resources/Docs/User/es-ES/index.md) · [Application](../../../../VeroScriptApplication/Resources/Docs/User/es-ES/index.md) · [Build](../../../../VeroScriptBuild/Resources/Docs/User/es-ES/index.md) · [Installer](../../../../VeroScriptInstaller/Resources/Docs/User/es-ES/index.md) |
| Editores | [VS Code](../../../../Extensions/Editor/VSCode/VeroScriptVSCode/Resources/Docs/User/es-ES/index.md) · [VS Code GUI](../../../../Extensions/Editor/VSCode/VeroScriptGuiVSCode/Resources/Docs/User/es-ES/index.md) · [JetBrains](../../../../Extensions/Editor/JetBrains/VeroScriptJetBrains/Resources/Docs/User/es-ES/index.md) · [JetBrains GUI](../../../../Extensions/Editor/JetBrains/VeroScriptGuiJetBrains/Resources/Docs/User/es-ES/index.md) |
| Plataformas embebidas | [Mobile](../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/User/es-ES/index.md) · [Android](../../../../Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Docs/User/es-ES/index.md) · [iOS](../../../../Extensions/Platform/Mobile/VeroScriptIOS/Resources/Docs/User/es-ES/index.md) |
| Datos y red | [JSON](../../../../Modules/Network/VeroScriptJson/Resources/Docs/User/es-ES/index.md) · [Network](../../../../Modules/Network/VeroScriptNetwork/Resources/Docs/User/es-ES/index.md) · [HTTP](../../../../Modules/Network/VeroScriptHttp/Resources/Docs/User/es-ES/index.md) · [WebSocket](../../../../Modules/Network/VeroScriptWebSocket/Resources/Docs/User/es-ES/index.md) · [Boost](../../../../Modules/Network/Backend/VeroScriptBoost/Resources/Docs/User/es-ES/index.md) · [Curl](../../../../Modules/Network/Backend/VeroScriptCurl/Resources/Docs/User/es-ES/index.md) · [P2P](../../../../Modules/Network/VeroScriptP2P/Resources/Docs/User/es-ES/index.md) · [DataChannel](../../../../Modules/Network/Backend/VeroScriptDataChannel/Resources/Docs/User/es-ES/index.md) |
| Multimedia y GUI | [Platform](../../../../Modules/Multimedia/VeroScriptPlatform/Resources/Docs/User/es-ES/index.md) · [Graphics](../../../../Modules/Multimedia/VeroScriptGraphics/Resources/Docs/User/es-ES/index.md) · [Audio](../../../../Modules/Multimedia/VeroScriptAudio/Resources/Docs/User/es-ES/index.md) · [Image](../../../../Modules/Multimedia/VeroScriptImage/Resources/Docs/User/es-ES/index.md) · [Font](../../../../Modules/Multimedia/VeroScriptFont/Resources/Docs/User/es-ES/index.md) · [Gui](../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/User/es-ES/index.md) · [Sdl3](../../../../Modules/Multimedia/Backend/VeroScriptSdl3/Resources/Docs/User/es-ES/index.md) · [Stb](../../../../Modules/Multimedia/Backend/VeroScriptStb/Resources/Docs/User/es-ES/index.md) · [FontBackend](../../../../Modules/Multimedia/Backend/VeroScriptFontBackend/Resources/Docs/User/es-ES/index.md) · [RmlUi](../../../../Modules/Multimedia/Backend/VeroScriptRmlUi/Resources/Docs/User/es-ES/index.md) · [Media](../../../../Modules/Multimedia/VeroScriptMedia/Resources/Docs/User/es-ES/index.md) · [MediaGStreamer](../../../../Modules/Multimedia/Backend/VeroScriptMediaGStreamer/Resources/Docs/User/es-ES/index.md) · [CEF](../../../../Modules/Multimedia/VeroScriptCEF/Resources/Docs/User/es-ES/index.md) · [WebView](../../../../Modules/Multimedia/VeroScriptWebView/Resources/Docs/User/es-ES/index.md) · [WebViewBackend](../../../../Modules/Multimedia/Backend/VeroScriptWebViewBackend/Resources/Docs/User/es-ES/index.md) · [GuiMedia](../../../../Modules/Multimedia/VeroScriptGuiMedia/Resources/Docs/User/es-ES/index.md) · [GuiCEF](../../../../Modules/Multimedia/VeroScriptGuiCEF/Resources/Docs/User/es-ES/index.md) · [GuiWebView](../../../../Modules/Multimedia/VeroScriptGuiWebView/Resources/Docs/User/es-ES/index.md) |

[Avisos de terceros y licencias originales](../../../Licenses/README.md)

<!-- docs-navigation -->

---

[Documentación de usuario](index.md)

Idioma: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
