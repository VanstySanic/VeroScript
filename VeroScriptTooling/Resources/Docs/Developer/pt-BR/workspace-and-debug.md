# Espaço de trabalho, LSP e DAP

## Estado do espaço de trabalho

`VeroScriptWorkspace` é o limite com estado para o contexto de projeto e módulo. Ele é responsável pelas sobreposições de documentos abertos, resolução de código-fonte e importações, análise entre arquivos, símbolos do espaço de trabalho, contexto do pré-processador e entradas de catálogos de vinculação. Uma sobreposição aberta tem precedência sobre o arquivo correspondente em disco. Fechar o documento encerra o tempo de vida dessa sobreposição.

`TryGetDocument` retorna uma cópia própria de um buffer aberto. Um caminho ausente retorna `false` e deixa a saída inalterada. Use `SnapshotDocuments` para consultas que exigem todos os buffers; leituras LSP de um único documento não copiam códigos-fonte não relacionados.

As opções do espaço de trabalho incluem caminhos de importação, caminho da biblioteca padrão, importações implícitas, definições, macros predefinidas, política de importação circular, acesso em todo o projeto e caminhos ordenados de catálogos de vinculação. Os catálogos são mesclados em ordem; definições duplicadas são rejeitadas. Um catálogo descreve funções, tipos, membros, anotações, templates e documentação do host. Ele não registra comportamento de tempo de execução.

O LSP recarrega catálogos de vinculação quando carimbos de data/hora ou tamanhos de arquivo mudam, ou quando um observador de catálogo relata uma alteração. Ele carrega a substituição completa antes de trocá-la no espaço de trabalho; um catálogo indisponível ou incompleto mantém as últimas vinculações válidas e relata um status offline por meio de `window/logMessage`. Um snapshot válido posterior atualiza a análise.

## Ciclo de vida do documento e invalidação

O host LSP cria uma sobreposição em `textDocument/didOpen`, aplica alterações incrementais em `textDocument/didChange`, atualiza-a a partir do campo opcional `text` em `textDocument/didSave` e a remove em `textDocument/didClose`. Os diagnósticos são publicados após a abertura, uma alteração aceita, salvamento e uma alteração de configuração do espaço de trabalho.

As versões de documento são rastreadas por URI. Uma alteração cuja versão seja anterior ou igual à última versão aceita é ignorada, para que mensagens atrasadas do cliente não possam substituir texto mais recente. Reabrir uma URI inicia um novo tempo de vida de sobreposição.

O host LSP pode continuar lendo entrada enquanto uma requisição está em execução, mas o trabalho de requisição é limitado e processado na ordem de transmissão. Um cliente pode cancelar uma requisição pendente com `$/cancelRequest`; o servidor relata JSON-RPC `-32800`.

## Fluxo de recursos de linguagem

Os serviços diretos e seu escopo são:

- `VeroScriptAnalyzer`: diagnósticos sensíveis ao espaço de trabalho, incluindo arquivos importados;
- `VeroScriptComplete`: conclusão sensível ao contexto e ao prefixo;
- `VeroScriptCallHelp`: assinaturas chamáveis e ajuda de posição de argumento;
- `VeroScriptHover`: informações de símbolo e tipo resolvidas;
- `VeroScriptNavigation`: localizações de definição e declaração;
- `VeroScriptFindReferences`: referências no contexto de código-fonte solicitado;
- `VeroScriptDocumentHighlight`: referências filtradas para o arquivo atual;
- `VeroScriptOutline`: símbolos de documento tolerantes a falhas de análise sintática;
- `VeroScriptWorkspaceSymbols`: símbolos achatados em todo o espaço de trabalho;
- `VeroScriptRename`: alvos validados e edições de referência resolvidas novamente; e
- `VeroScriptFormat`: edições de texto de documento inteiro e expandidas para linhas completas.

O adaptador LSP expõe esses serviços por meio de conclusão e resolução de conclusão, hover, definição, declaração, definição de tipo, implementação e hierarquia de tipos; símbolos de documento, intervalos de seleção e recolhimento e links de documento; tokens semânticos completos e delta; ajuda de assinatura; referências e destaques; preparação de renomeação e renomeação; formatação de documento, de intervalo e ao digitar; ações de código `source.formatDocument`, `source.organizeImports` e `refactor.rewrite`; e símbolos do espaço de trabalho com resolução. `source.organizeImports` é retornada quando importações duplicadas exatas podem ser removidas com segurança. `refactor.rewrite` oferece implementações geradas de métodos em uma posição de cursor em branco dentro de uma classe ou struct. A formatação de intervalo expande a seleção solicitada para linhas físicas completas e retorna o intervalo de substituição real; ela não exige que a seleção cubra o documento completo.

Segmentos de namespace são resolvidos semanticamente, não pela capitalização do identificador. Isso inclui namespaces de usuário aninhados e a árvore de namespaces `std::`. Entradas de catálogo do host e builtins suaves podem participar dos resultados semânticos; localizações exclusivas do host usam a URI virtual `veroscript:host-bindings`.

A conclusão mantém `FCompletionItem::MatchQuality` como sua classificação textual primária e usa `SortPriority` apenas para desempatar. Os adaptadores devem preservar a ordem dos resultados; o `sortText` do LSP representa a mesma ordenação e só atribui `preselect` a uma correspondência exata, exata sem distinção de maiúsculas/minúsculas ou de prefixo inequivocamente melhor. Palavras primitivas permanecem `Keyword` em conclusão, hover e tokens semânticos; palavras de contêiner são `TypeAlias`/`type`. Ambas são tipos integrados com detalhes de exibição localizados, sem definição no código-fonte e nunca são alvos de renomeação. Use as chaves de catálogo `tooling.builtin_type.detail` e `tooling.builtin_type.documentation` para esse texto de exibição; não traduza campos de protocolo nem identificadores de tipo.

Sobrecargas chamáveis que compartilham um nome visível são agrupadas em um item de conclusão, com uma assinatura voltada ao código-fonte por linha de detalhe. Em contextos de chamada, o grupo usa uma parada de snippet de argumento vazia em vez de selecionar parâmetros de uma sobrecarga. Em uma posição em branco ou de prefixo de identificador em um corpo de classe ou struct, a conclusão também oferece membros virtuais herdados acessíveis e não finais que ainda não foram implementados, juntamente com métodos de interface elegíveis, incluindo requisitos puros e padrões virtuais sobrescrevíveis. Assinaturas genéricas são especializadas para o tipo derivado; o corpo do método gerado contém um stub editável `throw 0;`. Implementações puras de interface omitem `override`. Em uma posição de cursor em branco, esses candidatos também ficam disponíveis como ações de código `refactor.rewrite`.

Itens de conclusão gerados definem `FCompletionItem::bOverrideMember`; `bImplementsInterfaceMember` distingue implementações de interface de sobrescritas herdadas. `Documentation` usa a localidade ativa de Tooling e `bInsertTextSnippet` marca o snippet gerado em `InsertText`.

Para um membro de namespace qualificado, `FCompletionItem::Label` e `InsertText` mantêm o nome folha e qualquer snippet produzido pelo tooling; `LabelDescription` guarda o namespace qualificado. Ao serializar para LSP, inclua texto de snippet somente se o cliente anunciar `textDocument.completion.completionItem.snippetSupport`; caso contrário, envie o nome folha como texto simples. Serialize o namespace como `labelDetails.description` padrão do LSP. O `$valencePresentation` opcional adiciona o rótulo/declaração renderizado pelo Valence e intervalos semânticos UTF-16, que outros clientes LSP podem ignorar. Ele não deve alterar filtragem, ordenação ou inserção.

O adaptador LSP de tokens semânticos mescla intervalos semânticos resolvidos com uma linha de base do analisador léxico. O fallback cobre palavras de linguagem/tipo, diretivas, macros e literais/comentários em cada linha física válida, permanece utilizável durante a recuperação de análise sintática e remove sobreposições antes de codificar o fluxo LSP.

## Diagnósticos e localização

Os diagnósticos são agrupados pelo arquivo de código-fonte relatado pela análise. Arquivos importados, portanto, recebem sua própria notificação `textDocument/publishDiagnostics`. O documento analisado é publicado mesmo quando limpo, e arquivos que tinham diagnósticos na análise anterior, mas não na atual, são explicitamente limpos com uma lista vazia.

`initialize.locale` é uma preferência BCP 47 para diagnósticos e texto de exibição do tooling. Preferências não suportadas preservam o catálogo selecionado pelo ambiente do processo; arquivos ou chaves ausentes recorrem a `en-US`. Identificadores estáveis de diagnóstico e argumentos de mensagem permanecem dados voltados à máquina. Campos de protocolo, URIs, caminhos, identificadores, nomes de tipos e texto de código-fonte nunca são traduzidos.

## Depuração

`VeroScriptDebugSession` mapeia carregamento do núcleo, execução, callbacks de parada, quadros de pilha, escopos, variáveis e avaliação para dados de tooling. `VeroScriptDapAdapter` mapeia esses resultados para mensagens DAP, enquanto `VeroScriptDapStdio` e `VeroScriptDapTcp` fornecem transportes independentes. Eles não devem reimplementar avaliação da VM, semântica de pontos de interrupção nem tempo de vida de objetos.

`VeroScriptDebugSession::SetOutputHandler` recebe saída descarregada enquanto `Run()` está ativo. O callback recebe o trecho de texto e um booleano que distingue saída de erro padrão da saída padrão. `FDebugRunResult` captura os fluxos completos em `Output` e `ErrorOutput`, e o adaptador DAP emite eventos de saída `stdout` e `stderr` correspondentes antes de a execução terminar.

Identificadores de protocolo DAP, caminhos e texto de expressão permanecem inalterados pela localização. Para o contrato de configuração e uso do LSP voltado ao usuário, consulte a [referência do Servidor de Linguagem](../../User/pt-BR/lsp.md).

## Contrato da sessão de depuração

O núcleo não possui interpretador implícito. Hosts nativos selecionam um backend com `SetVmBackendFactory` / `SetVmBackendPath`, ou os mutuamente exclusivos `FDebugLoadOptions::VmBackendFactory` / `VmBackendPath`. `FDapLaunchArgs` e `FDapStdioRunOptions` carregam a mesma seleção no lado do host; estes não são argumentos JSON do DAP. Os produtos autônomos LSP e DAP já selecionam a VM oficial. A sessão de depuração mantém um único domínio de execução: após o início da execução, sua seleção de backend fica fixa, inclusive entre `Clear` e recarregamentos. Repetir a mesma fábrica, diretório ou caminho de biblioteca equivalente nas opções de carregamento é uma operação nula. Uma seleção de backend rejeitada durante um carregamento limpa o programa antigo e o estado do depurador, para que um `Run` posterior não possa executar código obsoleto.

Para carregamentos de depuração, uma seleção de VM não especificada em `ScriptCompileExtensions` herda a fábrica do domínio de depuração. Consultas de espaço de trabalho preservam uma seleção explícita de VM do compilador por requisição. Selecionar uma VM do compilador por si só não executa extensões nem desabilita caches de análise de código-fonte comum; raízes/importações reais e política de processamento continuam governando a preparação e a elegibilidade de cache.

`VeroScriptDebugSession` é agnóstica em relação a protocolo e segura para hospedar diretamente em uma IDE, processo de teste ou adaptador. `LoadSource` e `LoadFile` retornam `FDebugLoadResult` e compilam com sobreposições, definições, políticas de importação e um catálogo de vinculação opcional não pertencente. `Clear` invalida o módulo carregado e seu estado de depurador. `SetBreakpoint` retorna um identificador local à sessão e aceita um rótulo de arquivo de código-fonte, linha baseada em 1 e condição opcional.

`BindBreakpoint` é o caminho mais rigoroso do adaptador: ele resolve uma linha física baseada em 1 por meio do mapa de pré-processamento contra exatamente um código-fonte compilado e, em seguida, registra apenas a localização pré-processada resolvida com `SetExactBreakpoint`. Ele não retorna registro para uma requisição inativa, ausente, ambígua ou fora do intervalo, ou uma requisição não executável sem localização elegível, juntamente com texto de exibição localizado. Uma requisição dentro de uma função pode avançar para sua próxima linha física executável; a inicialização de módulo exige uma linha exata.

`SetRunMode` seleciona o comportamento de continuar, entrar no passo, passar por cima ou sair do passo. `SetExecutionBackend`, `SetMaxCallDepth` e `SetJitPolicy` são aplicados antes da execução da VM. `GetLastJitStats` relata o snapshot de execução mais recente. Anexar um depurador força o backend efetivo para `Vm` e invalida o cache JIT, de modo que o comportamento do depurador nunca depende de uma entrada compilada nativamente.

Os manipuladores de parada e saída são síncronos. O manipulador de parada recebe `EDebugStopReason`; o manipulador de saída recebe texto mais um sinalizador de fluxo de erro. `GetStackTrace`, `GetLocals`, `GetChildren` e `Evaluate` são válidos enquanto pausado. `SetLocal` e `SetChild` atualizam o valor pausado selecionado e retornam erros estruturados de avaliação em vez de lançar erros específicos de protocolo. `FDebugRunResult` preserva diagnósticos, saída, saída de erro e código de saída; o sinalizador de sucesso deve ser interpretado separadamente do código de saída.

## Ciclo de vida do adaptador DAP

`VeroScriptDapAdapter` é um mapeador em processo de requisições/eventos, não um servidor DAP de rede. Um host chama `Initialize`, depois `Launch` ou `Attach`, instala pontos de interrupção e chama `ConfigurationDone`. `ConfigurationDone` bloqueia durante `Run` e emite `Stopped`, seguido por eventos de saída e terminais conforme aplicável. O identificador da thread principal é o identificador estável de thread única do adaptador.

`setBreakpoints` mantém IDs DAP estáveis mesmo quando um código-fonte substitui suas entradas. Antes do carregamento, suas entradas ficam pendentes e não verificadas. O carregamento as revincula por meio de `BindBreakpoint` e emite um evento `Breakpoint` para cada entrada; adaptadores de rede serializam-no como um evento `breakpoint` padrão com `reason: "changed"`. A linha DAP retornada é a linha física efetivamente vinculada, não necessariamente a linha solicitada.

Continue, `Next`, `StepIn`, `StepOut`, `StackTrace`, `Scopes`, `Variables`, `Evaluate` e `SetVariable` são válidos enquanto o adaptador relata um contexto pausado. No caminho de carregar e executar, o callback síncrono do evento stopped é o local para chamá-los; um domínio ativo trata essas requisições em sua thread de protocolo enquanto a execução pertencente ao host permanece pausada. O método em processo `Attach` (transmissão `attachMode: "program"` ou omitido) carrega um código-fonte ou arquivo com a mesma semântica que `Launch`; ele não se anexa a uma VM já em execução. `Disconnect` retoma uma execução ativa e realiza limpeza depois que a execução retorna.

Para um tempo de execução persistente preparado pelo host, passe um `IVeroScriptLiveDebugDomain` para a sobrecarga de quatro argumentos de `VeroScriptDapStdio::Run` (ou a sobrecarga de dois argumentos de `VeroScriptDapTcp::Run`) e envie DAP `attach` com `attachMode: "domain"` e `domainId`. O corpo da resposta `initialize` define `veroscriptSupportsDomainAttach` como `true` somente quando o servidor recebeu uma ponte de domínio; caso contrário, é `false`. Os clientes devem exigir que esse campo seja exatamente `true` antes de enviar uma requisição de anexação de domínio. Um campo ausente ou falso significa que a anexação de domínio está indisponível; não recorra à anexação de programa ou lançamento, pois hosts mais antigos podem ignorar `attachMode` e carregar um programa. Quando presente, `attachMode` deve ser a string `domain` ou `program` em uma requisição `attach`; `domainId` deve ser uma string e só é válido no modo domínio. Campos inválidos falham a requisição sem recorrer ao carregamento de programa. A resposta de anexação inclui identidade de host/domínio, revisões de código-fonte e vinculação, versões de código-fonte e capacidades de alvo específicas do domínio. As capacidades de `initialize` do DAP descrevem o adaptador em seus modos de lançamento e anexação; use a resposta de anexação para as operações suportadas deste domínio. `configurationDone` ativa pontos de interrupção sem lançar um programa; a conexão permanece aberta entre chamadas sucessivas do host. A implementação do domínio é responsável pela configuração do depurador antes da execução, despacho em pontos seguros, invalidação de quadros pausados e política de retomada na desconexão. O adaptador não se anexa a uma VM já executando código JIT. Uma desconexão padrão deixa o host ativo. O host deve reter o objeto de domínio até o término da sessão DAP. Este protocolo expõe um contexto de depuração ativo como thread DAP 1; hosts com chamadas concorrentes devem serializar seus contextos depurados para este domínio.

Hosts em processo podem passar um `IHostBindingCatalog` ativo por meio de argumentos de lançamento. Um adaptador fora de processo deve usar dados de catálogo serializados e não pode reter o ponteiro em processo. Nomes DAP, caminhos, expressões, coordenadas de código-fonte e campos de carga útil de evento são dados de máquina e permanecem inalterados pela localização.

## Semântica de saída e conclusão da depuração

`VeroScriptDebugSession::Run` preserva a distinção entre saída observável e conclusão do processo:

- `FOutputHandler` recebe stdout como saída com buffer de linha. Uma linha completa, `std::console::flush`, ou o buffer pendente limitado da implementação descarrega o fragmento atual; stderr é encaminhado imediatamente.
- `FDebugRunResult::Output` e `FDebugRunResult::ErrorOutput` retêm os fluxos capturados completos mesmo quando nenhum manipulador de saída está instalado. Exceções do manipulador são isoladas do programa depurado.
- `bSuccess` descreve o sucesso da execução, não o resultado do processo. Um `int main` bem-sucedido pode, portanto, ter um `ExitCode` diferente de zero; uma execução falha retorna diagnósticos e um código de saída de falha.
- A anexação do depurador força o backend de execução efetivo para VM e invalida o cache JIT. `SetExecutionBackend` permanece a preferência armazenada pré-depuração e não substitui essa invariante do depurador.
- O carregamento de código-fonte registra mapas de linha do pré-processador. Pontos de interrupção e posições de pilha são remapeados para localizações físicas de código-fonte, enquanto pontos de interrupção condicionais e avaliação de depuração usam as definições e macros predefinidas ativas.

## Contrato de transporte e lançamento DAP

`VeroScriptDapStdio::Run` usa enquadramento Content-Length DAP sobre fluxos de entrada e saída fornecidos pelo chamador. `FDapStdioRunOptions` fornece padrões para vinculações ativas ou catálogos de vinculação, argumentos de script, raízes da biblioteca padrão, ambiente, diretório de trabalho e entrada inicial. Vinculações ativas são emprestadas pela duração de `Run` e têm precedência sobre caminhos de catálogo; dados de catálogo suportam compilação e análise, enquanto chamadas nativas exigem o registro ativo.

Lançamento e Anexação em modo de programa aceitam `program` ou `source` inline, `fileLabel`, `workspace`, `cwd` ou `workingDirectory`, `stopOnEntry`, `args`, `input`, `env` ou `environment`, `stdlibSearchPaths` ou `stdlibPath`, caminhos de importação e importação implícita, definições e macros predefinidas, caminhos de catálogo de vinculação, políticas de importação circular e acesso ao projeto, `backend` e `maxCallDepth`. `args` é passado para `main(string[] args)` sem o caminho do script. O adaptador usa `input` como o stdin inicial do script; o stdin do protocolo DAP não é encaminhado ao script. Alterações de ambiente têm escopo limitado à execução e são restauradas depois.

O adaptador rejeita JSON malformado, backends não suportados, valores inválidos de profundidade de chamada e coleções excessivamente grandes antes de iniciar a execução. Os limites são 4096 argumentos de script, 2048 caminhos de importação, importação implícita ou biblioteca padrão e 1024 entradas de ambiente. `Initialize` retorna metadados de protocolo e sinalizadores de capacidade, enquanto nomes de métodos de protocolo e campos voltados à máquina permanecem identificadores exatos. `jitCapability` identifica o contrato do serviço JIT do núcleo (atualmente `backend-services`), não o backend selecionado ou suas capacidades de código nativo; hosts de execução obtêm estas de `IJitBackendFactory::GetDescription()`.

Hosts de execução podem selecionar uma fábrica de backend diretamente ou chamar `SetJitBackendPath` com um caminho explícito em UTF-8 de biblioteca ou diretório. O carregador do núcleo verifica a compatibilidade de ABI do módulo e mantém a biblioteca viva enquanto suas fábricas e artefatos são retidos. Ele não descobre backends por meio de `PATH` ou padrões de ambiente. O tooling não carrega um módulo JIT: o `backend` do DAP apenas armazena uma preferência de execução, e a execução de depuração permanece na VM. Para anexação de domínio, o host é responsável pela seleção de backend e deve preparar a ponte de depuração antes da execução.

Para um endpoint interrompível, defina `FDapTcpRunOptions::Control` como um `FDapTcpRunControl` compartilhado e chame `RequestStop()` a partir do host. Isso acorda esperas de socket e desconecta um domínio ativo sob sua política normal de retomada. Faça join na thread de `Run` antes de liberar o domínio ou descarregar o módulo. Use um controle novo após uma solicitação de parada.

`VeroScriptDapTcp::Run` fornece o mesmo enquadramento sobre IPv4 e aceita clientes sequencialmente. Seu endereço de vinculação assume `127.0.0.1` por padrão; um endereço vazio ou `0.0.0.0` escuta em todas as interfaces. `Port == 0` seleciona uma porta efêmera e invoca `OnListening` com a porta vinculada. `MaxSessions == 1` atende um cliente, `0` é ilimitado e valores negativos se comportam como um. Uma desconexão de anexação limpa sem encerramento fecha apenas o cliente; uma requisição terminate encerra o loop do servidor. O TCP mapeia o encerramento do host para um retorno bem-sucedido do servidor e preserva outras falhas como resultados diferentes de zero.

## Localidade DAP e semântica de encerramento de anexação

O DAP stdio trata `initialize.arguments.locale` como uma preferência BCP 47. Uma tag não suportada deixa inalterado o catálogo selecionado pelo ambiente. A seleção é aplicada antes da resposta de inicialização e, portanto, cobre diagnósticos localizados emitidos pela sessão subsequente.

Lançamento e Anexação em modo de programa aceitam as mesmas opções de carregamento de código-fonte, incluindo `program` ou `source`, `fileLabel`, caminhos de importação, definições, macros predefinidas, sobreposições de código-fonte, caminhos de importação implícita, política de importação circular, acesso em todo o projeto, `backend` e `maxCallDepth`. `Attach` é um formato de requisição em nível de protocolo para uma sessão do host; ele não realiza anexação a uma VM em meio à execução.

Após um `Attach` bem-sucedido, `disconnect` assume `terminateDebuggee` como `false` por padrão, enquanto uma sessão iniciada por `Launch` assume `true` por padrão. Os hosts podem enviar um valor explícito de `terminateDebuggee`. Um valor `false` libera a sessão de depuração atual sem pedir que o host anexado encerre; um valor `true` solicita o encerramento do host. Para anexação de domínio, `terminate` e um `disconnect` solicitando encerramento são aceitos somente quando a resposta de anexação anuncia `veroscriptCanTerminate: true`; caso contrário, a requisição falha e a conexão de depuração permanece ativa. O cancelamento aceito segue a política do host. Essa distinção é importante para hosts TCP que continuam atendendo clientes de acordo com sua política `MaxSessions`.

## Depuração de uma Session existente

`IVeroScriptLiveDebugDomain` é fornecido e mantido vivo pelo host. `Info()` retorna um snapshot sincronizado. Requisições da thread de protocolo enfileiram trabalho na VM em pontos seguros de execução; uma conexão expõe um contexto ativo (thread 1), portanto serialize chamadas depuradas. `Connect()` não deve emitir callbacks nem iniciar/recarregar código; uma conexão falha não retém callback. `Activate()` conclui a configuração. `SetBreakpoints` substitui um código-fonte atomicamente e retorna um resultado por requisição em ordem com os IDs fornecidos; não emite eventos duplicados para essa atualização. `Disconnect()` remove pontos de interrupção da sessão, drena callbacks e libera uma chamada pausada conforme a política do host. O cancelamento permanece uma operação separada do host.

Antes de desconectar um domínio ativo, o adaptador aguarda o retorno das chamadas despachadas de pausa/cancelamento. Novos controles falham enquanto a conexão fecha; controles antigos nunca atingem a próxima conexão, mesmo quando ela reutiliza o mesmo objeto de domínio. O despacho de controle não deve aguardar desconexão nem trabalho enfileirado para a thread que drena essas chamadas. A desconexão do host e a drenagem de callbacks executam fora do mutex de controle do adaptador. O host ainda serializa anexação, retomada, desconexão e acesso ao estado pausado.

Todos os callbacks da ponte e a inspeção, avaliação, mutação e retomada da VM pausada pertencem à thread controladora da Session. Um callback de parada deve processar requisições lá enquanto pausado. Apenas `RequestPause()` e o `FExecutionControl::RequestCancel()` compartilhado são controles entre threads. Visualizações emprestadas de programa, vinculação, sobreposição de código-fonte e nome de entrada expiram quando o callback retorna. Copie os metadados necessários; sobreposições de código-fonte são configuração atual, não um snapshot congelado de código-fonte. Publique revisões de código-fonte/vinculação separadamente.

Consulte [Depuração de uma Session existente](../../../../../Extensions/Language/Cpp/Resources/Docs/User/pt-BR/session-debugging.md#debug-disconnect-lifetime).

<a id="prepared-host-protocol"></a>

## Depuração de um programa preparado pelo host

Um endpoint pode optar por um `FDapStdioRunOptions::Host.Mode` restrito. `LiveOnly` permite `attachMode: "domain"` explícito. `PreparedLaunch` aceita `launchMode: "prepared"`, e `PreparedProgramAttach` aceita `attachMode: "program"`. Para qualquer requisição preparada, o cliente verifica a capacidade correspondente de `initialize` (`veroscriptSupportsPreparedLaunch` ou `veroscriptSupportsPreparedProgramAttach`) e fornece `ownerId` e `programId` do host. O host fixa os IDs em suas opções e no snapshot `Info()` do domínio. Eles identificam o programa selecionado dentro do endpoint autorizado. O lançamento preparado ativa a entrada preparada do host. A anexação de programa habilita a depuração no programa já selecionado.

A ponte é proprietária do programa, da entrada e dos argumentos. O endpoint restrito rejeita código-fonte, caminhos e configuração de execução do cliente. A desconexão libera o depurador por padrão e mantém o endpoint do host e o programa ativos.

Hosts que conduzem corrotinas de Session podem enviar `EDapEventKind::Coroutine` por meio do manipulador de eventos do domínio ativo. Mantenha a string opaca `id` estável para cada corrotina. Os adaptadores stdio e TCP a encaminham como `veroscriptCoroutine` com `threadId` e `state` (`started`, `resumed`, `yielded`, `waiting`, `cancelled`, `completed` ou `failed`). Se o host fornecer um caminho de código-fonte e coordenadas, o adaptador aplica a origem de linha e coluna do cliente às coordenadas UTF-16 baseadas em 1.

Use o gancho de execução da Session para observar ativação e retomada, e use o resultado da operação de corrotina do host para determinar se ela estacionou ou terminou. `EndExecution()` fecha uma única fatia de execução. Uma corrotina estacionada não tem quadros DAP pausados, e um evento terminal de corrotina deixa o domínio ativo anexado.

## Propriedade de implementação

Consulte [Incorporação em C++ e sessão — Propriedade de implementação](../../../../../Extensions/Language/Cpp/Resources/Docs/Developer/pt-BR/session.md#session-debug-implementation).

## Inspeção de memória

A inspeção de memória é transportada por `FMemoryInspection` por meio de variáveis do depurador. Um endereço de armazenamento permitido torna-se `memoryReference` como string decimal; `veroMemory` fornece `objectId`, `objectAddress`, `dataAddress` e `byteLength` em string decimal quando presentes. Preserve a precisão de uint64 e a omissão quando indisponível. Filhos de metadados são somente leitura e não têm alvo gravável nem endereço de armazenamento fabricado. `variablesReference` permanece um manipulador DAP opaco, independente da identidade do objeto. Não anuncie capacidades arbitrárias de leitura/escrita de memória.

## Processamento de compilação e metadados de código-fonte

Hosts nativos passam `FCompileProcessingOptions` por meio de `CompileProcessing` em opções de consulta, `FWorkspaceOptions`, `FLspStdioRunOptions`, `FDapStdioRunOptions` ou `FDapLaunchArgs`. O tooling instala processadores gerais antes do carregamento de módulos e compartilha a preparação do núcleo com `AnnotationProcessing`. Use a mesma configuração para análise, conclusão, navegação, indexação e carregamento de depuração. Registros devem estar congelados; cada compilação cria instâncias independentes de processador. Processadores nativos e callbacks não podem ser enviados na configuração JSON de LSP/DAP; forneça-os ao iniciar o serviço.

O leitor geral de dependências tem precedência sobre o leitor legado de anotações. Os caches reverificam dependências efetivamente lidas por processadores e não reutilizam resultados de processadores não armazenáveis em cache. Chame `SetOptions` após alterações de configuração. Intervalos de origem pertencentes ao núcleo mapeiam edições de `ActiveSource` de volta às coordenadas originais do módulo para navegação, tokens semânticos, diagnósticos e depuração. Declarações geradas mantêm identidades de código-fonte somente leitura separadas. Hover e conclusão usam a documentação de declaração do núcleo e respeitam sua política de retenção de comentários. Tipos e membros de reflexão de metadados de código-fonte anunciam assinaturas compatíveis com o núcleo.

## Extensões de compilação em script

`ScriptCompileExtensions` nas mesmas opções de consulta, espaço de trabalho e inicialização de LSP/DAP carrega as raízes de extensão do núcleo, a configuração e a política de execução. `import compiler "extension.vs";` no código-fonte segue as regras de preâmbulo do núcleo. Conclusão, navegação de caminhos e links de documento reconhecem essa diretiva; a navegação resolve o destino sem executar seus processadores.

Para editar o código-fonte de implementação de extensão, forneça `GetScriptCompileServiceCatalog()` por meio de `Bindings` da consulta, ou exporte esse catálogo para um arquivo de `bindingCatalogPaths` do LSP. Esse catálogo fornece tipos e assinaturas `std::compiler` com callbacks marcadores de posição somente para compilação. Ele não fornece um serviço de execução para código comum de tempo de execução.

Snapshots semânticos verificam a existência e o conteúdo dos recursos lidos por callbacks de script, incluindo recursos que estavam inicialmente ausentes. Revisões de sobreposição e alterações no código da extensão também invalidam resultados. Com um leitor de recursos personalizado, resultados semânticos de script são analisados do zero porque o leitor combinado de código/recursos da tarefa de extensão encerrada não pode ser retido como um callback reutilizável. Respostas full/delta ainda comparam o fluxo de tokens publicado. Os hosts devem chamar `SetOptions` quando a configuração de extensão mudar.

## Edições de protocolo e coordenadas de código-fonte

A formatação de intervalo e ao digitar preservam fragmentos de comentários multilinha e strings brutas. Formate o literal completo ou o documento para ajustar o código ao redor; formatar um fragmento não deve reinterpretar seu conteúdo como código executável.

O LSP monitora catálogos de vinculação configurados junto com scripts quando o cliente suporta monitoramento dinâmico de arquivos. Um evento de catálogo força um recarregamento mesmo quando seu carimbo de data/hora e tamanho não mudaram. Sem um evento, alterações em qualquer um dos carimbos são detectadas antes das consultas. Catálogos inválidos ou indisponíveis retêm o último snapshot bem-sucedido e relatam seu status. Alterações de configuração substituem os observadores de catálogo registrados.

Caminhos de catálogo LSP e DAP são normalizados e deduplicados usando as regras de identidade de módulo da plataforma; aliases de maiúsculas/minúsculas no Windows identificam o mesmo arquivo. O DAP valida um catálogo substituto e a configuração de lançamento antes de substituir as vinculações do programa carregado. Uma requisição rejeitada durante a validação deixa esse programa e seus índices de funções nativas intactos.

Um recarregamento de depuração cancelado ou com exceção limpa bytecode anterior, vinculações, snapshots de código-fonte e pontos de interrupção antes de propagar a exceção. Um carregamento bem-sucedido subsequente pode reutilizar a sessão de depuração. O DAP transforma essas exceções de carregamento em respostas de requisição com falha e mantém a conexão disponível para outro carregamento.

O DAP expõe a thread 1 e rejeita requisições para outras threads. `stackTrace` respeita `startFrame` e `levels`, incluindo zero para todos os quadros restantes, enquanto `totalFrames` descreve a pilha completa. A paginação preserva identidades de quadros do estado pausado.

`FDebugStackFrame.Column` usa colunas físicas em bytes UTF-8. `FDapStackFrame.Column` usa colunas UTF-16 baseadas em 1; o adaptador stdio aplica a preferência baseada em 0/1 do cliente. Sessões de depuração carregadas capturam correções de coluna antes que metadados de código-fonte sejam aparados, incluindo códigos-fonte importados e gerados. Uma edição posterior em disco não altera essas coordenadas. Domínios ativos devem retornar colunas UTF-16 em seus quadros de pilha DAP.

## Ambientes de módulo resolvidos

Opções de análise, consulta, espaço de trabalho e depuração aceitam `ModuleEnvironment`, o mesmo `FModuleEnvironment` imutável usado pela compilação do núcleo. `FLspStdioRunOptions` e `FDapStdioRunOptions` o expõem a hosts de incorporação. Publique um ambiente completo e mantenha suas vinculações compatíveis com qualquer catálogo ativo explícito; catálogos conflitantes produzem diagnósticos. Um novo ambiente de espaço de trabalho invalida seus índices. Dependências de recursos observadas por processadores são reverificadas mesmo sem edição de documento.

O resolvedor do núcleo fornece importações mapeadas, sobreposições, propriedade de código-fonte, visibilidade de dependências, configuração de processamento e recursos. Conclusão e navegação de importações usam esse resolvedor. Candidatos do host respeitam origens de vinculação e os tipos nativos expostos por assinaturas públicas visíveis. O fallback final de conclusão não enumera o catálogo do host quando a análise sintática não consegue restaurar seu escopo. Metadados de consulta padrão vêm do catálogo da biblioteca padrão do núcleo, incluindo `std::i18n`; propriedades nativas somente getter mantêm sua classificação semântica `property` e `readonly`.

Quando um ambiente é fornecido, o LSP anuncia `capabilities.experimental.veroscriptModuleEnvironment` com impressões digitais de compilação/execução e `moduleSourceMethod: "veroscript/moduleSource"`. Uma requisição com `{ "uri": "veroscript-module:/..." }` retorna `uri`, `languageId`, `text`, `readOnly` e impressão digital de compilação do snapshot acessível, ou `null` para um módulo indisponível ou não autorizado. Respostas de código-fonte permanecem dentro do orçamento de quadro do protocolo. Clientes que suportam esses módulos em memória devem fornecer um provedor de conteúdo de documento para o esquema de URI e chamar o método anunciado; a navegação normal de arquivos continua usando URIs de arquivo.

A navegação legal de reexportação também torna legível seu destino transitivo retornado sem expor todos os módulos transitivos. Documentos `veroscript-module:` são somente leitura; a renomeação não retorna edições que os modifiquem.

Sessões de depuração retêm o ambiente para execução e validam suas dependências externas. `TryGetSource` e `sourceReference` do DAP fornecem código-fonte congelado de buffer principal inline, módulo em memória ou gerado. Um buffer principal inline é capturado mesmo com um rótulo de arquivo físico, de modo que um arquivo em disco ausente ou desatualizado não substitui o texto compilado. Uma sobreposição de código-fonte retorna a versão efetivamente compilada, enquanto o texto de módulo inalterado é emprestado do ambiente imutável. Recarregamento/limpeza invalida referências de código-fonte antigas. Hosts de domínio ativo existentes continuam fornecendo código-fonte por meio de seu callback de código-fonte de domínio.

Sobreposições de código-fonte seguem a regra do último prevalece do carregador para uma identidade de caminho. Buffers do editor substituem snapshots de código-fonte do ambiente de forma consistente em referências, renomeação, documentação e mapeamento de código-fonte de diagnósticos; caminhos de sobreposição repetidos não são indexados como documentos diferentes.

Verificações de acesso a membros retêm identidades de tipo qualificadas: nomes folha correspondentes em namespaces diferentes não concedem acesso privado, protegido ou friend. Uma grafia curta deve identificar a mesma declaração inequívoca, e uma declaração global tem precedência sobre homônimos em namespaces. Grafias explícitas de receptor global como `::Same` também resolvem para essa declaração global.

A organização de importações remove apenas declarações globais de importação duplicadas completas em um bloco ininterrupto, confirmadas por meio do pré-processamento do módulo com a configuração e os buffers atuais do espaço de trabalho. Linhas reescritas por macros de código-fonte, do host ou públicas importadas, bem como ramos inativos, são preservadas. Linhas que não podem ser confirmadas, por exemplo após uma dependência não resolvida, são retidas. Diretivas, comentários, outras declarações e limites de escopo encerram um bloco. Conteúdos literais e instruções adicionais são preservados; linhas físicas continuadas ou erros léxicos fazem o organizador recusar edições. A ação exclui apenas linhas duplicadas e preserva as quebras de linha originais.

<!-- docs-navigation -->

---

[Documentação de desenvolvedor](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/pt-BR/index.md)

Idioma: [en-US](../en-US/workspace-and-debug.md) · [de-DE](../de-DE/workspace-and-debug.md) · [es-ES](../es-ES/workspace-and-debug.md) · [fr-FR](../fr-FR/workspace-and-debug.md) · [it-IT](../it-IT/workspace-and-debug.md) · [ja-JP](../ja-JP/workspace-and-debug.md) · [ko-KR](../ko-KR/workspace-and-debug.md) · [pt-BR](workspace-and-debug.md) · [ru-RU](../ru-RU/workspace-and-debug.md) · [zh-CN](../zh-CN/workspace-and-debug.md) · [zh-TW](../zh-TW/workspace-and-debug.md)
