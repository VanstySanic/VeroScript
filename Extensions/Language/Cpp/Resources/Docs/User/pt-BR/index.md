# SDK C++

O SDK C++ é a superfície de integração nativa para o VeroScript. Ele contém a
API de incorporação de runtime e as ferramentas de código-fonte voltadas para C++. A ABI C usada por
Python, C#, Rust e outros adaptadores é documentada separadamente no
[SDK Interop](../../../../../../../VeroScriptInterop/Resources/Docs/User/pt-BR/index.md).

## Escolha um módulo

| Módulo | Use-o para |
| --- | --- |
| [Incorporação](embedding.md) | Verificar, carregar, executar, chamar, recarregar e configurar o VeroScript a partir de um host C++. |
| [Bindings de host](bindings.md) | Descrever e registrar funções nativas, tipos de host, membros, operadores e tipos de host genéricos. |
| [AOT](aot.md) | Gerar código-fonte C++17 a partir de VeroScript para uma compilação nativa. |
| [Frontend C++](frontend.md) | Analisar o subconjunto C++17 suportado na AST pública compartilhada. |
| [BindGen](bindgen.md) | Gerar um Binding Catalog e referências de API legíveis por humanos a partir de declarações C++. |
| [Transpiler](transpiler.md) | Converter o subconjunto C++17 suportado em código-fonte VeroScript e mapas de código-fonte. |

O frontend é compartilhado por BindGen e Transpiler. Ele aceita deliberadamente um
subconjunto delimitado de declarações/código-fonte e falha de forma segura com diagnósticos quando uma
construção não consegue preservar seu significado. O BindGen descreve uma superfície nativa
existente; o Transpiler converte semântica de código-fonte; nenhuma das ferramentas é um compilador
C++ geral.

## Ordem de integração

Para uma aplicação host, use esta ordem:

<a id="explicit-vm-selection"></a>

Antes da execução, selecione uma VM compatível por meio de `FEngineConfig::VmBackendFactory`/`VmBackendPath` ou da API de seleção da Session. Vincular apenas o SDK C++ não seleciona um interpretador. Processadores de compilação em script também precisam de uma VM. Siga [VeroScriptBytecodeVm](../../../../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/User/pt-BR/index.md) para os alvos de SDK e a configuração necessários.

1. Escolha `VeroScriptEngine` para trabalho único ou `VeroScriptSession` para um
   módulo e estado de runtime de longa duração.
2. Registre funções e tipos de host antes de carregar um módulo.
3. Execute `CheckSource`/`CheckFile` antes de `RunSource`/`RunFile` quando o host puder
   relatar erros de validação separadamente.
4. Exporte e valide o catálogo de bindings quando a superfície do host for consumida
   por uma IDE, LSP, pacote ou verificador estático.
5. Trate callbacks e execução em threads worker como pontos de entrada concorrentes do host;
   sincronize o estado de propriedade do host.

## Fronteiras de threads e saída

Variáveis globais de script e campos estáticos de classe são isolados por thread worker nativa.
Use `channel<T>` quando o script precisar de um mecanismo explícito de compartilhamento
sincronizado. Callbacks nativos, interceptadores de instância, observadores de mutação e
símbolos de host AOT podem ser executados concorrentemente quando alcançados a partir de workers. Mantenha seu
estado capturado e `UserData` vivos durante toda a execução e forneça a
sincronização necessária no lado do host.

O pacote AOT é reconstruído intencionalmente como uma única unidade de tradução. Seu
código-fonte de entrada, fragmentos de runtime, fragmentos de programa e manifesto são uma distribuição
de código-fonte, não bibliotecas vinculáveis independentemente. Isso preserva templates,
vinculação interna e ordem de inicialização global.

## Memória gerenciada

API de host: `VeroScriptSession::GetMemoryContext()` / `VeroScript::Memory`. Consulte a referência de [`std::memory`](../../../../../../../VeroScript/Resources/Docs/User/pt-BR/standard-library/memory.md) para propriedade, cotas, expiração de visualizações e concessões.

## Idioma de diagnóstico das ferramentas de código-fonte

O frontend C++ e as ferramentas C++ BindGen/Transpiler atualmente emitem sua própria ajuda, erros de argumento e diagnósticos de declaração em inglês. As CLIs do BindGen/Transpiler não aceitam `--lang`; selecionar um idioma de diagnóstico de runtime não traduz essas mensagens das ferramentas. Códigos de diagnóstico e localizações de código-fonte permanecem adequados para tratamento programático.

## Ambiente de módulo e backends

Quando um ambiente de módulo fornecido tem resolvedores de execução, Engine/Session podem herdar suas escolhas automáticas de backend. Fábricas explícitas e arquivos/diretórios ainda têm prioridade; a montagem direta de `VeroScriptVm` continua explícita. Consulte [Seleção de backend de serviço](../../../../../../../VeroScript/Resources/Docs/User/pt-BR/introduction.md#backend-selection).

<!-- docs-navigation -->

---

[Documentação do usuário](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
