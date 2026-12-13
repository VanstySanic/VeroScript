# Guia de lançamento do Core 0.2.1

Este guia cobre as alterações no código-fonte do Core 0.2.1 e nos produtos associados. Cada produto tem sua própria versão e pode ser lançado em cronograma diferente. Verifique os [downloads](https://github.com/VanstySanic/VeroScript/releases) e o manifesto de lançamento do produto e destino que você usa antes de atualizar. A tabela registra as versões de produto associadas ao Core 0.2.1.

## Alterações para autores de scripts

- Mapas e conjuntos, incluindo variantes ordenadas e variantes que permitem chaves duplicadas, podem usar instâncias de classe de script como chaves. Aliases da mesma instância compartilham a mesma chave. Instâncias distintas com campos iguais mantêm chaves distintas. Chaves nulas e tipadas por interface são rejeitadas. Consulte [regras de chaves de contêineres](../../../../VeroScript/Resources/Docs/User/pt-BR/language-basics/containers.md).
- `yield;`, `yield value;` e `await expression` suportam suspensão conduzida pelo host quando a Session C++ opta por habilitá-la e a VM selecionada oferece suporte. As chamadas comuns da CLI e do Interop permanecem síncronas. `task.await()` continua sendo uma chamada bloqueante. Consulte as [regras da linguagem](../../../../VeroScript/Resources/Docs/User/pt-BR/standard-library/concurrent.md#host-driven-coroutines) e o [tutorial de host C++](../../Tutorials/pt-BR/standard-library/09-concurrency-and-events.md#host-driven-coroutine-example).
- `context.declarations(target, module, owner)` filtra declarações em processadores de tempo de compilação. `context.has_top_level_function(name)` verifica a existência de uma função de nível superior no módulo atual. Consulte o [guia de extensões do compilador](../../../../VeroScript/Resources/Docs/User/pt-BR/standard-library/compiler.md).

## Antes de atualizar

1. Instale um conjunto compatível de ferramentas, SDKs e provedores nativos para o seu destino. Use cabeçalhos e bibliotecas do mesmo build, com arquitetura e configurações de runtime C++ compatíveis.
2. Reverifique códigos-fonte `.vs` e recompile caches `.vsbc`, aplicativos `.vsapp` e bibliotecas `.vslib` com a cadeia de ferramentas correspondente. Gere novamente saídas AOT que você implanta. Core e bytecode usam `0.2.1` neste lançamento. As ABIs C Interop e WebAssembly permanecem cada uma em `0.1.1`. Consulte [versionamento e compatibilidade](../../../../VeroScript/Resources/Docs/User/pt-BR/language-reference/versioning.md).

## Produtos e ferramentas

| Produto | Versão registrada | O que ler |
| --- | --- | --- |
| Runtime | 0.2.1 | [Alterações na CLI, depuração e implantação de aplicativos](runtime-0.2.1.md) |
| Core SDK | 0.2.1 | [Inspeção de declarações e integração de build](../../../../VeroScript/Resources/Docs/Releases/pt-BR/0.2.1.md) |
| SDK C++ | 0.2.1 | [Corrotinas de Session, recarregamento e valores de host](../../../../Extensions/Language/Cpp/Resources/Docs/Releases/pt-BR/0.2.1.md) |
| Interop SDK | 0.2.1 | [ABI C, chaves de objeto e propriedade de sessão](../../../../VeroScriptInterop/Resources/Docs/Releases/pt-BR/0.2.1.md) |
| Bytecode VM | 0.2.1 | [Capacidade de suspensão e seleção de backend](../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/Releases/pt-BR/0.2.1.md) |
| AsmJit | 0.2.1 | [Execução nativa e diagnósticos](../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/Releases/pt-BR/0.2.1.md) |
| SDK C# | 0.2.1 | [Tempo de vida gerenciado, NuGet e saída AOT](../../../../Extensions/Language/CSharp/Resources/Docs/Releases/pt-BR/0.2.1.md) |
| GUI | 0.2.1 | [Importações de marcação, reutilização de quadros e animação](../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/Releases/pt-BR/0.2.1.md) |
| RmlUi | 0.2.1 | [Edição de texto e tratamento de entrada](../../../../Modules/Multimedia/Backend/VeroScriptRmlUi/Resources/Docs/Releases/pt-BR/0.2.1.md) |
| SDK Python | 0.2.1 | [Guia do SDK](../../../../Extensions/Language/Python/Resources/Docs/User/pt-BR/index.md). O código-fonte protege valores retidos durante chamadas nativas e trata chaves de objeto consistentemente em [Python AOT](../../../../Extensions/Language/Python/Resources/Docs/User/pt-BR/aot.md). |
| WebAssembly SDK | 0.2.1 | [Guia do SDK](../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/pt-BR/index.md). O JSON de resultado substitui UTF-8 inválido por `U+FFFD`. Implante carregador, Wasm, vinculações e declarações do mesmo build. |
| Extensões VS Code | 0.2.1 cada | Depuração preparada em [VeroScript](../../../../Extensions/Editor/VSCode/VeroScriptVSCode/CHANGELOG.md#021) e tarefas com caminho absoluto sem workspace ativo tanto em VeroScript quanto em [VeroScript GUI](../../../../Extensions/Editor/VSCode/VeroScriptGuiVSCode/CHANGELOG.md#021). |
| Plugins JetBrains | 0.2.1 cada | [VeroScript](../../../../Extensions/Editor/JetBrains/VeroScriptJetBrains/Resources/Docs/User/pt-BR/index.md) adiciona modos de depuração preparada para hosts compatíveis. [VeroScript GUI](../../../../Extensions/Editor/JetBrains/VeroScriptGuiJetBrains/Resources/Docs/User/pt-BR/index.md) melhora validação de nome de aplicativo e navegação de diagnósticos. |
| Resources | 0.2.1 | O [guia do usuário e tutoriais](../../User/pt-BR/index.md) e exemplos de script possuem uma distribuição Resources separada para uso offline. |

Consulte o índice de lançamentos para os produtos disponíveis no seu destino. Verifique versões de dependências, ABI e identidade de build registradas em cada pacote.

Consulte o [guia de instalação](../../../../VeroScriptInstaller/Resources/Docs/User/pt-BR/index.md) para o produto de que você precisa. Módulos opcionais possuem suas próprias entradas de distribuição e requisitos de destino. Os adaptadores Android e iOS estão registrados na versão `0.2.1`.

---

[Notas de versão](index.md)

<!-- locale-navigation -->

[English](../en-US/core-0.2.1.md) · [Deutsch](../de-DE/core-0.2.1.md) · [Español](../es-ES/core-0.2.1.md) · [Français](../fr-FR/core-0.2.1.md) · [Italiano](../it-IT/core-0.2.1.md) · [日本語](../ja-JP/core-0.2.1.md) · [한국어](../ko-KR/core-0.2.1.md) · **Português** · [Русский](../ru-RU/core-0.2.1.md) · [简体中文](../zh-CN/core-0.2.1.md) · [繁體中文](../zh-TW/core-0.2.1.md)
