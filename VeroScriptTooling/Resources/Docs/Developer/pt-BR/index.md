# Documentação técnica de VeroScript Tooling

`VeroScriptTooling` é a camada pública de análise, serviços de linguagem, espaço de trabalho e integração com o depurador compartilhada pelos hosts de CLI, IDE, LSP e DAP. Estas páginas descrevem os contratos de desenvolvimento e os limites de implementação. Elas não são instruções de uso de editor ou de linha de comando.

## Pontos de entrada públicos

Os serviços públicos de consulta em C++ são `VeroScriptAnalyzer`, `VeroScriptCallHelp`, `VeroScriptComplete`, `VeroScriptHover`, `VeroScriptNavigation`, `VeroScriptOutline`, `VeroScriptFindReferences`, `VeroScriptDocumentHighlight`, `VeroScriptRename`, `VeroScriptFormat` e `VeroScriptWorkspaceSymbols`.

Os pontos de entrada de estado e protocolo são `VeroScriptWorkspace`, `VeroScriptLspStdio` e `VeroScriptDebugger`. A integração de depuração é exposta por `VeroScriptDebugSession`, `VeroScriptDapAdapter`, `VeroScriptDapStdio` e `VeroScriptDapTcp`. `VeroScriptToolingTypes` e `VeroScriptDapTypes` definem as estruturas de dados compartilhadas de resultados, opções, protocolo e depurador.

Tipos públicos importantes de resultado e opção incluem `FTextPosition`, `FTextRange`, `FDiagnostic`, `FTextEdit`, `FDocumentOverlay`, `FWorkspaceOptions`, `FAnalyzeOptions`, `FCompletionResult`, `FHoverResult`, `FReferencesResult`, `FRenameResult` e `FWorkspaceSymbolsResult`. Os campos exatos e valores padrão são definidos nos cabeçalhos públicos; esta documentação explica os contratos entre serviços em torno deles.

## Camadas

O núcleo da linguagem é responsável pela análise sintática, análise semântica, carregamento de módulos, diagnósticos, metadados de tempo de execução e semântica do depurador. `VeroScriptTooling` consome esses contratos públicos e não deve inspecionar estado privado do compilador ou da VM por meio da camada de incorporação em C++.

`VeroScriptWorkspace` é responsável pelas sobreposições de documentos, contexto de projeto e módulo, resolução de código-fonte e importações, contexto do pré-processador, catálogos de vinculação e estado entre arquivos. Os serviços de recursos consultam um estado explícito de código-fonte, arquivo ou espaço de trabalho. Eles não acessam estado global da IDE nem gravam arquivos do usuário.

Os adaptadores LSP e DAP serializam resultados estruturados de tooling. Eles são responsáveis pelo enquadramento, correlação de requisições, anúncio de capacidades, cancelamento, erros de protocolo e ordenação de eventos; eles não devem reimplementar análise sintática, resolução, formatação, avaliação de bytecode, semântica de pontos de interrupção nem tempo de vida de objetos do depurador.

## Coordenadas de código-fonte e edições

A API de consulta em C++ usa os tipos públicos de posição e intervalo de texto. As posições de consulta são coordenadas de código-fonte baseadas em 1. O adaptador LSP as converte de e para as posições UTF-16 baseadas em 0 do protocolo. Os hosts não devem realizar uma segunda conversão independente de coordenadas.

Os resultados e edições estão vinculados à identidade do documento e ao estado do código-fonte usados para produzi-los. Um host aplica valores `FTextEdit` somente após verificar que o documento ainda está na mesma versão ou sobreposição. A camada de tooling nunca aplica edições por conta própria.

## Localização e diagnósticos

Diagnósticos são registros estruturados com identificadores estáveis, localizações de código-fonte, severidade e argumentos de substituição. O sistema de catálogo compartilhado localiza a mensagem de exibição e recorre ao inglês quando uma localidade ou mensagem não está disponível. Identificadores de diagnóstico, argumentos, métodos de protocolo, campos JSON, tags de idioma, caminhos, valores URI, nomes de símbolos e fragmentos de código-fonte são dados técnicos e não devem ser traduzidos.

O valor `initialize.locale` do LSP é uma preferência BCP 47. O processo preserva o catálogo selecionado pelo ambiente quando essa preferência não é suportada. Descrições do namespace padrão sensíveis à localidade seguem a mesma regra de fallback. Identificadores de catálogo de vinculação, tipos, membros, assinaturas e chaves de documentação permanecem identificadores exatos; catálogos de vinculação não são recursos traduzidos.

## Páginas detalhadas

- [Arquitetura e protocolos de tooling](architecture-and-protocols.md)
- [Espaço de trabalho, LSP e DAP](workspace-and-debug.md)
- [Regras de testes e extensão de tooling](testing-and-extension.md)

## Sessão de depuração e superfície DAP

`VeroScriptDebugSession` é a superfície síncrona do depurador neutra em relação a protocolo. `LoadSource` e `LoadFile` aceitam `FDebugLoadOptions`, incluindo caminhos de importação, definições, sobreposições de código-fonte, um `IHostBindingCatalog` opcional, importações implícitas e as políticas de importação circular e de acesso em todo o projeto. Pontos de interrupção são identificados por rótulo de arquivo e linha baseada em 1, com uma condição opcional.

A sessão expõe modos de execução, backend de execução solicitado, profundidade máxima de chamada, política de JIT e o último snapshot `FJitStats`. Enquanto pausados, os hosts podem inspecionar valores `FDebugStackFrame` e `FDebugVariable`, avaliar expressões e gravar variáveis locais ou filhos. `FDebugRunResult` mantém a saída estilo stdout e a saída de erro separadas dos diagnósticos estruturados; o sucesso e o código de saída do script são independentes.

`VeroScriptDapAdapter` é um adaptador em processo com formato DAP. Ele não é responsável por codificação JSON, enquadramento de mensagens ou transporte. O ciclo de vida é `Initialize` -> `Launch` ou `Attach` -> `SetBreakpoints` -> `ConfigurationDone`. Este último é executado de forma síncrona e emite a sequência de eventos stopped, output, exited e terminated por meio do manipulador de eventos. Chamadas de continuação, passo a passo, pilha, escopo, variável, avaliação e definição de variável são válidas a partir de um callback de evento stopped. `Attach` usa a mesma semântica de carregamento que `Launch`; ele não faz anexação a uma VM em meio à execução, e um depurador anexado força o backend efetivo para `Vm`.

Vinculações ativas em processo são fornecidas por `FDapLaunchArgs::Bindings`. Um processo fora do host usa dados de catálogo em vez de emprestar esse ponteiro. Capacidades e nomes de eventos DAP são copiados exatamente de `FDapCapabilities` e `EDapEventKind`; eles não são localizados.

## Fonte da verdade

Quando o comportamento mudar, atualize em conjunto o cabeçalho público relevante em `Public/`, a implementação correspondente em `Private/`, os testes focados de recursos/LSP/DAP e estas páginas técnicas. Revise formatos de resultado, coordenadas de código-fonte, versões de documento, invalidação do espaço de trabalho, capacidades de protocolo, diagnósticos, localização, cancelamento e integração do depurador em toda alteração de contrato público.

<!-- docs-navigation -->

---

[Documentação de desenvolvedor](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/pt-BR/index.md)

Idioma: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
