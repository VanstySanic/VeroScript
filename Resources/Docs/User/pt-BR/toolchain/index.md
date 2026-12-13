# Cadeia de ferramentas

A cadeia de ferramentas do VeroScript cobre verificação e execução de scripts, criação de pacotes, depuração, geração AOT, catálogos de vinculação, integração com hosts e SDKs para navegadores e hosts multilíngues.

## Mapa da documentação

- [Índice de exemplos](../../../../../VeroScript/Resources/Docs/User/pt-BR/examples.md): exemplos executáveis organizados por linguagem, biblioteca padrão e tópicos da cadeia de ferramentas.
- [SDK C++](../../../../../Extensions/Language/Cpp/Resources/Docs/User/pt-BR/index.md): incorporação nativa, vinculações de host, AOT, frontend C++, BindGen e Transpiler.
- [Ferramenta de linha de comando](../../../../../VeroScriptCli/Resources/Docs/User/pt-BR/index.md): execução, verificação, caminhos de importação, macros, backends e variáveis de ambiente.
- [Pacotes e distribuição](../../../../../VeroScriptCli/Resources/Docs/User/pt-BR/packages.md): `.vsapp`, `.vslib`, versões de pacotes, inspeção e regras de distribuição.
- [Depuração](../../../../../VeroScriptTooling/Resources/Docs/User/pt-BR/debugging.md): DAP sobre entrada/saída padrão, depuração TCP e sessões de editor.
- [Módulo Tooling](../../../../../VeroScriptTooling/Resources/Docs/User/pt-BR/index.md): analisador, formatador, servidor de linguagem, consultas de workspace e transporte de depuração.
- [Language Server Protocol](../../../../../VeroScriptTooling/Resources/Docs/User/pt-BR/lsp.md): transporte, ciclo de vida, capacidades, sincronização, configuração e localização.
- [WebAssembly/WASM SDK](../../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/pt-BR/index.md): wrapper TypeScript, descoberta de catálogos de idioma, arquivos virtuais, ABI C e fronteiras de navegador.
- [SDK Python](../../../../../Extensions/Language/Python/Resources/Docs/User/pt-BR/index.md): sessão CPython, valores, vinculações de host, pacotes, reflexão e fronteira de localização.
- [SDK C#](../../../../../Extensions/Language/CSharp/Resources/Docs/User/pt-BR/index.md): sessão gerenciada .NET, valores, vinculações de host, pacotes, reflexão e regras de propriedade.
- [SDK Java](../../../../../Extensions/Language/Java/Resources/Docs/User/pt-BR/index.md): sessão JNI para JVM de desktop (JDK 17+), valores, vinculações de host, pacotes, reflexão e ferramentas de código-fonte Java.
- [Adaptadores de linguagem](source-adapters.md): adaptadores de host desktop e móvel e ferramentas de código-fonte para JavaScript, TypeScript, Lua, Rust e Visual Basic.
- [Interop SDK](../../../../../VeroScriptInterop/Resources/Docs/User/pt-BR/index.md): sessões multilíngues, handles de valor, vinculações, pacotes, callbacks e regras de thread.
- Incorporação móvel: sessões e executores nativos de incorporação [Mobile](../../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/User/pt-BR/index.md), [Android](../../../../../Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Docs/User/pt-BR/index.md) e [iOS](../../../../../Extensions/Platform/Mobile/VeroScriptIOS/Resources/Docs/User/pt-BR/index.md).
- Motores de execução: backends de runtime [Bytecode VM](../../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/User/pt-BR/index.md) e [AsmJit](../../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/User/pt-BR/index.md).
- Empacotamento e aplicativos: [Application](../../../../../VeroScriptApplication/Resources/Docs/User/pt-BR/index.md), [Build](../../../../../VeroScriptBuild/Resources/Docs/User/pt-BR/index.md), [PackageManager](../../../../../VeroScriptPackageManager/Resources/Docs/User/pt-BR/index.md) e [Installer](../../../../../VeroScriptInstaller/Resources/Docs/User/pt-BR/index.md).
- [Localização de diagnósticos](../../../../../VeroScript/Resources/Docs/User/pt-BR/localization.md): diretórios dinâmicos de cultura, correspondência BCP 47, catálogos personalizados, fronteiras de SDK e comportamento de fallback.

Mantenha os comandos da cadeia de ferramentas e as versões da linguagem compatíveis. Use `veroscript --version` para inspecionar a versão instalada; selecione o idioma de diagnóstico com `--lang` ou `VERO_LANG`.

<!-- docs-navigation -->

---

[Documentação do usuário](../index.md) · [VeroScript](../index.md)

Idioma: [en-US](../../en-US/toolchain/index.md) · [de-DE](../../de-DE/toolchain/index.md) · [es-ES](../../es-ES/toolchain/index.md) · [fr-FR](../../fr-FR/toolchain/index.md) · [it-IT](../../it-IT/toolchain/index.md) · [ja-JP](../../ja-JP/toolchain/index.md) · [ko-KR](../../ko-KR/toolchain/index.md) · [pt-BR](index.md) · [ru-RU](../../ru-RU/toolchain/index.md) · [zh-CN](../../zh-CN/toolchain/index.md) · [zh-TW](../../zh-TW/toolchain/index.md)
