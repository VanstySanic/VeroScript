# Módulo Tooling

`VeroScriptTooling` é a camada pública de análise em torno do núcleo da linguagem VeroScript. Ela é útil para integrações de editores, servidores de linguagem, verificação estática e depuradores. Ela não substitui a API de incorporação de tempo de execução.

## Superfície de consulta

A superfície pública em C++ é organizada em torno destas operações:

| Superfície | Finalidade |
| --- | --- |
| Analisador | Analisa sintática e semanticamente código-fonte ou arquivos e retorna diagnósticos estruturados. |
| Formatador | Produz uma substituição completa de código-fonte formatado. A formatação é léxica e não expande macros. |
| Conclusão e ajuda de chamada | Conclusão contextual, candidatos de sobrecarga agrupados, ajuda de assinatura, implementações geradas de métodos herdados/de interface, metadados do host, builtins suaves e entradas de pré-processador. |
| Hover e navegação | Declarações resolvidas, comentários de documentação, definições e intervalos sensíveis a namespace. |
| Estrutura e tokens semânticos | Símbolos de documento e destaque baseado em declaração, incluindo símbolos de namespace, macro, anotação e host. |
| Referências e destaques | Referências entre arquivos, informações de leitura/escrita e destaques de documento. Ramos inativos do pré-processador são excluídos. |
| Renomeação | Validação, intervalo exato de preparação e edições de texto no espaço de trabalho. Namespaces de usuário são suportados; namespaces da biblioteca padrão são somente leitura. |
| Espaço de trabalho | Sobreposições de buffers abertos, análise de múltiplos documentos, resolução de importações e busca de símbolos do espaço de trabalho. |
| Transporte LSP | `VeroScriptLspStdio::Run` fornece JSON-RPC sobre stdio, incluindo resolução de conclusão, navegação de tipos, intervalos de seleção, links de documento, deltas de tokens semânticos, formatação de intervalo, ações de código de formatação, cancelamento e invalidação do espaço de trabalho. |
| Transporte DAP | As superfícies de sessão de depuração e adaptador fornecem depuração em editores por meio de DAP. |

Itens de conclusão de método gerado definem `FCompletionItem::bOverrideMember`; `bImplementsInterfaceMember` é verdadeiro quando um método gerado satisfaz um requisito puro de interface; sobrescritas para métodos virtuais padrão são classificadas como sobrescritas herdadas. `Documentation` usa a localidade ativa de tooling. `InsertText` contém o esqueleto do método gerado, e `bInsertTextSnippet` indica seus marcadores de posição de snippet. Candidatos de sobrecarga que compartilham um nome aparecem como um único item com cada assinatura em uma linha de detalhe separada. O LSP envia candidatos gerados como edições de texto explícitas e usa texto simples de método quando o cliente não suporta snippets.

Todas as posições de código-fonte retornadas pela API de consulta em C++ são baseadas em 1. Sobreposições de documentos abertos têm prioridade sobre arquivos em disco, de modo que uma consulta de espaço de trabalho enxerga importações não salvas. `FWorkspaceOptions` carrega caminhos de importação, raízes de busca da biblioteca padrão, definições, macros predefinidas, importações implícitas, acesso em todo o projeto e metadados opcionais de vinculação do host. Tanto `FAnalyzeOptions` quanto `FWorkspaceOptions` também expõem `IncrementalCacheDirectory` (para habilitar cache incremental local em disco `VSIC v3`) e `MaxParallelCompileThreads` (`0` usa a política padrão limitada do núcleo, `1` força compilação em thread única).

`FWorkspaceSymbolsOptions.WorkspaceRoots` fornece raízes para indexação de símbolos de arquivos fechados e é deliberadamente separado de `ImportPaths`: indexar um projeto não torna cada diretório indexado um caminho de importação implícito. Os limites `MaxWorkspaceFiles` e `MaxWorkspaceFileBytes` protegem varreduras de espaços de trabalho grandes ou não confiáveis. `ShouldCancel` é verificado cooperativamente durante uma varredura longa; um resultado cancelado define `FWorkspaceSymbolsResult::bCancelled` e não deve ser publicado nem armazenado em cache como um índice novo. A coleta de símbolos do espaço de trabalho remove identidades de declaração duplicadas, de modo que a mesma declaração observada por múltiplas importações seja retornada uma única vez.

`VeroScriptWorkspace::ImplementationDocument` encontra tipos derivados, sobrescritas correspondentes de interface ou de membros virtuais e corpos de funções/métodos definidos separadamente ou gerados por anotação. A navegação de declaração continua apontando para a declaração. `SourceImplementation` possui o nome do arquivo do corpo e armazena sua posição física; um nome de arquivo vazio significa que nenhum corpo separado foi vinculado. A busca direta de implementação para funções livres e métodos não virtuais não varre o espaço de trabalho.

Hosts de incorporação nativos podem fornecer `AnnotationProcessing` nas opções de espaço de trabalho/consulta, em `FLspStdioRunOptions` e em `FDapStdioRunOptions`/`FDapLaunchArgs`. Use o mesmo registro congelado de processadores da compilação. Fábricas LSP e leitores de dependências devem ser seguros para workers concorrentes de protocolo/análise. O conteúdo e a existência de dependências registradas são verificados antes da reutilização do cache semântico; resultados de processadores com `Cacheable=false` são retornados normalmente, mas não são armazenados em cache.

Declarações geradas mantêm sua identidade virtual para consultas e a renomeação é rejeitada. `GeneratedOrigin` identifica a anotação física geradora; localizações padrão de definição/implementação e símbolos do espaço de trabalho no LSP usam essa origem. Membros gerados permanecem disponíveis para conclusão e ajuda de assinatura, mas são omitidos da estrutura (outline) de um documento físico. A navegação não executa novamente um processador para obter a origem.

A depuração de programa captura código gerado durante o carregamento. Códigos-fonte gerados na pilha carregam um `sourceReference`; o `source` do DAP retorna o texto imutável capturado. `TryGetGeneratedSource` fornece o mesmo texto somente leitura a hosts de depuração nativos. Um host de domínio online pode implementar o método opcional de domínio usando os documentos gerados de seu programa preparado, seguindo as regras de threading de consultas em estado pausado do domínio.

`FormatRangeDocument` formata uma seleção por linhas físicas completas e retorna o intervalo de substituição; ele não reescreve apenas um token parcial ou fragmento de linha. A sobrecarga que aceita `FWorkspaceSymbolsOptions` aplica os mesmos limites de espaço de trabalho e sonda de cancelamento à busca de implementação; quando cancelada, `FNavigationResult::bCancelled` é definido e nenhuma definição parcial deve ser publicada. `FormatDocument` e `FormatRangeDocument` têm sobrecargas que aceitam uma largura de indentação e uma preferência de espaços ou tabulações. Uma largura zero mantém o padrão do espaço de trabalho de quatro espaços; `bInsertSpaces=false` emite uma tabulação por nível. O formatador sem estado aceita a mesma opção de estilo. O ponto de entrada sem estado `VeroScriptFormat::FormatRangeSource` fornece o mesmo contrato de intervalo por linhas físicas completas sem um espaço de trabalho aberto.

O formatador usa chaves no estilo Allman para corpos de bloco. `else`, `else if`, `catch`, `finally` e o `while` final de `do…while` começam em novas linhas alinhadas com a chave de fechamento anterior. Inicializadores de expressão mantêm sua sintaxe; conteúdos literais e diretivas de pré-processador são preservados sem expansão.

A formatação de intervalo não retorna edições quando um limite cai dentro de um comentário de bloco, string bruta ou diretiva de pré-processador multilinha. Selecione a diretiva completa ou o código comum seguinte para continuar formatando; texto de macro e continuações de linha permanecem inalterados.

O tooling resolve identificadores a partir do programa analisado e do catálogo do host; ele não infere tipos semânticos a partir da capitalização. A árvore reservada `std` e namespaces de usuário são símbolos de namespace de primeira classe. Isso mantém conclusão, hover, navegação, referências, renomeação, estrutura e tokens semânticos consistentes enquanto uma expressão qualificada está sendo editada.

Itens de conclusão podem usar a gramática de snippets do LSP. Itens chamáveis podem inserir marcadores de posição de parâmetros, e itens de tipo genérico podem inserir marcadores de posição de argumentos de tipo. O adaptador LSP envia texto de inserção formatado como snippet somente quando o cliente anuncia `textDocument.completion.completionItem.snippetSupport`; caso contrário, envia texto simples. O resultado também carrega prioridades estáveis de ordenação e um intervalo de substituição para que um editor possa aplicar o item sem duplicar separadores de escopo ou genéricos já digitados.

Itens de segmento de namespace diferem de itens de membro: em pontos de expressão/instrução, eles anexam `::` a `InsertText` quando nenhum separador segue o intervalo de substituição. Se `::` já vier em seguida, ou se a conclusão tiver como alvo `using namespace`, apenas a folha é inserida.

Para um membro de um namespace qualificado, `FCompletionItem::Label` e `InsertText` mantêm o nome folha e qualquer snippet existente, enquanto `LabelDescription` carrega o namespace qualificado separadamente. No LSP, isso é o `labelDetails.description` padrão; texto de snippet é enviado somente a clientes que anunciam `textDocument.completion.completionItem.snippetSupport`, usando texto simples nos demais casos. O servidor pode adicionalmente enviar `$valencePresentation` para o rótulo/declaração renderizado pelo Valence e intervalos semânticos UTF-16; outros clientes LSP podem ignorar essa extensão. Esses campos de apresentação nunca alteram a filtragem, a ordenação ou o texto inserido.

A conclusão classifica a qualidade de correspondência textual antes da prioridade contextual: correspondências exatas, exatas sem distinção de maiúsculas/minúsculas, de prefixo, de limite de palavra ou camel-case, contidas e, por fim, subsequência. `FCompletionItem::MatchQuality` é a chave primária e `SortPriority` desempata, portanto as integrações devem preservar a ordem dos resultados; o `sortText` do LSP carrega a mesma ordenação completa. O LSP marca o primeiro item como `preselect` somente quando seu nível exato/exato sem distinção de maiúsculas/minúsculas/prefixo é estritamente melhor que todos os demais itens retornados. Palavras de tipos primitivos e de contêiner são tipos integrados: grafias primitivas permanecem entradas `keyword` em conclusão, hover e tokens semânticos, enquanto grafias de contêiner são entradas `type`/alias de tipo. Ambas não têm definição no código-fonte e a renomeação é recusada. Seu texto descritivo de hover segue a localidade ativa de tooling; identificadores de tipo e campos de protocolo permanecem inalterados.

O adaptador LSP também expõe resolução de item de conclusão, navegação de definição de tipo e implementação, intervalos de seleção de token/linha/documento, links de documento para importação e inclusão, tokens semânticos completos e de delta mínimo, formatação de documento inteiro, de intervalo expandido por linha e ao digitar, além de ações de código `source.formatDocument`, remoção segura de importações duplicadas `source.organizeImports` e métodos gerados `refactor.rewrite`. Ele aceita cancelamento e notificações de invalidação de pastas do espaço de trabalho ou arquivos monitorados; a indexação de símbolos de arquivos fechados no espaço de trabalho fica em cache entre essas alterações. `VeroScriptLspStdio::Run` aceita `FLspStdioRunOptions`, incluindo `DefaultWorkspaceRoots` para indexação de arquivos fechados quando o cliente não fornece `workspaceFolders` nem `rootUri`; raízes fornecidas pelo cliente substituem esse padrão.

O analisador e todas as consultas aceitam definições de pré-processador e sobreposições de código-fonte. Catálogos de vinculação adicionam funções, tipos, membros, anotações, templates genéricos e documentação do host ao mesmo modelo de consulta. Um catálogo é apenas metadados; o host ainda precisa registrar o comportamento de tempo de execução correspondente.

Para o ciclo de vida em nível de protocolo, capacidades, configurações, cancelamento e métodos LSP exatos, consulte [Language Server Protocol](lsp.md). Para o transporte separado do depurador, consulte [Depuração](debugging.md).

## Debug Adapter Protocol

O processo `veroscript-dap` suporta DAP sobre entrada/saída padrão ou TCP. A forma de linha de comando é:

```powershell
veroscript --debug hello.vs
veroscript --debug --dap-port=4711 hello.vs
```

`--dap-port` exige `--debug` e uma porta de 1 a 65535. O TCP vincula-se a `127.0.0.1` por padrão; `--dap-bind=<address>` altera o endereço de vinculação e exige modo TCP. O `launch` ou `attach` do DAP fornece o programa e os argumentos. A depuração usa a VM, portanto seu desempenho não representa a execução mista ou JIT.

O adaptador implementa pontos de interrupção por linha de código-fonte por meio de `setBreakpoints`. Pontos de interrupção de exceção e pontos de interrupção de função não são implementados. Uma requisição `setExceptionBreakpoints` vazia tem sucesso apenas como operação de limpeza para o handshake padrão de lançamento do cliente; filtros de exceção não vazios e todas as requisições `setFunctionBreakpoints` retornam uma resposta DAP com falha. Um cliente não deve exibir essas classes de pontos de interrupção como habilitadas.

Um ponto de interrupção de código-fonte definido antes de `launch` ou `attach` fica pendente e não verificado. Após o carregamento do código, o adaptador envia o evento padrão `breakpoint` com `reason: "changed"` e o mesmo ID DAP. Ele verifica apenas uma linha que pertence a exatamente um código-fonte compilado, permanece ativa após o pré-processamento e tem uma localização executável; nunca recorre à correspondência por nome base. Os clientes devem usar a linha física retornada, que pode avançar dentro de uma função para a próxima linha executável. Consulte [Depuração](debugging.md) para as regras completas de vinculação.

Para integrações em processo, `VeroScriptDapAdapter` segue o ciclo de vida `Initialize` → `Launch` ou `Attach` → `SetBreakpoints` → `ConfigurationDone`. A chamada em processo `ConfigurationDone` executa de forma síncrona; hosts de rede devem chamá-la em um worker de execução para que a thread de protocolo possa continuar processando `pause`, `terminate` e requisições em estado pausado. `Attach` carrega um programa com o mesmo carregador que `Launch`; ele não se anexa a uma VM que já esteja em execução. `Pause` e `Terminate` são controles cooperativos seguros para threads, e `IsStopped()`/`IsRunning()` expõem o estado atual de execução.

`VeroScriptDapStdio::Run` aceita `FDapStdioRunOptions` para padrões como `DefaultProgram`, `DefaultScriptArgs`, `DefaultStdlibSearchPaths`, `DefaultEnvironment`, `DefaultWorkingDirectory` e `DefaultInput`. Um host de incorporação pode definir `LiveBindings` para usar suas funções de host registradas; o catálogo não pertencente deve permanecer válido durante toda a execução DAP. Sem vinculações ativas, `bindingCatalogPaths` fornece metadados/vinculações stub para análise e lançamento.

`VeroScriptDapTcp::Run` aceita `FDapTcpRunOptions`. `MaxSessions=0` continua aceitando clientes até o host parar, `Port=0` seleciona uma porta efêmera e a relata por meio de `OnListening`, e `BindAddress` normalmente deve ser `127.0.0.1`. `bAnnounceListen=false` desabilita a mensagem padrão de prontidão no fluxo de erro. O host stdio retorna `0` para uma sessão limpa, `1` para falha de protocolo ou E/S e `2` quando o cliente solicita o encerramento do host.

### Sessões de depuração agnósticas a protocolo

`VeroScriptDebugSession` é a camada reutilizável em C++ abaixo do adaptador DAP. Use-a quando um host ou um adaptador personalizado precisar de carregamento, pontos de interrupção, callbacks síncronos de parada, inspeção e resultados de execução sem implementar o protocolo DAP na rede. `LoadSource` e `LoadFile` aceitam os mesmos caminhos de importação, definições, macros predefinidas, sobreposições de código-fonte, catálogo de vinculação opcional, caminhos de importação implícita, políticas de importação e raízes da biblioteca padrão usados pela camada de espaço de trabalho.

`BindBreakpoint` é o caminho rigoroso de ponto de interrupção de código-fonte para um adaptador. Ele resolve uma linha física baseada em 1 contra exatamente um código-fonte compilado e retorna `FBreakpointBinding`: um `Id` diferente de zero e a `Line` física real quando vinculado, ou uma `Message` localizada quando não pode vincular. Uma linha dentro de uma função pode avançar para a próxima linha executável; os chamadores devem usar a linha retornada em vez de presumir a solicitada.

Configure argumentos por execução, ambiente, diretório de trabalho, entrada, profundidade máxima de chamada, o backend solicitado ou a política de JIT antes de `Run`. O `FDebugRunResult` retornado contém `bSuccess`, `Diagnostics` estruturados, `Output` e `ErrorOutput` separados e `ExitCode`. O depurador ainda força o backend efetivo para `Vm`; o backend solicitado e a política de JIT são mantidos como configuração, e as estatísticas de JIT registram principalmente a invalidação resultante.

`SetStopHandler` executa de forma síncrona enquanto a execução está pausada. O manipulador pode usar `GetStackTrace`, `GetLocals`, `GetChildren`, `Evaluate`, `SetLocal` e `SetChild`, e então selecionar `Continue`, `StepIn`, `StepOver` ou `StepOut` com `SetRunMode`. `RequestPause()` e `RequestCancel()` são controles cooperativos seguros para threads para um host assíncrono. A configuração comum da sessão e as chamadas de `Run` devem permanecer na thread controladora; mantenha a sessão viva até que uma operação solicitada retorne.

## Limite de biblioteca pública e localização

Use os cabeçalhos públicos de tooling distribuídos com o SDK. Arquivos exclusivos de implementação não fazem parte da superfície de integração suportada. O módulo de tooling usa os mesmos catálogos de localização que a CLI e o tempo de execução. Códigos de diagnóstico e argumentos de mensagem permanecem estáveis entre idiomas de exibição; selecionar um idioma altera a apresentação, não a semântica do script. Consulte [Localização de diagnósticos](../../../../../VeroScript/Resources/Docs/User/pt-BR/localization.md).

## Cobertura atual de editor sensível à sintaxe

Conclusão, estrutura, hover, ajuda de assinatura e tokens semânticos reconhecem grupos de declaração do mesmo tipo, `do`/`while`, cláusulas `for` clássicas com listas de expressões e literais `char` de 8 bits com sinal. Um inicializador é resolvido antes de sua própria declaração ser introduzida; um nome que faz sombreamento ou uma variável local de lambda aninhada não vaza para um inicializador de declaração posterior nem para uma expressão de passo de `for`. Uma string bruta multilinha recebe um token semântico de string por linha física, e texto que se assemelha a um marcador de comentário dentro desse literal nunca é classificado como comentário.

## Observadores de análise do espaço de trabalho

`VeroScriptWorkspace::AnalyzeAll(OnDocument)` chama seu observador de forma síncrona uma vez por documento com um caminho e resultado de análise emprestados. Copie os dados que precisarem sobreviver ao callback. O observador não deve abrir, fechar nem mutar documentos nesse espaço de trabalho enquanto a análise estiver iterando.

## Seleção de VM para análise e depuração incorporadas

Hosts diretos de Tooling selecionam um interpretador explicitamente. Use `VeroScriptDebugSession::SetVmBackendFactory`/`SetVmBackendPath` antes da execução, ou forneça `VmBackendFactory`/`VmBackendPath` em `FDebugLoadOptions` ou `FDapStdioRunOptions`. Uma fábrica e um caminho são exclusivos. A seleção congela quando a execução é confirmada; limpar/recarregar mantém o domínio e não permite substituição. Uma seleção com falha preserva o backend anterior. Um iniciador Runtime correspondente fornece seu backend de produto; vincular apenas o Tooling não o faz.

Consultas que executam extensões de compilação em script usam as opções `ScriptCompileExtensions`, incluindo `VmBackendFactory` ou `VmBackendPath`, nas opções de análise/espaço de trabalho. Carregamentos de depuração herdam seu interpretador selecionado, a menos que um backend explícito de extensão de compilação tenha sido fornecido. Análise sintática e análise comum sem executar tais extensões não precisam de VM. Mantenha o backend selecionado e seus recursos proprietários vivos durante toda a operação do host.

<!-- docs-navigation -->

---

[Documentação de usuário](index.md) · [VeroScript](../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
