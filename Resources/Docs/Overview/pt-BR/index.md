# Visão geral integrada do VeroScript

[Código-fonte no GitHub](https://github.com/VanstySanic/VeroScript)

Esta visão geral conecta a linguagem, as ferramentas, os SDKs de host e os guias de manutenção por tarefa. Siga as referências de módulo para semântica detalhada, APIs e limites; mantenha aqui as relações entre módulos e os caminhos de leitura.

<a id="cross-platform-deployment"></a>

## Implantação multiplataforma

| Implantação | Configurações de destino | Guia |
| --- | --- | --- |
| Runtime de desktop e SDKs | Windows (x86, x64, ARM64); Linux (x64, ARM64); macOS (x64, ARM64) | [Instalação e distribuição](../../../../VeroScriptInstaller/Resources/Docs/User/pt-BR/index.md) |
| Incorporação móvel | Adaptadores nativos para Android e iOS, além de incorporação móvel em C#, Visual Basic, Python, JavaScript/TypeScript, Lua e Rust (experimental) | [SDK Móvel](../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/User/pt-BR/index.md) |
| Navegador / WebAssembly | WebAssembly | [WebAssembly SDK](../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/pt-BR/index.md) |

Escolha um pacote de lançamento para o seu sistema operacional e arquitetura de CPU. A disponibilidade de pacotes e o status de validação variam conforme o produto e a versão; consulte suas notas de plataforma para dependências, backends disponíveis e requisitos de implantação.

## Escolha um caminho de leitura

| Objetivo | Comece aqui | Continue com |
| --- | --- | --- |
| Escrever e executar scripts | [Introdução](../../../../VeroScript/Resources/Docs/User/pt-BR/introduction.md) → [Fundamentos da linguagem](../../../../VeroScript/Resources/Docs/User/pt-BR/language-basics/index.md) | [CLI](../../../../VeroScriptCli/Resources/Docs/User/pt-BR/index.md), [Biblioteca padrão](../../../../VeroScript/Resources/Docs/User/pt-BR/standard-library/index.md), [Índice de exemplos](../../../../VeroScript/Resources/Docs/User/pt-BR/examples.md) |
| Instalar, atualizar ou distribuir | [Instalação e distribuição](../../../../VeroScriptInstaller/Resources/Docs/User/pt-BR/index.md) | [Pacotes](../../../../VeroScriptCli/Resources/Docs/User/pt-BR/packages.md), [Referência da CLI](../../../../VeroScriptCli/Resources/Docs/User/pt-BR/index.md) |
| Incorporar scripts em um host | Selecione um SDK abaixo | [Fronteiras Interop](../../../../VeroScriptInterop/Resources/Docs/User/pt-BR/index.md), [Cadeia de ferramentas e integração](../../User/pt-BR/toolchain/index.md) |
| Editar, diagnosticar e depurar | [Referência da CLI](../../../../VeroScriptCli/Resources/Docs/User/pt-BR/index.md) | [LSP](../../../../VeroScriptTooling/Resources/Docs/User/pt-BR/lsp.md), [Depuração](../../../../VeroScriptTooling/Resources/Docs/User/pt-BR/debugging.md), [Localização de diagnósticos](../../../../VeroScript/Resources/Docs/User/pt-BR/localization.md) |
| Desenvolver ou manter a implementação | [Caminho de leitura do desenvolvedor](#developer-reading-path) | [Todos os guias de desenvolvedor](../../Developer/pt-BR/index.md) |

Confirme os componentes e versões instalados antes de escolher um backend de execução, vinculações de host ou configuração de pacotes. Comandos e exemplos de SDK requerem os componentes correspondentes; a documentação de referência não substitui verificações de build e aceitação de runtime.

## Selecione um SDK de host

| Host | Referência do usuário | Entrada de manutenção |
| --- | --- | --- |
| C++ nativo | [SDK C++](../../../../Extensions/Language/Cpp/Resources/Docs/User/pt-BR/index.md) | [Módulos C++](../../../../Extensions/Language/Cpp/Resources/Docs/Developer/pt-BR/index.md) |
| ABI C ou host personalizado | [Interop SDK](../../../../VeroScriptInterop/Resources/Docs/User/pt-BR/index.md) | [ABI e tempo de vida](../../../../VeroScriptInterop/Resources/Docs/Developer/pt-BR/abi-and-lifetime.md) |
| CPython | [SDK Python](../../../../Extensions/Language/Python/Resources/Docs/User/pt-BR/index.md) | [Módulos Python](../../../../Extensions/Language/Python/Resources/Docs/Developer/pt-BR/index.md) |
| .NET / C# | [SDK C#](../../../../Extensions/Language/CSharp/Resources/Docs/User/pt-BR/index.md) | [Módulos C#](../../../../Extensions/Language/CSharp/Resources/Docs/Developer/pt-BR/index.md) |
| JVM de desktop / Java | [SDK Java](../../../../Extensions/Language/Java/Resources/Docs/User/pt-BR/index.md) | [Módulo Java](../../../../Extensions/Language/Java/Resources/Docs/Developer/pt-BR/index.md) |
| JavaScript / TypeScript (Node.js e React Native) | [Adaptadores de linguagem — JavaScript / TypeScript](../../User/pt-BR/toolchain/source-adapters.md#javascript) | [Manutenção de adaptadores](../../Developer/pt-BR/source-adapters.md#javascript) |
| Lua 5.4 (Desktop e Mobile) | [Adaptadores de linguagem — Lua](../../User/pt-BR/toolchain/source-adapters.md#lua) | [Manutenção de adaptadores](../../Developer/pt-BR/source-adapters.md#lua) |
| Rust (Desktop e Mobile) | [Adaptadores de linguagem — Rust](../../User/pt-BR/toolchain/source-adapters.md#rust) | [Manutenção de adaptadores](../../Developer/pt-BR/source-adapters.md#rust) |
| Visual Basic (.NET Desktop e Mobile) | [Adaptadores de linguagem — Visual Basic](../../User/pt-BR/toolchain/source-adapters.md#visual-basic) | [Manutenção de adaptadores](../../Developer/pt-BR/source-adapters.md#visual-basic) |
| Android e iOS (Mobile Nativo) | [SDK Móvel](../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/User/pt-BR/index.md) | [Módulo Mobile](../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/Developer/pt-BR/index.md) |
| Navegador / WebAssembly | [WebAssembly SDK](../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/pt-BR/index.md) | [Módulo WebAssembly](../../../../Extensions/Platform/WebAssembly/Resources/Docs/Developer/pt-BR/index.md) |

Consulte o contrato do SDK escolhido para valores, handles, callbacks, threads e descarte. Subconjuntos de código-fonte suportados, restrições de AOT e ambientes de destino são definidos pela documentação de cada módulo; apenas o nome de uma linguagem não estabelece compatibilidade.

<a id="developer-reading-path"></a>

## Caminho de leitura do desenvolvedor

1. Leia [Arquitetura e pipeline do Core](../../../../VeroScript/Resources/Docs/Developer/pt-BR/architecture-and-pipeline.md) e [Execução e estado](../../../../VeroScript/Resources/Docs/Developer/pt-BR/execution-and-state.md) para limites de compilação, execução e estado; continue com [JIT e concorrência](../../../../VeroScript/Resources/Docs/Developer/pt-BR/jit-and-concurrency.md) ao trabalhar em backends ou concorrência.
2. Siga as fronteiras de host em [Interop](../../../../VeroScriptInterop/Resources/Docs/Developer/pt-BR/index.md), [Sessões C++](../../../../Extensions/Language/Cpp/Resources/Docs/Developer/pt-BR/session.md) e nos guias de adaptadores de linguagem relevantes.
3. Siga as fronteiras de ferramentas em [CLI](../../../../VeroScriptCli/Resources/Docs/Developer/pt-BR/index.md) e [Protocolos de Tooling](../../../../VeroScriptTooling/Resources/Docs/Developer/pt-BR/architecture-and-protocols.md).
4. Antes de um lançamento, revise [Build e ativos](../../../../VeroScript/Resources/Docs/Developer/pt-BR/build-and-assets.md), [Build e empacotamento do instalador](../../../../VeroScriptInstaller/Resources/Docs/Developer/pt-BR/build-and-bundle.md) e [Procedimento de validação de lançamento](../../../../VeroScriptInstaller/Resources/Docs/Developer/pt-BR/release-validation.md).

Resultados de validação anteriores aplicam-se apenas às fontes, artefatos e ambientes registrados. Siga o [Procedimento de validação de lançamento](../../../../VeroScriptInstaller/Resources/Docs/Developer/pt-BR/release-validation.md) para builds de produto, verificações de integridade e registros de aceitação de runtime; mantenha evidências em diretórios de saída ignorados.

## Documentação e publicação

Use a [entrada do usuário](../../User/pt-BR/index.md) para o mapa completo de módulos. A propriedade da documentação, a manutenção localizada, os comandos de validação e o empacotamento All/User são mantidos no [guia de manutenção da documentação](../../Developer/pt-BR/index.md).

Links e âncoras de documentos publicados funcionam offline; referências de código-fonte e sites externos requerem conexão de rede. Use a coleção User para uso e tutoriais, e All para guias de manutenção e padrões. Nenhuma coleção inclui History.

[Documentação do usuário](../../User/pt-BR/index.md) · [Documentação do desenvolvedor](../../Developer/pt-BR/index.md)

<!-- locale-navigation -->

Idioma: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
