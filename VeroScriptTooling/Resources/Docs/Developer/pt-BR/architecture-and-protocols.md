# Arquitetura e protocolos de tooling

`VeroScriptTooling` é a camada de serviços de linguagem compartilhada pela linha de comando, LSP, DAP e outros hosts. Ela consome os contratos públicos do núcleo da linguagem e mantém as consultas semânticas separadas do transporte de protocolo.

LSP e DAP compartilham o valor, o analisador e o serializador JSON privados em `Private/Internal/VeroScriptToolingJson.h` e `.cpp`. O escape de strings usa `Shared/Private/VeroScriptJsonString.h`. Enquadramento, correlação de requisições, agendamento, cancelamento e campos específicos de protocolo permanecem em seus adaptadores. Preserve a ordenação determinística de objetos, a conversão numérica, o limite de profundidade existente e o texto de erro ao alterar a implementação compartilhada.

## Fluxo de dados em camadas

A direção de dependência pretendida é:

1. O núcleo da linguagem é responsável pela análise sintática, análise semântica, carregamento de módulos, metadados de tempo de execução, diagnósticos e semântica do depurador.
2. `VeroScriptWorkspace` fornece contexto de projeto, sobreposições de documentos, resolução de código-fonte e importações, contexto do pré-processador, catálogos de vinculação e estado entre arquivos.
3. Os serviços públicos de recursos consultam um estado de código-fonte ou espaço de trabalho e retornam tipos de resultado de tooling estáveis.
4. Os adaptadores LSP e DAP serializam esses resultados e são responsáveis pelas questões de transporte.

Os serviços de recursos não leem estado do editor nem gravam arquivos de código-fonte. Os adaptadores não reconstroem resultados semânticos a partir do texto do protocolo quando um serviço público já fornece o resultado.

## Famílias públicas de recursos

`VeroScriptAnalyzer` fornece diagnósticos sensíveis ao espaço de trabalho. Os diagnósticos retêm identificadores estáveis, severidade, intervalos de código-fonte e argumentos de substituição. Uma análise pode relatar problemas em arquivos importados; o adaptador LSP os agrupa por rótulo de arquivo e publica cada URI separadamente, incluindo uma lista vazia quando diagnósticos antigos precisam ser limpos.

`VeroScriptOutline`, `VeroScriptNavigation`, `VeroScriptHover`, `VeroScriptCallHelp`, `VeroScriptComplete`, `VeroScriptFindReferences`, `VeroScriptDocumentHighlight`, `VeroScriptRename`, `VeroScriptFormat` e `VeroScriptWorkspaceSymbols` expõem estrutura tolerante a falhas de análise sintática, consulta semântica, conclusão, chamadas, referências, edições, formatação e buscas no espaço de trabalho.

A camada de recursos trata segmentos de namespace confirmados como namespaces, incluindo namespaces de usuário aninhados e a árvore padrão `std::`. Catálogos de vinculação do host e builtins suaves podem participar de consulta, conclusão, hover e símbolos do espaço de trabalho. Símbolos exclusivos do host usam a localização virtual designada de vinculações do host quando um resultado de protocolo exige uma URI.

A conclusão agrupa sobrecargas chamáveis com o mesmo nome visível em um único item e lista cada assinatura voltada ao código-fonte em uma linha de detalhe separada. Em contexto de chamada, o item agrupado usa uma parada de argumento vazia em vez de adivinhar parâmetros de uma sobrecarga. Uma entrada chamável não sobrecarregada ou genérica pode incluir texto de inserção em snippet quando o cliente anuncia `textDocument.completion.completionItem.snippetSupport`; caso contrário, o adaptador LSP envia inserções em texto simples. Em contexto de chamada, a conclusão chamável omite seu snippet quando um `(` de abertura já segue o alvo da conclusão, inclusive através de espaços em branco ou comentários, para evitar duplicar a sintaxe de chamada. A renomeação valida o alvo antes de produzir edições e resolve novamente cada referência antes de alterá-la. Namespaces da biblioteca padrão não podem ser renomeados. A coleta de referências deduplica posições de tokens com um conjunto local à requisição e resolve cada grafia de caminho existente uma vez por varredura. As passagens de referência e renomeação usam `Internal/VeroScriptSourceQuerySession` para reter o programa exatamente analisado do arquivo atual para suas consultas pontuais. Esse estado é local à requisição, verifica dependências em disco e não reutiliza programas recuperados ou orientados por processadores. Variáveis locais de bloco/chamáveis resolvidas cujas declarações pertencem ao código-fonte atual não exigem a varredura de outros módulos abertos com a mesma grafia. A formatação retorna edições de texto; a camada de tooling nunca as aplica.

`FCompletionItem::MatchQuality` é a chave primária de ordenação textual; `SortPriority` apenas desempata correspondências de igual qualidade. Os adaptadores de protocolo preservam essa ordem por meio do `sortText` do LSP e definem `preselect` apenas para uma correspondência exata, exata sem distinção de maiúsculas/minúsculas ou de prefixo inequivocamente melhor. Palavras primitivas são entradas integradas `Keyword`, enquanto palavras de contêiner são entradas `TypeAlias`/`type`. Ambas exibem detalhes localizados, mantêm identificadores de tipo estáveis, não têm definição no código-fonte e recusam renomeação.

A conclusão qualificada de namespace mantém a folha no `label` padrão do LSP e no texto de inserção (`insertText` e, quando existe um intervalo de substituição, `textEdit.newText`), incluindo um snippet chamável ou de tipo genérico disponível quando o cliente anuncia `textDocument.completion.completionItem.snippetSupport`; caso contrário, envia o nome folha em texto simples. Ela envia o contêiner em `labelDetails.description`. Para o Valence, o campo opcional `$valencePresentation` carrega texto final de rótulo/declaração e intervalos semânticos UTF-16; outros clientes LSP podem ignorá-lo. Os metadados de apresentação nunca alteram a filtragem, a ordenação ou a inserção.

A conclusão de segmento de namespace é distinta da conclusão de membro de namespace. Em pontos de expressão ou instrução, um item de namespace mantém sua folha em `label` e `filterText` e anexa `::` à inserção somente quando nenhum separador já segue o intervalo de substituição. Um destino `using namespace` insere apenas a folha. Quando o cliente suporta snippets, funções variádicas de formatação do host como `print` usam uma parada de argumento vazia (`print(${0})`) em contextos de chamada, em vez de marcadores de posição inferidos a partir do detalhe combinado das sobrecargas.

Para tokens semânticos, o adaptador LSP combina intervalos resolvidos com uma linha de base do analisador léxico para palavras de linguagem/tipo, diretivas, macros e literais/comentários. A linha de base permanece disponível para entrada incompleta e sobreposições são eliminadas antes da codificação do fluxo LSP.

Listas de inicializadores de construtor participam do suporte à edição: a conclusão oferece bases diretas não utilizadas e campos diretos legalmente inicializáveis, enquanto a ajuda de assinatura resolve um alvo de campo por meio de seu tipo declarado e mostra as sobrecargas de construtor desse tipo. Entradas posteriores incompletas são recuperadas sem tratar o inicializador como uma instrução comum.

## Contrato do protocolo LSP

`VeroScriptLspStdio` é responsável pelo enquadramento `Content-Length`, correlação JSON-RPC, despacho de requisições, cancelamento, publicação de diagnósticos e estado de ciclo de vida. Atualizações de configuração exclusivas do protocolo (orçamentos, rastreamento e limites de resultado) mantêm os snapshots semânticos. Configurações de análise os invalidam; limites de descoberta do espaço de trabalho invalidam o índice de símbolos sem invalidar programas já analisados. As requisições de recursos anunciadas são:

- `textDocument/completion`
- `completionItem/resolve`
- `textDocument/hover`
- `textDocument/definition`
- `textDocument/declaration` (a localização de declaração no VeroScript)
- `textDocument/typeDefinition`
- `textDocument/implementation`
- `textDocument/prepareTypeHierarchy`, `typeHierarchy/supertypes` e `typeHierarchy/subtypes`
- `textDocument/documentSymbol`
- `textDocument/selectionRange`
- `textDocument/documentLink`
- `textDocument/foldingRange`
- `textDocument/semanticTokens/full`
- `textDocument/semanticTokens/full/delta`
- `textDocument/signatureHelp`
- `textDocument/references`
- `textDocument/documentHighlight`
- `textDocument/prepareRename`
- `textDocument/rename`
- `textDocument/formatting`
- `textDocument/rangeFormatting` (a seleção é expandida para linhas físicas completas)
- `textDocument/onTypeFormatting`
- `textDocument/codeAction` (`source.formatDocument`, `source.organizeImports` e `refactor.rewrite`)
- `workspace/symbol` e `workspaceSymbol/resolve`

As notificações de ciclo de vida e sincronização são `initialize`, `initialized`, `textDocument/didOpen`, `textDocument/didChange`, `textDocument/didSave`, `textDocument/didClose`, `shutdown` e `exit`. `workspace/didChangeConfiguration` atualiza as configurações do espaço de trabalho. O servidor também aceita notificações de pastas do espaço de trabalho e de arquivos monitorados, além de `$/cancelRequest`, que retorna `-32800` para uma requisição cancelada.

Os caracteres gatilho de conclusão são `.`, `:` e `@`; os caracteres gatilho de ajuda de assinatura são `(` e `,`; a preparação de renomeação é anunciada. A resolução de conclusão preserva a documentação fornecida e promove o detalhe de um item para Markdown apenas quando nenhuma documentação está presente. Os intervalos de seleção aninham-se de token para linha até documento, os links de documento resolvem importações e inclusões entre aspas, e o delta de tokens semânticos retorna dados completos ou uma edição de substituição baseada no identificador de resultado anterior. `source.formatDocument` é a ação de formatação; o servidor também oferece `source.organizeImports` quando pode remover com segurança importações duplicadas exatas. Em uma posição de cursor em branco dentro de um corpo de classe ou struct, `refactor.rewrite` oferece implementações geradas para membros virtuais herdados acessíveis e métodos de interface elegíveis, incluindo requisitos puros e padrões virtuais sobrescrevíveis. A formatação de intervalo suporta seleções parciais, expande-as para linhas físicas completas e retorna o intervalo de substituição real.

As posições LSP são baseadas em 0 e usam deslocamentos de caracteres UTF-16. Os tipos de tooling em C++ usam posições de código-fonte baseadas em 1 e colunas em bytes; o adaptador executa a única conversão entre esses contratos. Alterações incrementais são aceitas, e uma versão de documento que não seja mais recente que a versão rastreada é ignorada.

## Configuração e localização

O servidor lê as configurações `veroscript` a partir de `initializationOptions` e de `workspace/didChangeConfiguration.settings`. As configurações incluem caminhos de importação e de importação implícita, `stdlibPath`, definições, macros predefinidas, políticas de importação circular e de acesso em todo o projeto, e `bindingCatalogPaths` ordenados.

Os catálogos de vinculação são mesclados em ordem; definições duplicadas são rejeitadas. Um catálogo alterado é recarregado na próxima requisição que não seja de ciclo de vida e os documentos abertos são reanalisados. Um catálogo descreve símbolos e documentação do host; ele não registra callbacks de tempo de execução.

`initialize.locale` é uma preferência BCP 47. O processo mantém seu catálogo selecionado pelo ambiente quando a preferência não é suportada, e arquivos ou chaves traduzidos ausentes recorrem a `en-US`. Identificadores de diagnóstico, argumentos de mensagem, identificadores de vinculação, nomes de tipos e membros, campos de protocolo, URIs, caminhos e texto de código-fonte não são traduzidos.

## Invariantes

As implementações devem preservar:

- o contrato público de posição e intervalo no código-fonte;
- a identidade do documento e a versão aceita anexadas a um resultado;
- cancelamento, correlação de requisições e ordenação na transmissão;
- identificadores estáveis de diagnóstico e argumentos de substituição;
- a distinção entre um resultado de recurso vazio e uma falha de protocolo; e
- a regra de que o tooling produz edições, mas não as aplica.

Para a lista de métodos voltada ao usuário, exemplos de configuração e comportamento no editor, consulte a [referência do Servidor de Linguagem VeroScript](../../User/pt-BR/lsp.md).

## Limite de depuração e DAP

A camada de depuração tem dois contratos. `VeroScriptDebugSession` é responsável por compilação, pontos de interrupção, passo a passo, inspeção da VM, avaliação de expressões, escritas em variáveis, captura de saída e seleção de JIT/backend. `VeroScriptDapAdapter` apenas mapeia essas operações para dados de requisição e evento no formato DAP. Ele não deve adicionar JSON, enquadramento stdio, enquadramento TCP nem um segundo mecanismo de pontos de interrupção ou avaliação.

`VeroScriptDebugSession::BindBreakpoint` é responsável pela resolução de linha física/mapa do pré-processador e registra apenas rótulos exatos de código-fonte compilado. Ele retorna um resultado não registrado com texto de exibição localizado para uma requisição inválida ou uma requisição não executável sem localização elegível. O adaptador preserva o ID DAP externo, relata a linha efetivamente vinculada e publica um evento `Breakpoint`/transmissão `breakpoint` `changed` depois que um ponto de interrupção pré-lançamento é revinculado.

`FDapLaunchArgs` carrega código-fonte ou um caminho, sobreposições para depuração multiarquivo, informações de vinculação, políticas de importação, parada na entrada, profundidade de chamada e o backend solicitado. Também carrega argumentos de script, raízes da biblioteca padrão, substituições de ambiente locais ao lançamento, diretório de trabalho e stdin inicial. O adaptador resolve o backend efetivo antes do carregamento; a anexação do depurador usa `Vm` mesmo quando a requisição selecionou `Mixed` ou `Jit`. `Initialize` relata a string de versão do mecanismo, a plataforma do host e a capacidade JIT, mas esses valores são campos independentes e não são reconstruídos como uma versão de produto.

O ciclo de vida do adaptador é síncrono: `ConfigurationDone` é responsável pela execução até retornar, e um evento stopped é o único ponto válido para operações de continuação, passo, pilha, escopo, variável e avaliação. `Disconnect` retoma uma execução ativa e limpa a sessão depois que a execução retorna. Um transporte de rede deve emitir `initialized` após a resposta de inicialização, não a partir de `VeroScriptDapAdapter::Initialize()` em si.

### Contrato de transporte DAP

O status `bReadOnly` do depurador do núcleo passa por `FDebugVariable` e `FDapVariable` para `presentationHint.attributes = ["readOnly"]` em variáveis DAP. Cargas úteis de variantes imutáveis aninhadas retêm esse status, incluindo resultados de watch. O depurador do núcleo continua responsável por rejeitar edições em valores imutáveis.

`VeroScriptDapStdio::Run` lê e grava JSON padrão DAP enquadrado com Content-Length sobre fluxos fornecidos pelo chamador. `FDapStdioRunOptions` fornece vinculações padrão, caminhos de catálogo, argumentos de script, caminhos da biblioteca padrão, ambiente, diretório de trabalho e entrada inicial. Vinculações ativas têm precedência sobre caminhos de catálogo; stubs de catálogo são suficientes para compilação e análise, mas chamadas nativas exigem um registro de vinculação ativo. Vinculações ativas são emprestadas e devem sobreviver a `Run`.

O adaptador stdio aceita `program` ou `source` inline, um `fileLabel` opcional, `workspace`, `cwd` ou `workingDirectory`, `stopOnEntry`, `args`, `input`, `env` ou `environment`, `stdlibSearchPaths` ou `stdlibPath`, caminhos de importação, definições, caminhos de catálogo de vinculação, políticas de importação circular e de acesso ao projeto, `backend` e `maxCallDepth`. Os argumentos do script são passados para `main(string[] args)` sem adicionar o caminho do script. A entrada do protocolo DAP não é exposta como stdin do script; `input` é o conteúdo inicial do fluxo. Substituições de ambiente são aplicadas apenas para a execução e restauradas depois. Valores de requisição são resolvidos em relação ao espaço de trabalho quando aplicável.

O adaptador valida a entrada de protocolo e coleções limitadas antes da execução: até 4096 argumentos de script, 2048 caminhos de importação, importação implícita ou biblioteca padrão e 1024 entradas de ambiente. JSON inválido, nomes de backend ou valores de profundidade de chamada tornam-se diagnósticos de protocolo localizados. `Initialize` retorna o nome do adaptador, versão simbólica, plataforma, capacidade JIT e sinalizadores de capacidade; esses campos voltados à máquina e nomes de métodos de protocolo não são localizados.

`VeroScriptDapTcp::Run` reutiliza o mesmo enquadramento DAP sobre IPv4 e atende clientes sequencialmente. `FDapTcpRunOptions::BindAddress` assume `127.0.0.1` por padrão; um endereço vazio ou `0.0.0.0` escuta em todas as interfaces, portanto loopback é o padrão seguro recomendado. `Port == 0` solicita uma porta efêmera, que é relatada por meio de `OnListening` depois que o socket está pronto. `MaxSessions == 1` atende um cliente; `0` significa sessões ilimitadas, e valores negativos são normalizados para um. Uma desconexão de anexação sem encerramento fecha o cliente e permite a próxima sessão. Uma requisição terminate encerra o loop de escuta de forma limpa; o TCP mapeia o resultado de encerramento do host DAP para um retorno bem-sucedido do servidor, enquanto outras falhas de escuta, aceitação ou sessão permanecem diferentes de zero.

## Contrato de espaço de trabalho e requisições LSP

`VeroScriptLspStdio::Run` é um servidor JSON-RPC enquadrado com `Content-Length`. O servidor atual mantém a análise de documentos em um worker para que mensagens de cancelamento possam ser observadas enquanto uma requisição está em execução. Ele é um serviço LSP sobre o espaço de trabalho de Tooling, não um segundo compilador ou um modelo de código-fonte separado.

### Inicialização e raízes do espaço de trabalho

O cliente pode selecionar um catálogo BCP 47 com `initialize.locale`. Uma tag não suportada mantém inalterado o catálogo selecionado pelo processo ou pelo host. `initializeOptions` pode conter um objeto `veroscript` com as configurações listadas abaixo.

A descoberta do espaço de trabalho tem uma ordem de precedência deliberada:

- `workspaceFolders`, quando presente como um array, controla as raízes mesmo quando vazio; URIs de pastas utilizáveis tornam-se as raízes de indexação de arquivos fechados, e um array vazio significa nenhuma raiz.
- `rootUri` é o fallback somente quando `workspaceFolders` não é fornecido como um array.
- `FLspStdioRunOptions::DefaultWorkspaceRoots` são usadas somente quando a inicialização não fornece nem `workspaceFolders` nem `rootUri`.

As raízes do espaço de trabalho são raízes de indexação, não caminhos de importação. Elas são varridas recursivamente apenas em busca de arquivos `.vs`; os diretórios `.git`, `.verocache`, `build`, `dist`, `Binaries` e `Intermediate` são ignorados. Documentos abertos e sobreposições explícitas de código-fonte têm precedência sobre um arquivo lido de uma raiz. `workspace/didChangeWorkspaceFolders` atualiza as raízes, e `workspace/didChangeWatchedFiles` invalida o índice de arquivos fechados e reanalisa documentos abertos.

O servidor anuncia sincronização de abertura/fechamento, alterações incrementais de texto e notificações de salvamento com o texto do documento incluído. Durante a edição, ele retém o último snapshot estruturalmente utilizável para consultas de símbolos de documentos abertos, para que um buffer temporariamente incompleto não apague desnecessariamente todos os dados de navegação. O buffer ativo permanece autoritativo para diagnósticos e requisições que exigem o código-fonte atual.

### Superfície LSP anunciada

A resposta de `initialize` anuncia a seguinte superfície de protocolo estável:

- Conclusão e `completionItem/resolve`, com caracteres gatilho `.`, `:` e `@`.
- Hover, definição, declaração, definição de tipo, implementação e operações de preparação/consulta de hierarquia de tipos.
- `documentSymbol`, `selectionRange`, `foldingRange`, `documentLink`, tokens semânticos completos e delta de tokens semânticos. Tokens semânticos por intervalo não são anunciados.
- Ajuda de assinatura, referências, destaques de documento, `prepareRename` e `rename`.
- Formatação de documento completo, formatação de intervalo e formatação ao digitar. A formatação ao digitar é disparada por `;`, `}` ou uma quebra de linha.
- `workspace/symbol` e `workspaceSymbol/resolve`.
- Ações de código de origem para `source.formatDocument`, `source.organizeImports` e `refactor.rewrite`, incluindo `codeAction/resolve`.

A consulta de implementação é intencionalmente diferente da navegação comum: ela retorna declarações concretas derivadas ou de sobrescrita e não redireciona uma requisição de implementação para a definição original. Os resultados de símbolos do espaço de trabalho podem incluir documentos abertos, arquivos fechados abaixo das raízes configuradas e símbolos suaves/do host quando as opções de catálogo relevantes estiverem habilitadas.

### Cancelamento de requisições e salvaguardas

O servidor aceita `$/cancelRequest` enquanto outra requisição está sendo processada. A coleta demorada de símbolos do espaço de trabalho também recebe uma sonda cooperativa de cancelamento. Uma requisição cancelada ou expirada retorna o erro de cancelamento LSP e não deve publicar nem armazenar em cache um índice parcial de símbolos do espaço de trabalho.

As salvaguardas padrão do servidor são:

- Prazo de 2.000 ms para requisições interativas; prazo de 5.000 ms para análise semântica.
- 512 itens de conclusão por resposta.
- 2.000 símbolos do espaço de trabalho por resposta.
- 5.000 localizações de referência por resposta.
- 10.000 arquivos indexados no espaço de trabalho.
- 2 MiB de tamanho máximo de código-fonte para um arquivo indexado no espaço de trabalho.

As configurações correspondentes de `veroscript` são `lspRequestTimeoutMs`, `lspAnalysisTimeoutMs`, `maxCompletionItems`, `maxWorkspaceSymbolResults`, `maxReferenceResults`, `maxWorkspaceFiles` e `maxWorkspaceFileBytes`. Os valores são limitados a intervalos seguros definidos pelo servidor. As opções de símbolos do espaço de trabalho podem reduzir os limites de recursos do espaço de trabalho para uma consulta C++, mas não podem contornar os limites configurados em `VeroScriptWorkspace`.

### Formatação e ações de código

`VeroScriptFormat` é léxico. `FFormatOptions` usa quatro espaços por nível de indentação por padrão; defina `bInsertSpaces=false` para emitir uma tabulação por nível. A formatação LSP respeita os campos `options.insertSpaces` e `options.tabSize` da requisição: `insertSpaces=false` emite uma tabulação por nível; caso contrário, `tabSize` define os espaços por nível, limitado a 16 e assumindo quatro quando ausente ou inválido. Definições e macros predefinidas são aceitas para chamadores que formatam e depois reanalisam, mas a formatação em si não expande macros.

A formatação de intervalo expande uma seleção para linhas físicas completas e retorna o intervalo de substituição real em `FRangeFormatResult`. Isso evita que um fragmento dentro de um token ou linha produza uma edição parcial inválida. Uma formatação que falha retorna uma edição LSP vazia em vez de substituir o documento por um resultado não confiável.

As ações de código anunciadas são deliberadamente conservadoras. Formatar documento retorna uma única edição de documento inteiro quando a formatação é bem-sucedida. Organizar importações remove apenas linhas de importação duplicadas com o mesmo texto léxico; quando delimitadores de comentário de bloco estão presentes, ela se recusa a editar porque a correspondência orientada a linha não pode distinguir com segurança código de texto comentado. `codeAction/resolve` retorna a ação já materializada sem alterar sua carga útil de edição.

### Contrato do espaço de trabalho em C++

`VeroScriptWorkspace::WorkspaceSymbols` mescla buffers abertos, sobreposições explícitas e arquivos fechados abaixo de `WorkspaceRoots`. `MaxWorkspaceFiles` e `MaxWorkspaceFileBytes` aplicam-se à descoberta de arquivos fechados; não são limites de resolução de importação. `FWorkspaceSymbolsOptions::ShouldCancel` é emprestado para uma única invocação de consulta e nunca é retido. Uma consulta cancelada define `bCancelled`; a mesma regra se aplica quando `ImplementationDocument` delega para uma consulta de símbolos do espaço de trabalho cancelada. Os chamadores devem tratar seus símbolos ou implementações como incompletos e não devem armazená-los em cache nem publicá-los.

O cache de símbolos do espaço de trabalho é usado apenas para a consulta padrão não personalizada e é invalidado por alterações de documento ou de configuração. Opções específicas de consulta, sobreposições explícitas, raízes, limites e sondas de cancelamento não são incorporados a esse resultado em cache.

## Comentários de documentação no código-fonte

Consultas de conclusão anexam documentação de comentários contíguos `//`/`///` ou `/* ... */` imediatamente anteriores a macros de pré-processador definidas no código-fonte; a documentação de conclusão do host vem de metadados de vinculação. `completionItem/resolve` preserva a documentação fornecida e usa `detail` como Markdown apenas quando a documentação está ausente. O hover extrai comentários contíguos anteriores a declarações no código-fonte e formata tags `@param name text`, `@return text` e `@returns text` com rótulos do catálogo de localidade ativo; tags desconhecidas permanecem no corpo do comentário. Esta é uma convenção de apresentação de Tooling e não altera o tratamento de comentários do compilador.

## Agendamento de tokens semânticos

Tokens semânticos usam um worker de análise separado. O worker de protocolo ordenado é responsável por atualizações de documentos, estado de requisições e saída; tarefas de análise possuem cópias de buffers/opções/vinculações e publicam snapshots imutáveis analisados/de tokens somente após validação de versão e dependências. Requisições full/delta da mesma versão reutilizam fluxos completos. Hover, definição e conclusão reutilizam snapshots analisados válidos; snapshots recuperados para coloração não são usados como ASTs originais para consultas pontuais. Sondas de cancelamento/prazo alcançam análise léxica, pré-processamento, análise sintática, importações, travessia de símbolos e codificação. O cancelamento enfileirado acorda o worker de protocolo; tarefas expiradas saem da fila sem esperar pela análise ativa. Os padrões são 2000 ms para requisições interativas e 5000 ms para análise semântica. `lspAnalysisTimeoutMs` separa o orçamento de análise e `lspTraceAnalysis` habilita a criação de perfil. Consulte os [orçamentos de requisição](../../User/pt-BR/lsp.md).

### Contratos de callback, cache e ciclo de vida

`FSemanticTokensOptions::ShouldCancel` e `RecordStage` são emprestados apenas para a invocação síncrona da consulta e executam em sua thread de análise. Capturas devem permanecer válidas até a chamada retornar. O cancelamento retorna `bCancelled` sem tokens; resultados incompletos não devem ser publicados nem armazenados em cache. Exceções do observador de perfilamento são ignoradas. `FSemanticTokensResult::Snapshot` possui o armazenamento do programa e do código-fonte, mas é estado interno opaco de tooling, não uma API externa suportada de cache ou reutilização.

A reutilização exige correspondência de conteúdo/versão do documento, configuração e dependências. Carimbos de disco são capturados antes de ler códigos-fonte/pacotes importados e verificados novamente antes da publicação ou reutilização; carimbos inválidos impedem a reutilização. Alterações de sobreposição também invalidam importações afetadas. Fechar e reabrir uma URI limpa seu estado analisado/de tokens e IDs de resultado antigos mesmo quando a nova versão do documento reinicia de um número menor. Alterações na configuração de análise invalidam tarefas em andamento. Rótulos de código-fonte iguais evitam canonização redundante do sistema de arquivos; rótulos desiguais continuam usando comparação de caminhos canônicos.

`VeroScriptLspResponsivenessTest.py` exercita o processo stdio real: reutilização full/delta, hover durante análise, cancelamento, prazos, edições de dependência, alterações de configuração e fechamento/reabertura. Testes do analisador léxico e do espaço de trabalho cobrem nova tentativa após cancelamento e alterações em disco entre carregamento e construção do snapshot. Mantenha essas regressões com os testes pertencentes a Tooling/núcleo.

No Darwin, `Private/Internal/VeroScriptLspThread.h` cria os workers de protocolo e semânticos com pilhas pthread de 8 MiB. Outras plataformas usam `std::thread`. Preserve o comportamento de join/propriedade; a pilha maior do worker não aumenta os limites do analisador sintático ou da análise. A saída JSON de ponto flutuante usa o auxiliar privado compartilhado de formatação descrito em [Conversão decimal do núcleo](../../../../../VeroScript/Resources/Docs/Developer/pt-BR/architecture-and-pipeline.md#floating-formatting-support).

## Compartilhamento de consultas preparadas e reutilização incremental

`FPreparedQuerySession` (indexada por `vs-pqs-v3`) coordena o compartilhamento de preparação em andamento e concluída, reutilização de snapshots entre arquivos, validação preparada sem bloqueio (`CORE-04`) e análise de declarações geradas segura contra cancelamento entre workers LSP. Antes de reutilizar qualquer snapshot de programa ou de tokens em cache, dependências em disco são verificadas tanto por metadados quanto por resumo de conteúdo, de modo que reescritas com mesmo tamanho e mesmo mtime invalidem resultados dependentes. Quando um diretório de cache incremental está configurado (`CORE-11`), `FCompileReuseSession` reutiliza provas em nível de membro (`FSymbolProofIndex`, `CompileInputProofVersion = 3`) e fragmentos de módulo `VSIC v3`, recorrendo silenciosamente à compilação em memória em caso de incompatibilidade, corrupção, avisos, processadores com `Cacheable = false` ou diretórios sem permissão de escrita.

<!-- docs-navigation -->

---

[Documentação de desenvolvedor](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/pt-BR/index.md)

Idioma: [en-US](../en-US/architecture-and-protocols.md) · [de-DE](../de-DE/architecture-and-protocols.md) · [es-ES](../es-ES/architecture-and-protocols.md) · [fr-FR](../fr-FR/architecture-and-protocols.md) · [it-IT](../it-IT/architecture-and-protocols.md) · [ja-JP](../ja-JP/architecture-and-protocols.md) · [ko-KR](../ko-KR/architecture-and-protocols.md) · [pt-BR](architecture-and-protocols.md) · [ru-RU](../ru-RU/architecture-and-protocols.md) · [zh-CN](../zh-CN/architecture-and-protocols.md) · [zh-TW](../zh-TW/architecture-and-protocols.md)
