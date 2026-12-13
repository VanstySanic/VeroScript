# Documentation VeroScript

[Code source sur GitHub](https://github.com/VanstySanic/VeroScript)

VeroScript est un langage de script embarquable. Choisissez un tutoriel pour apprendre une tâche ou une référence pour consulter la syntaxe, les API publiques, la configuration et les limites.

Le déploiement multiplateforme comprend les distributions Runtime et SDK principaux pour Windows, Linux et macOS, les SDK et adaptateurs de langages hôtes (C++, C Interop, Python, C#, Java de bureau, JavaScript, TypeScript, Lua, Rust et Visual Basic), l’intégration mobile expérimentale Android/iOS native et multilingue, ainsi qu’un SDK WebAssembly pour les navigateurs et hôtes WebAssembly. Choisissez le paquet correspondant au système et à l’architecture cibles ; chaque guide de module précise ses dépendances et les moteurs disponibles.

## Commencer la lecture

[Tutoriels](../../Tutorials/fr-FR/index.md) · [Introduction](../../../../VeroScript/Resources/Docs/User/fr-FR/introduction.md) · [Bases du langage](../../../../VeroScript/Resources/Docs/User/fr-FR/language-basics/index.md) · [Bibliothèque standard](../../../../VeroScript/Resources/Docs/User/fr-FR/standard-library/index.md) · [Référence du langage](../../../../VeroScript/Resources/Docs/User/fr-FR/language-reference/index.md) · [Exemples](../../../../VeroScript/Resources/Docs/User/fr-FR/examples.md) · [Chaîne d’outils](toolchain/index.md)

Les exemples de l’index sont des scripts complets. Les extraits courts des références peuvent nécessiter des déclarations supplémentaires. Consultez le guide du module choisi pour les composants, versions et cibles pris en charge.

## Références des modules

| Domaine | Références |
| --- | --- |
| Langage et outils | [VeroScript](../../../../VeroScript/Resources/Docs/User/fr-FR/index.md) · [CLI](../../../../VeroScriptCli/Resources/Docs/User/fr-FR/index.md) · [Tooling](../../../../VeroScriptTooling/Resources/Docs/User/fr-FR/index.md) |
| SDK hôtes | [Interop](../../../../VeroScriptInterop/Resources/Docs/User/fr-FR/index.md) · [C++](../../../../Extensions/Language/Cpp/Resources/Docs/User/fr-FR/index.md) · [Python](../../../../Extensions/Language/Python/Resources/Docs/User/fr-FR/index.md) · [C#](../../../../Extensions/Language/CSharp/Resources/Docs/User/fr-FR/index.md) · [Java](../../../../Extensions/Language/Java/Resources/Docs/User/fr-FR/index.md) · [Adaptateurs de langage](toolchain/source-adapters.md) · [WebAssembly](../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/fr-FR/index.md) |
| Moteurs d’exécution | [Bytecode VM](../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/User/fr-FR/index.md) · [AsmJit](../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/User/fr-FR/index.md) |
| Paquets et applications | [PackageManager](../../../../VeroScriptPackageManager/Resources/Docs/User/fr-FR/index.md) · [Application](../../../../VeroScriptApplication/Resources/Docs/User/fr-FR/index.md) · [Build](../../../../VeroScriptBuild/Resources/Docs/User/fr-FR/index.md) · [Installer](../../../../VeroScriptInstaller/Resources/Docs/User/fr-FR/index.md) |
| Éditeurs | [VS Code](../../../../Extensions/Editor/VSCode/VeroScriptVSCode/Resources/Docs/User/fr-FR/index.md) · [VS Code GUI](../../../../Extensions/Editor/VSCode/VeroScriptGuiVSCode/Resources/Docs/User/fr-FR/index.md) · [JetBrains](../../../../Extensions/Editor/JetBrains/VeroScriptJetBrains/Resources/Docs/User/fr-FR/index.md) · [JetBrains GUI](../../../../Extensions/Editor/JetBrains/VeroScriptGuiJetBrains/Resources/Docs/User/fr-FR/index.md) |
| Plateformes embarquées | [Mobile](../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/User/fr-FR/index.md) · [Android](../../../../Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Docs/User/fr-FR/index.md) · [iOS](../../../../Extensions/Platform/Mobile/VeroScriptIOS/Resources/Docs/User/fr-FR/index.md) |
| Données et réseau | [JSON](../../../../Modules/Network/VeroScriptJson/Resources/Docs/User/fr-FR/index.md) · [Network](../../../../Modules/Network/VeroScriptNetwork/Resources/Docs/User/fr-FR/index.md) · [HTTP](../../../../Modules/Network/VeroScriptHttp/Resources/Docs/User/fr-FR/index.md) · [WebSocket](../../../../Modules/Network/VeroScriptWebSocket/Resources/Docs/User/fr-FR/index.md) · [Boost](../../../../Modules/Network/Backend/VeroScriptBoost/Resources/Docs/User/fr-FR/index.md) · [Curl](../../../../Modules/Network/Backend/VeroScriptCurl/Resources/Docs/User/fr-FR/index.md) · [P2P](../../../../Modules/Network/VeroScriptP2P/Resources/Docs/User/fr-FR/index.md) · [DataChannel](../../../../Modules/Network/Backend/VeroScriptDataChannel/Resources/Docs/User/fr-FR/index.md) |
| Multimédia et GUI | [Platform](../../../../Modules/Multimedia/VeroScriptPlatform/Resources/Docs/User/fr-FR/index.md) · [Graphics](../../../../Modules/Multimedia/VeroScriptGraphics/Resources/Docs/User/fr-FR/index.md) · [Audio](../../../../Modules/Multimedia/VeroScriptAudio/Resources/Docs/User/fr-FR/index.md) · [Image](../../../../Modules/Multimedia/VeroScriptImage/Resources/Docs/User/fr-FR/index.md) · [Font](../../../../Modules/Multimedia/VeroScriptFont/Resources/Docs/User/fr-FR/index.md) · [Gui](../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/User/fr-FR/index.md) · [Sdl3](../../../../Modules/Multimedia/Backend/VeroScriptSdl3/Resources/Docs/User/fr-FR/index.md) · [Stb](../../../../Modules/Multimedia/Backend/VeroScriptStb/Resources/Docs/User/fr-FR/index.md) · [FontBackend](../../../../Modules/Multimedia/Backend/VeroScriptFontBackend/Resources/Docs/User/fr-FR/index.md) · [RmlUi](../../../../Modules/Multimedia/Backend/VeroScriptRmlUi/Resources/Docs/User/fr-FR/index.md) · [Media](../../../../Modules/Multimedia/VeroScriptMedia/Resources/Docs/User/fr-FR/index.md) · [MediaGStreamer](../../../../Modules/Multimedia/Backend/VeroScriptMediaGStreamer/Resources/Docs/User/fr-FR/index.md) · [CEF](../../../../Modules/Multimedia/VeroScriptCEF/Resources/Docs/User/fr-FR/index.md) · [WebView](../../../../Modules/Multimedia/VeroScriptWebView/Resources/Docs/User/fr-FR/index.md) · [WebViewBackend](../../../../Modules/Multimedia/Backend/VeroScriptWebViewBackend/Resources/Docs/User/fr-FR/index.md) · [GuiMedia](../../../../Modules/Multimedia/VeroScriptGuiMedia/Resources/Docs/User/fr-FR/index.md) · [GuiCEF](../../../../Modules/Multimedia/VeroScriptGuiCEF/Resources/Docs/User/fr-FR/index.md) · [GuiWebView](../../../../Modules/Multimedia/VeroScriptGuiWebView/Resources/Docs/User/fr-FR/index.md) |

[Avis tiers et licences d’origine](../../../Licenses/README.md)

<!-- docs-navigation -->

---

[Documentation utilisateur](index.md)

Langue: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
