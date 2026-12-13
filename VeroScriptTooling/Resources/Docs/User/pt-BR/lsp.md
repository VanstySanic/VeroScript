# Servidor de Linguagem VeroScript

`veroscript-lsp` é o servidor de linguagem do VeroScript. Ele se comunica por meio de entrada e saída padrão usando mensagens JSON-RPC enquadradas com `Content-Length`. Um editor ou outro cliente LSP deve iniciar o executável do servidor de linguagem da mesma distribuição do VeroScript que o projeto.

O servidor usa o compilador e o mecanismo de tooling diretamente. Ele compartilha, portanto, as regras da linguagem, importações, estado do pré-processador, metadados de vinculação do host e catálogo de diagnósticos com a ferramenta de linha de comando. Um editor deve passar as mesmas configurações de projeto para ambos os processos em vez de implementar um segundo analisador sintático.

O hover retorna Markdown estruturado: um cabeçalho de símbolo, assinaturas VeroScript em blocos cercados com sobrecargas em linhas separadas, documentação e uma localização de definição. Resumos de hover nativos de Tooling e da CLI permanecem em texto simples.

## Ciclo de vida e transporte

A ordem normal de requisições é:

1. enviar `initialize`;
2. aguardar a resposta e enviar `initialized`;
3. enviar mensagens de documento, espaço de trabalho e recursos de linguagem;
4. enviar `shutdown` e aguardar sua resposta; e
5. enviar a notificação `exit`.

A notificação `exit` cancela análises semânticas enfileiradas e ativas, de modo que o encerramento do processo não espera pelo prazo de análise.

O servidor aceita mensagens JSON-RPC da transmissão enquanto uma requisição está em execução. O worker de protocolo aplica atualizações de documento na ordem de transmissão. Um cliente pode enviar `$/cancelRequest` para uma requisição pendente. Uma requisição cancelada retorna o código de erro JSON-RPC `-32800`. Varreduras de símbolos em espaços de trabalho fechados verificam cancelamento cooperativamente ao enumerar arquivos e entre análises individuais de arquivos. As requisições também têm um prazo limitado no servidor, para que uma consulta obsoleta do editor não mantenha uma grande varredura de espaço de trabalho ativa indefinidamente. A fila de entrada é limitada e aplica contrapressão em vez de crescer sem limite.

Se o cliente anunciar registro dinâmico para `workspace/didChangeWatchedFiles`, o servidor envia `client/registerCapability` após `initialized` e solicita observadores para `**/*.vs` e `**/*.[vV][sS][lL][iI][bB]`. Clientes sem suporte a registro dinâmico podem configurar esses padrões por conta própria e enviar notificações `workspace/didChangeWatchedFiles` explicitamente.

`Content-Length` é medido em bytes UTF-8. Cabeçalhos e corpo são separados por uma linha CRLF vazia. Erros de protocolo ou JSON malformado são relatados no fluxo de erro do processo. Um `exit` enviado sem um `shutdown` bem-sucedido produz um resultado de processo diferente de zero.

URIs de arquivo seguem as regras padrão de URI de arquivo do LSP. Uma URI UNC como `file://server/share/module.vs` permanece um caminho de rede e faz ida e volta sem perder seus componentes de host ou compartilhamento.

## Análise semântica e orçamentos de requisição

Atualizações de documento são aplicadas na ordem de recepção. A análise de tokens semânticos é executada em um worker separado com snapshots próprios de documento e vinculação, permitindo que hover e conclusão respondam enquanto a coloração está em execução. Snapshots analisados válidos e fluxos completos de tokens são reutilizados para documentos inalterados. Alterações de documento ou dependência invalidam resultados afetados; alterações de configuração de análise, arquivos monitorados e vinculações disparam reanálise. Alterar apenas orçamentos de requisição, rastreamento ou limites de resultado retém os snapshots semânticos existentes; limites de descoberta do espaço de trabalho atualizam a busca de símbolos sem limpar programas analisados. Antes de reutilizar um resultado em cache, dependências em disco são verificadas tanto por metadados de arquivo quanto por resumo de conteúdo, de modo que reescrever uma dependência em disco não aberta com o mesmo tamanho de arquivo e hora de modificação ainda invalida resultados afetados de `definition`, `references` e `rename`. Análises substituídas retornam `-32801` e não podem publicar tokens obsoletos.

<a id="installed-gui-diagnostics"></a>

Para projetos com análise de GUI instalada habilitada, diagnósticos de documento são executados em segundo plano. Depois que uma preparação é validada, o servidor pode reutilizá-la quando você alterna entre documentos usados recentemente para responder a tokens semânticos, ir para definição, hover, conclusão e ajuda de assinatura. Alterações no documento, em suas entradas ou no ambiente de pacotes podem invalidar a preparação e disparar uma nova análise.

Em projetos grandes, análise a frio ou edições pesadas ainda podem exceder o orçamento padrão de tokens semânticos; se uma requisição de destaque semântico expirar (`-32001`), tente novamente assim que a análise em segundo plano concluir para a versão atual do documento. Requisições da mesma versão compartilham snapshots semânticos exatos com isolamento estrito de geração para que trabalho cancelado ou substituído não vaze resultados obsoletos (`TOOL-01`). Requisições de renomeação (`textDocument/rename`) validam vinculações semânticas pós-renomeação, rejeitam renomeações conflitantes e preservam arestas de sobrescrita de métodos virtuais para que a renomeação nunca quebre uma sobrescrita existente nem introduza acidentalmente um novo despacho de sobrescrita (`TOOL-03`). Edições do espaço de trabalho usam `documentChanges` versionados, e requisições `codeAction/resolve` obsoletas ou alvos modificados em disco são rejeitados com segurança. A cota `maxWorkspaceFiles` conta apenas arquivos fechados em disco e não penaliza buffers abertos no editor.

Fechar e reabrir a mesma URI inicia um novo ciclo de vida de documento: IDs antigos de resultado de tokens semânticos são descartados mesmo que o número de versão reinicie. Uma requisição delta com um ID antigo recebe dados completos de tokens; use o `resultId` recém-retornado para requisições subsequentes.

Os orçamentos começam quando o worker de protocolo despacha uma requisição. O tempo na fila de análise semântica conta para o seu orçamento; o tempo gasto na fila de entrada não conta. Trabalho cancelado retorna `-32800`, trabalho expirado retorna `-32001`. Requisições expiradas na fila são liberadas sem aguardar uma análise ativa. Por compatibilidade, definir apenas `lspRequestTimeoutMs` também define o orçamento de análise; defina `lspAnalysisTimeoutMs` explicitamente para separá-los. O rastreamento relata tempos de `lex`, `preprocess`, `parse`, resolução de importações (`imports`), símbolos, consultas, codificação e fila de análise. `load` inclui suas etapas aninhadas de análise sintática/pré-processamento/importação; os tempos não devem ser somados como custos exclusivos.

Os tempos limite do cliente também devem levar em conta a espera na fila de protocolo e o trabalho de atualização de documento/diagnósticos. Esses orçamentos cooperativos de análise não garantem um tempo máximo de resposta ponta a ponta.

## Inicialização e configuração

`initialize.locale` é uma preferência de idioma BCP 47 para diagnósticos e outros textos de exibição produzidos pelo tooling. Defina-a antes de abrir documentos. O servidor de linguagem aplica o objeto `veroscript` em `initializationOptions` e aceita o mesmo objeto em `workspace/didChangeConfiguration.settings`:

```json
{
	"locale": "en-US",
	"initializationOptions": {
		"veroscript": {
			"importPaths": ["src", "shared"],
			"stdlibPath": "stdlib",
			"defines": ["FEATURE_SCORE=1"],
			"implicitImportPaths": [],
			"allowCircularImports": true,
			"allowProjectWideAccess": false,
			"lspTraceAnalysis": false,
			"maxCompletionItems": 512,
			"maxWorkspaceSymbolResults": 2000,
			"maxReferenceResults": 5000,
			"maxWorkspaceFiles": 10000,
			"maxWorkspaceFileBytes": 2097152,
			"bindingCatalogPaths": ["bindings/core.json", "bindings/game.json"],
			"predefinedMacros": [
				{
					"name": "FEATURE",
					"parameters": ["value"],
					"variadic": false,
					"body": "value",
					"sourceName": "host"
				}
			]
		}
	}
}
```

| Configuração | Tipo | Significado |
| --- | --- | --- |
| `importPaths` | array de strings | Raízes adicionais de busca de módulos. |
| `stdlibPath` | string | Raiz de busca da biblioteca padrão. Um valor vazio limpa a raiz personalizada. |
| `defines` | array de strings | Definições de pré-processador do tipo objeto, como `FEATURE_SCORE=1`. |
| `implicitImportPaths` | array de strings | Arquivos disponibilizados a todo código-fonte analisado, sujeitos às regras normais de visibilidade. |
| `allowCircularImports` | booleano | Se dependências cíclicas de módulos são aceitas. |
| `allowProjectWideAccess` | booleano | Se declarações não exportadas podem ser compartilhadas em todo o projeto. |
| `lspRequestTimeoutMs` | inteiro | Prazo de requisição interativa em milissegundos (50–30000), padrão 2000. |
| `lspAnalysisTimeoutMs` | inteiro | Orçamento semântico full/delta em milissegundos (50–30000), padrão 5000. Se qualquer um dos tempos limite for definido explicitamente, diagnósticos em segundo plano para projetos que usam pacotes instalados também usam o orçamento efetivo de análise. Sem nenhuma das substituições, um novo servidor usa um orçamento separado de diagnóstico de 60000 ms. |
| `lspTraceAnalysis` | booleano | Emite tempos de análise por meio de `window/logMessage`, padrão false. |
| `maxCompletionItems` | inteiro | Máximo de entradas de conclusão retornadas em uma lista (32–5000); uma lista truncada é marcada como incompleta. |
| `maxWorkspaceSymbolResults` | inteiro | Máximo de símbolos retornados por uma requisição `workspace/symbol` (64–20000). |
| `maxReferenceResults` | inteiro | Máximo de localizações retornadas por uma requisição de referências (64–50000). |
| `maxWorkspaceFiles` | inteiro | Máximo de arquivos `.vs` fechados indexados abaixo das raízes do espaço de trabalho LSP (1–100000). |
| `maxWorkspaceFileBytes` | inteiro | Limite de tamanho por arquivo na indexação de espaço de trabalho fechado (1024–67108864 bytes). |
| `bindingCatalogPaths` | array de strings | Arquivos ordenados de catálogos de vinculação do host. Os catálogos são mesclados e definições duplicadas são rejeitadas. |
| `predefinedMacros` | array de objetos | Macros de função no estilo do host com `name`, `parameters`, `variadic`, `body` e `sourceName` opcional. |

Caminhos e definições de macros devem corresponder à invocação da CLI usada para o mesmo projeto. `bindingCatalogPaths` é verificado quando o servidor inicia e novamente quando os arquivos mudam. Um catálogo alterado é recarregado e todos os documentos abertos são reanalisados; um catálogo não registra callbacks de tempo de execução por conta própria.

A resposta de `initialize` também contém `serverInfo` com o nome do servidor, versão gerada do produto, plataforma do host e capacidade JIT. Esses campos descrevem a distribuição em execução; os clientes podem exibi-los, mas não devem fixar uma versão específica nem inferir semântica da linguagem a partir da plataforma ou do valor JIT.

## Capacidades anunciadas

O servidor anuncia as seguintes capacidades LSP:

| Capacidade | Contrato |
| --- | --- |
| Sincronização de texto | Notificações de abertura/fechamento, alterações incrementais e notificações de salvamento com texto. |
| Conclusão | Caracteres gatilho `.`, `:` e `@`; itens de conclusão incluem documentação resolvida quando disponível. A resolução a preserva e promove `detail` para Markdown apenas quando a documentação está ausente. |
| Hover | Detalhe de símbolo resolvido e documentação contígua do código-fonte ou do host. Tags `@param` e `@return(s)` no código-fonte usam rótulos localizados. |
| Definição e declaração | Requisições de definição e declaração resolvem para localizações de declaração do VeroScript. |
| Definição de tipo | Navega para uma declaração correspondente de classe, struct, interface, enum ou alias de tipo, com recuperação para buffers incompletos. |
| Implementação | Encontra tipos derivados concretos e sobrescritas correspondentes de interface/virtuais; não redireciona implementação para definição. |
| Símbolos de documento | Símbolos aninhados, incluindo namespaces de usuário e padrão. |
| Intervalos de seleção | Intervalos pai de token, linha e documento inteiro. |
| Links de documento | Resolve destinos entre aspas de `import` e `#include` por meio de caminhos de busca de módulos e documentos abertos. |
| Intervalos de recolhimento | Intervalos de recolhimento seguros para o analisador léxico para blocos, comentários contíguos e grupos de importação. |
| Tokens semânticos | Tokens completos e atualizações delta completas; requisições de intervalo não são anunciadas. |
| Ajuda de assinatura | Caracteres gatilho `(` e `,`. |
| Referências e destaques | Referências no espaço de trabalho mais destaques de documento sensíveis a leitura/escrita. |
| Renomeação | `prepareRename` é suportado antes de `rename`. |
| Formatação | Formatação de documento inteiro, de intervalo expandido por linha e local ao digitar após `;`, `}` ou uma quebra de linha. |
| Ações de código | `source.formatDocument`, remoção segura de importações duplicadas `source.organizeImports` e `refactor.rewrite` para implementações geradas de métodos; `codeAction/resolve` é suportado. |
| Símbolos do espaço de trabalho | Correspondência sem distinção de maiúsculas/minúsculas em buffers abertos, raízes configuradas do espaço de trabalho e símbolos disponíveis do host/suaves. |

## Superfície de métodos do protocolo

O servidor aceita estas mensagens de ciclo de vida e sincronização:

- `initialize`, `initialized`, `shutdown` e `exit`;
- `textDocument/didOpen`, `textDocument/didChange`, `textDocument/didSave` e `textDocument/didClose`;
- `workspace/didChangeConfiguration`, `workspace/didChangeWorkspaceFolders` e `workspace/didChangeWatchedFiles`; e
- `$/cancelRequest` para cancelar uma requisição pendente.

Os métodos de requisição de recursos são:

- `textDocument/completion` e `completionItem/resolve`;
- `textDocument/hover`, `textDocument/definition`, `textDocument/declaration`, `textDocument/typeDefinition` e `textDocument/implementation`;
- `textDocument/prepareTypeHierarchy`, `typeHierarchy/supertypes` e `typeHierarchy/subtypes`;
- `textDocument/documentSymbol`, `textDocument/selectionRange`, `textDocument/documentLink` e `textDocument/foldingRange`;
- `textDocument/semanticTokens/full` e `textDocument/semanticTokens/full/delta`;
- `textDocument/signatureHelp`, `textDocument/references` e `textDocument/documentHighlight`;
- `textDocument/prepareRename` e `textDocument/rename`;
- `textDocument/formatting`, `textDocument/rangeFormatting`, `textDocument/onTypeFormatting`, `textDocument/codeAction` e `codeAction/resolve`; e
- `workspace/symbol` e `workspaceSymbol/resolve`.

## Sincronização de documentos

O servidor usa sincronização incremental LSP (`textDocumentSync.change = 2`). Cada alteração é aplicada à sobreposição atual em memória na ordem enviada pelo cliente. O servidor aceita alterações de texto completo bem como alterações por intervalo. Posições de linha e caractere LSP são baseadas em 0 e usam unidades de código UTF-16.

As versões de documento são monotônicas dentro de cada ciclo de vida aberto de uma URI. Um `didChange` cuja versão não seja mais recente que a última versão aceita é ignorado, o que impede que mensagens atrasadas do editor substituam texto mais recente. `didSave` pode incluir o texto completo e atualiza a sobreposição antes de os diagnósticos serem publicados. `didClose` remove a sobreposição e limpa diagnósticos publicados anteriormente para essa URI.

Buffers abertos substituem arquivos em disco durante a resolução de importações. Isso significa que um módulo importado pode ser analisado em relação ao seu conteúdo atual no editor mesmo antes de ser salvo.

`initialize.workspaceFolders` (ou `rootUri`) estabelece raízes explícitas de índice de arquivos fechados. `workspace/didChangeConfiguration` aplica as novas configurações do espaço de trabalho e reanalisa documentos abertos. `workspace/didChangeWorkspaceFolders` adiciona e remove essas raízes antes de reanalisar documentos abertos. Uma notificação `workspace/didChangeWatchedFiles` invalida o índice de símbolos do espaço de trabalho e reanalisa documentos abertos para que alterações em disco se tornem visíveis.

## Diagnósticos e recursos de linguagem

Após `didOpen`, um `didChange` aceito, `didSave` ou alteração de configuração do espaço de trabalho, o servidor publica `textDocument/publishDiagnostics`. Diagnósticos são agrupados por arquivo de código-fonte, incluindo arquivos importados relatados pelo analisador. Quando um arquivo fica limpo, o servidor publica um array de diagnósticos vazio para que marcadores obsoletos do editor desapareçam. Cada diagnóstico inclui sua severidade LSP, mensagem, código estável quando disponível e `source: "veroscript"`.

Os resultados das consultas seguem o modelo da linguagem em vez da capitalização do identificador:

- A conclusão agrupa sobrecargas chamáveis com o mesmo nome visível em um único item e lista cada assinatura voltada ao código-fonte em uma linha de detalhe separada. Em um contexto de chamada, um chamável sobrecarregado usa uma parada de argumento vazia, como `Select(${0})`, em vez de adivinhar os parâmetros de qual sobrecarga inserir. Um chamável não sobrecarregado pode incluir um snippet LSP como `Helper(${1:count}, ${2:name})`; conclusões de tipos genéricos podem incluir snippets como `HostPair<${1}, ${2}>`. Se `<` vier após o intervalo de substituição, com espaços ou tabulações opcionais, o servidor omite o snippet genérico e insere apenas o nome do tipo, evitando um segundo `<`. A conclusão chamável omite seu snippet quando um `(` de abertura já segue o alvo, evitando duplicar a sintaxe de chamada. Texto de snippet é enviado somente quando o cliente anuncia `textDocument.completion.completionItem.snippetSupport`; caso contrário, a inserção recorre a texto simples. Com suporte a snippets, funções variádicas de formatação do host usam uma parada de argumento vazia em contextos de chamada, por exemplo `print(${0})`, em vez de marcadores de posição derivados do detalhe combinado de sobrecargas. Sem suporte a snippets, apenas o nome da função é inserido. Catálogos do host e builtins suaves participam da conclusão.
- Em uma posição em branco ou de prefixo de identificador válida em um corpo de classe ou struct, a conclusão pode gerar declarações para membros virtuais herdados acessíveis que não sejam finais e ainda não tenham sido implementados, além de métodos de interface elegíveis, incluindo requisitos não implementados e padrões virtuais sobrescrevíveis. Assinaturas genéricas são especializadas para o tipo derivado. Aceitar um candidato insere um esqueleto de método com um corpo editável `throw 0;`; implementações puras de interface não adicionam `override`. Em uma posição de cursor em branco, os mesmos candidatos ficam disponíveis como ações de código `refactor.rewrite`. Clientes sem suporte a snippets recebem texto simples de método.
- Uma conclusão de um namespace qualificado mantém seu nome folha em `label` e usa um snippet chamável ou de tipo genérico disponível em `insertText` (e `textEdit.newText` quando presente) quando o cliente anuncia suporte; caso contrário, insere o nome folha como texto simples. Seu contêiner fica em `labelDetails.description` padrão. Os metadados opcionais `$valencePresentation` fornecem ao Valence texto renderizado de rótulo/declaração e intervalos semânticos UTF-16; outros clientes LSP podem ignorá-los. Eles nunca alteram filtragem, ordem de classificação ou o texto inserido.
- A conclusão de segmento de namespace mantém a folha em `label` e `filterText`. Em um ponto de expressão ou instrução, aceitar um namespace insere `::` a menos que um separador já siga o intervalo de substituição; destinos `using namespace` inserem apenas a folha.
- A conclusão ordena a qualidade da correspondência textual antes da prioridade contextual: correspondências exatas, exatas sem distinção de maiúsculas/minúsculas, de prefixo, de limite de palavra/camel-case, contidas e, por fim, subsequência. Seu `sortText` carrega essa ordem completa. O primeiro item é marcado como `preselect` somente quando seu nível exato, exato sem distinção de maiúsculas/minúsculas ou de prefixo é estritamente melhor que todos os demais itens retornados.
- Palavras primitivas e de contêiner são tipos integrados. Uma grafia primitiva permanece um `keyword` em conclusão, hover e tokens semânticos; uma grafia de contêiner é um `type`/alias de tipo. Ambas fornecem detalhes localizados no hover, não têm definição no código-fonte e não podem ser renomeadas.
- `completionItem/resolve` mantém o item de conclusão original e preserva a documentação fornecida. Se a documentação estiver ausente mas `detail` estiver presente, a resolução expõe `detail` como documentação Markdown.
- O hover lê comentários contíguos antes de declarações no código-fonte. Itens de conclusão para macros de pré-processador definidas no código-fonte podem carregar seu comentário anterior; a documentação de conclusão do host vem de metadados de vinculação. O hover formata tags `@param`, `@return` e `@returns` do código-fonte com rótulos localizados.
- Hover, definição, definição de tipo, referências, renomeação e tokens semânticos tratam cada segmento de namespace confirmado como um namespace. Isso inclui namespaces de usuário aninhados e a árvore reservada `std::`. Entrada incompleta é tratada como um estado do editor; o hover pode usar o último snapshot estruturalmente utilizável quando o token atual não mudou.
- `textDocument/declaration` é compatível com a busca de definição porque o VeroScript não possui um alvo separado de declaração antecipada neste protocolo.
- `textDocument/implementation` retorna tipos derivados e sobrescritas correspondentes de interface ou membros virtuais; apenas membros virtuais não finais, override ou abstratos com assinaturas de parâmetros e const correspondentes se qualificam. Correspondências ambíguas de nomes de tipos são omitidas, e a requisição não se passa por uma busca de definição.
- `textDocument/prepareRename` valida o símbolo e retorna seu intervalo exato e marcador de posição. Namespaces de usuário podem ser renomeados junto com seus usos qualificados. Namespaces da biblioteca padrão são somente leitura e retornam um erro de renomeação.
- A busca de definição de tipo prefere navegação semântica e pode recuperar uma declaração de tipo correspondente a partir de uma estrutura tolerante a falhas de análise sintática ou de um cabeçalho de declaração incompleto.
- Intervalos de seleção aninham-se do token sob o cursor até sua linha e, em seguida, até o documento inteiro.
- Links de documento reconhecem caminhos de módulo entre aspas após `import` ou `#include` (incluindo um prefixo opcional `export`). Eles usam o resolvedor de módulos do núcleo, incluindo o diretório atual, caminhos de busca configurados, raízes da biblioteca padrão e documentos abertos não salvos. Destinos não resolvidos mantêm um link local.
- O delta de tokens semânticos retorna uma carga útil de dados completa quando o resultado anterior é desconhecido ou obsoleto. Quando o identificador de resultado corresponde, ele retorna a menor edição contígua de fluxo de inteiros (ou uma lista de edições vazia) e um novo identificador de resultado.
- A legenda completa de tokens semânticos é `namespace`, `type`, `class`, `enum`, `interface`, `struct`, `variable`, `property`, `enumMember`, `function`, `method`, `macro`, `keyword`, `decorator`, `decoratorArgument`, `constant`, `label`, `string`, `number`, `comment` e `preprocessor`. Uma linha de base léxica também classifica palavras de linguagem/tipo, cabeçalhos de diretivas e nomes de macros. Ela cobre cada linha física válida sem sobrepor intervalos LSP e permanece disponível enquanto a análise de declarações se recupera de entrada incompleta.
- A conclusão e navegação de membros seguem as regras estritas de `.` / `::`: `obj.` oferece membros de instância e membros estáticos acessíveis por instância; `Type::` oferece membros estáticos, tipos aninhados, valores de enum e métodos qualificados elegíveis; `obj.Ancestor::` oferece métodos de instância de ancestrais diretamente chamáveis; e `Super::` oferece campos e métodos acessíveis da base imediata. Conclusão, hover, ajuda de assinatura, estrutura, definição, referências e renomeação também reconhecem declarações `concept`, abreviações `template<Concept T>`, cláusulas finais `requires (...)` e assinaturas de referência `const` em dois níveis (`T&`, `T const&`, `const T&`, `const T const&`).
- A formatação de intervalo expande com segurança uma seleção para linhas físicas completas e preserva a indentação do bloco envolvente. A formatação preserva o espaçamento literal de tokens para argumentos de macro participantes de stringificação `#` (`TOOL-02`). A formatação de documento completo, de intervalo e ao digitar respeita `insertSpaces`: `insertSpaces=false` emite uma tabulação por nível; caso contrário, `tabSize` define os espaços por nível, limitado a 16 e assumindo quatro quando ausente ou inválido. A formatação ao digitar aplica a mesma edição local segura por linha após `;`, `}` ou uma quebra de linha.
- Uma requisição de ação de código retorna `source.formatDocument`, a menos que `context.only` a exclua. Também retorna `source.organizeImports` somente quando linhas de importação duplicadas exatas podem ser identificadas e removidas com segurança; essa ação remove apenas essas duplicatas.
- Em uma posição de cursor em branco em um corpo de classe ou struct, uma requisição de ação de código também pode retornar ações `refactor.rewrite` para as mesmas implementações geradas de métodos oferecidas pela conclusão. `context.only` pode filtrar essas ações por `refactor` ou `refactor.rewrite`.
- Consultas de símbolos do espaço de trabalho não diferenciam maiúsculas/minúsculas e dividem por espaços em branco. Elas correspondem a nomes de símbolos, nomes qualificados, contêineres, detalhes e rótulos de arquivos; tanto `::` quanto o separador legado `.` são aceitos. Correspondências exatas e de prefixo classificam-se à frente de correspondências difusas de subsequência. Cada item carrega um `data.veroscriptSymbolId` estável; `workspaceSymbol/resolve` atualiza seus campos de detalhe e contêiner e preserva o item original quando o ID é desconhecido.
- Símbolos de documento e símbolos do espaço de trabalho expõem contêineres de namespace. A mesma identidade de declaração é retornada uma vez mesmo se observada por meio de múltiplos caminhos importados. Entradas de catálogo do host sem arquivo de código-fonte usam a URI `veroscript:host-bindings` e um intervalo zero.

Quando uma requisição não tem resultado aplicável, o servidor retorna o resultado LSP nulo ou vazio apropriado para esse método. Métodos não suportados retornam JSON-RPC `-32601`; parâmetros malformados retornam `-32602` quando o método exige um documento ou posição específicos.

## Localização

O servidor usa a mesma política de localização que a CLI e o tempo de execução. O idioma em `initialize.locale` altera a apresentação de diagnósticos e de tooling, não a semântica do script nem a resolução de símbolos. IDs/códigos de mensagem permanecem o limite de integração estável; clientes não devem ramificar com base no texto traduzido da mensagem. Arquivos ou chaves traduzidos ausentes recorrem ao catálogo `en-US`.

## Referências relacionadas

- [Módulo Tooling](index.md) para a superfície de consulta e espaço de trabalho em C++.
- [Referência da CLI](../../../../../VeroScriptCli/Resources/Docs/User/pt-BR/index.md) para opções de compilação, argumentos de script e comandos de pacotes.
- [Vinculações de host e catálogos de vinculação](../../../../../Extensions/Language/Cpp/Resources/Docs/User/pt-BR/bindings.md) para campos de catálogo, validação e registro em tempo de execução.
- [Depuração](debugging.md) para o transporte separado DAP.

## Códigos-fonte de módulos fornecidos pelo host

O servidor de linguagem autônomo do Runtime usa os pacotes instalados para cada arquivo aberto. Ele procura o projeto mais próximo dentro da pasta do espaço de trabalho que o contém. Se o arquivo pertencer a várias pastas, ele usa a pasta mais específica. Arquivos fora do espaço de trabalho, incluindo arquivos abertos com uma lista vazia de pastas do espaço de trabalho, iniciam a descoberta a partir de seu próprio diretório. Quando nenhum projeto é selecionado, o servidor pode usar o ambiente de componente atual do Runtime ou SDK.

Para um projeto acima do limite do espaço de trabalho, defina `initializationOptions.veroscript.packageEnvironmentPath` para seu diretório. Caminhos relativos começam no diretório de inicialização do servidor. Defina `packageComponentRoot` como `true` para selecionar em vez disso um componente verificado do Runtime ou SDK. Um host que fornece um ambiente de módulo resolvido por meio da API de Tooling mantém esse ambiente durante sua conexão.

A análise de pacotes usa módulos públicos instalados e catálogos de vinculação e relê o ambiente após alterações de estado de pacotes. Execute o gerenciador de pacotes explicitamente para instalar dependências ou recuperar uma transação pendente. O servidor registra o projeto afetado e o código de diagnóstico do gerenciador de pacotes quando seu ambiente não pode ser usado.

Códigos-fonte em disco usam URIs de arquivo. Clientes que suportam códigos-fonte dinâmicos de módulos definem `capabilities.experimental.veroscriptModuleEnvironment.dynamicModuleSources` como `true` na inicialização. Se o servidor anunciar a mesma capacidade, passe toda a URI `veroscript-module:` retornada no campo `uri` de uma requisição `veroscript/moduleSource`. A URI identifica o projeto, a geração instalada e o snapshot de compilação. A resposta fornece texto somente leitura e ecoa a identidade correspondente. Se o snapshot expirou, o servidor retorna `-32801` para que o cliente possa solicitar ao usuário que navegue novamente. Ambientes fixos fornecidos pelo host continuam anunciando sua impressão digital de inicialização e retornam `null` para códigos-fonte indisponíveis.

Para uma declaração de tipo comum em uma biblioteca compilada, o servidor pode abrir o texto pré-processado retido em uma visualização somente leitura. A resposta de `veroscript/moduleSource` para essa visualização inclui `sourceView: "preprocessed"`. O servidor omite localizações quando não pode verificar o texto do código-fonte ou as coordenadas correspondentes.

<a id="rename-line-endings"></a>

## Quebras de linha para renomeação

Tanto `textDocument/prepareRename` quanto `textDocument/rename` rejeitam um CR isolado. Se um documento afetado pela renomeação contiver um, o servidor não retorna edições. Converta os documentos afetados para LF ou CRLF e tente novamente.

<!-- docs-navigation -->

---

[Documentação de usuário](index.md) · [VeroScript](../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../en-US/lsp.md) · [de-DE](../de-DE/lsp.md) · [es-ES](../es-ES/lsp.md) · [fr-FR](../fr-FR/lsp.md) · [it-IT](../it-IT/lsp.md) · [ja-JP](../ja-JP/lsp.md) · [ko-KR](../ko-KR/lsp.md) · [pt-BR](lsp.md) · [ru-RU](../ru-RU/lsp.md) · [zh-CN](../zh-CN/lsp.md) · [zh-TW](../zh-TW/lsp.md)
