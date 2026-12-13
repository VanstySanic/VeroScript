# Processamento de compilação e metadados de código-fonte

O Core fornece processadores nativos de compilação por meio de `VeroScriptCompileProcessing.h`. Os processadores transformam código-fonte, geram tipos e membros, substituem declarações ou corpos e anexam anotações e comentários. O código gerado segue as verificações comuns de visibilidade, genéricos e tipos. Regras de negócio pertencem à extensão.

## Registro e tempo de vida

Registre entradas `FCompileProcessorDesc` em `FCompileProcessorRegistry`, chame `Freeze()` e forneça o registro por meio de `FCompileOptions::CompileProcessing.Registry`. Cada entrada declara identidade, versão, chave de configuração, ordem, fases, inscrições, operações permitidas e uma fábrica. Cada tarefa de compilação cria suas próprias instâncias de processador; uma instância persiste durante as fases dessa tarefa. Contextos de callback e visualizações de AST são emprestados apenas durante o callback. Capture um proprietário compartilhado na fábrica quando código nativo ou configuração precisar de uma concessão de tempo de vida.

Inscrições correspondentes invocam cada processador uma vez por evento. Os processadores são executados na ordem de `Order` e, em seguida, `ProcessorId`. A ordenação não torna legais operações conflitantes. Anotações desconhecidas permanecem metadados comuns. `FAnnotationProcessorRegistry` usa o mesmo pipeline transacional: métodos são adicionados em `Members` e padrões são concluídos em `Bodies` após a vinculação das implementações do usuário.

## Fases e operações

| Fase | Entrada e operações |
| --- | --- |
| RawSource | Texto original; `EditSource` pode traduzir sintaxe personalizada ou importações |
| ActiveSource | Texto pré-processado; `EditSource` preserva importações e limites de pré-processamento |
| Types | Estruturas de declaração; adicionar ou substituir tipos, interfaces, enums e aliases |
| Members | Tipos registrados; adicionar ou substituir membros, funções e globais |
| Bodies | Implementações vinculadas; `CompleteBody`, `ReplaceBody` e `SetMetadata` |

`Types` precede a vinculação de aliases e herança. `Members` precede a vinculação de implementações entre arquivos e a análise sintática adiada de corpos. `Bodies` não pode alterar layout ou assinaturas. Declarações geradas e metadados anexados não acionam processadores recursivamente; fases subsequentes podem consultá-los.

`AddDeclaration` usa `FCompileScope` com módulo, namespace, `OwnerId` de tipo opcional e o `Snapshot` atual; não possui `TargetId`. Substituições identificam um alvo atual e preservam tipo de declaração, nome e aridade genérica. `CompleteBody` preenche um corpo ausente; métodos virtuais puros e declarações excluídas não podem receber corpos, exceto a regra existente da linguagem para destrutores virtuais puros. O núcleo rejeita alvos obsoletos, edições conflitantes e operações pai/filho incompatíveis antes de aplicar um lote.

`FCompileMetadata` distingue coleções omitidas de coleções explicitamente vazias. A substituição preserva documentação de declaração não afetada e remove metadados filhos obsoletos. Intervalos de `EditSource` usam bytes UTF-8; mapeamentos preservam origens e texto gerado não mapeado ancora na origem da operação. `ActiveSource` não pode introduzir diretivas de pré-processamento nem alterar a sequência de importações resolvida.

## Metadados, cache e pacotes

Metadados de código-fonte serializados compartilham caminhos e identificadores repetidos por meio de referências de string locais ao snapshot. Todos os valores, identidades, posições e mapeamentos de código-fonte são retidos; o limite de bytes codificados permanece 64 MiB, com um limite separado de 512 MiB para payloads de string expandidos. O leitor também aceita a forma anterior de metadados em string literal. Impressões digitais de preparação, bytecode e pacotes usam o mesmo codec; recompile o Core e backends nativos correspondentes quando a identidade de implementação mudar.

`VeroScriptSourceMetadata.h` é proprietário de snapshots imutáveis de documentos, declarações, comentários e anotações. Argumentos de anotação retêm flags, tipos escalares, grupos aninhados, duplicatas, texto e intervalos. `RegisterAnnotation` pode registrar documentação sem comportamento executável. Objetos de informação de reflexão expõem anotações, comentários, documentação, declarações e metadados de código-fonte; o acesso a metadados não concede acesso executável de reflexão.

`CommentRetention` seleciona `Full`, `Documentation` ou `NoComments`. Anotações e documentação registrada de forma independente sobrevivem a `NoComments`. `Unavailable` significa que a informação de código-fonte está ausente. Snapshots imutáveis antigos permanecem legíveis após o recarregamento a quente.

`FCompileResult::PreparedProgram` retém as declarações preparadas, origens, operações e impressões digitais de dependência. Revalide com `MatchesHost`, `MatchesProcessing` e `MatchesDependencies`; inclua também código-fonte, sobreposições, macros, importações e opções normais de compilação na chave de cache do host. Processadores não armazenáveis em cache não devem reutilizar resultados preparados entre tarefas. A preparação direta de AST não pode recriar transformações de código-fonte nem clonar estado de processador.

Pacotes genéricos abertos salvam templates transformados, operações e metadados do produtor. Consumidores reproduzem `Types`, `Members` e `Bodies` sem carregar os processadores produtores. Código fechado usa bytecode do pacote; substituição genérica continua sendo substituição comum da linguagem. Regenere artefatos de desenvolvimento mais antigos quando o contrato mudar.

O cancelamento é cooperativo. Processadores verificam `CheckCancelled` durante trabalho longo; `ReadDependency` registra recursos presentes e ausentes. O Core limita eventos, operações, texto gerado e metadados. Callbacks nativos bloqueantes exigem cooperação do host. Interop, ferramentas e AOT devem consumir o mesmo resultado preparado; o JIT executa seu código de negócio compilado.

Exemplos: [processadores nativos](../../../Examples/CompileProcessing/main.cpp), [extensões de script](script-compile-extensions.md).

## Correspondência de nomes de anotações

Use `FAnnotationDefinition::CaseSensitive = false`, o último argumento de `FHostBindingRegistry::RegisterAnnotation` ou em script `annotation_definition.case_sensitive = false` para habilitar por definição. O JSON do catálogo de vinculações usa `caseSensitive`; C Interop usa `VS_INTEROP_ANNOTATION_NAME_IGNORE_CASE` em `name_flags`, C# usa `CaseSensitive` e Python usa `case_sensitive`. Descritores de extensão nativa carregam a mesma política. A dobra de maiúsculas/minúsculas (*case folding*) é ASCII e independente de locale. Registros ativos cujos nomes aceitos se sobrepõem são rejeitados, incluindo variantes de grafia diferentes quando qualquer um dos registros ignora maiúsculas/minúsculas. A identidade da definição e todas as impressões digitais de processamento/ambiente incluem a política; bytecode e bibliotecas preservam a definição do produtor, incluindo templates genéricos abertos. Um registro do consumidor não altera a política de uma anotação já compilada. Recompile artefatos de desenvolvimento após uma alteração no contrato de metadados.

## Propriedade de integração

`FCompileResult::PreparedProgram` é o resultado de preparação compartilhado. A Session C++ expõe `SetCompileProcessing`; hosts de geração de código passam `FCodegenOptions::CompileProcessing`; opções de análise e protocolo do Tooling carregam a mesma configuração. Hosts nativos Interop podem criar um serviço de processamento opaco por meio de `CreateCompileProcessingService` em `VeroScriptInteropCompileProcessing.h`. Esses são pontos de integração existentes, não um plano futuro apenas do Core.

Forneça registros e proprietários nativos explicitamente. Uma CLI simples não descobre fábricas arbitrárias de processadores nativos automaticamente; extensões de script e módulos nativos explicitamente selecionados usam seus caminhos de carregador configurados. Consumidores não devem reexecutar processadores para um programa já preparado nem recriar declarações analisando comentários. O JIT executa o código de negócio resultante. A aceitação de plataforma e aplicação permanece uma responsabilidade separada.


## Declarações com escopo e geração de blocos

Visualizações de declaração incluem `ScopeId`, `ParentScopeId`, `bLocal`, `bNested` e seu proprietário semântico. `FCompileProcessingContext::Blocks` é uma visualização emprestada e somente leitura de âncoras de bloco/instrução válida durante o callback. Adicione tipos locais ou aliases em `Types` usando `FCompileScope::ScopeId` e `InsertionBeforeId`; use a âncora final do bloco para um bloco vazio ou anexação ao final. Os campos de módulo e proprietário mantêm seu significado existente.

Processadores de script usam `context.blocks()` e `context.block_scope(scope_id, before_id)`. Registros de bloco e âncora expõem métodos getters (`scope_id()`, `statements()`, `id()`, `range()`); intervalos de código-fonte mantêm seus campos de valor normais. Não construa registros de escopo nem deslocamentos arbitrários para contornar a validação de snapshot.

A ordem em uma âncora compartilhada é determinística. Uma declaração fica visível a partir de seu ponto de inserção. Substituir um corpo/declaração envolvente entra em conflito com operações em suas âncoras antigas. Completar/substituir um corpo reconstrói seu catálogo de declarações locais. Descendentes gerados passam por verificações normais sem outra rodada de processadores; instanciação genérica substitui declarações preparadas sem reexecutar processadores. Identidades de escopo, operações geradas, catálogos filhos e propriedade trafegam por VSBC e bibliotecas. Recompile artefatos de desenvolvimento quando a identidade de layout mudar.

## Lotes de anexação de declarações e referências de proprietário

Em `Private/Processing/VeroScriptDeclarationProcessing.cpp`, o caminho `DeclarationAppendsOnly` da fase `Members` exige que toda operação seja `AddDeclaration`, com `TargetId` e `ScopeId` vazios. Ele permite auxiliares no nível de namespace sem `OwnerId` intercalados com membros de proprietários class/struct/interface já presentes no snapshot de declarações validado. Isso não relaxa verificações de fase, snapshot, módulo gravável ou conflito, nem transforma um proprietário recém-gerado em alvo no snapshot antigo.

`ReuseOwners` toma emprestado esse snapshot apenas enquanto os endereços de armazenamento de `P.Classes`, `P.Structs` e `P.Interfaces` permanecem inalterados. Um corpo auxiliar gerado pode anexar tipos locais e fazer esses contêineres crescerem; após mudanças de armazenamento, reconstrua referências com `Collect(P)`. Não retenha ponteiros de declaração/AST através desse crescimento. Revise auxiliares de namespace e membros misturados, proprietários genéricos, chamadas virtuais/de interface e declarações locais; `FInterleavedAppendGenerator` em `Private/Tests/VeroScriptCompileProcessingTests.cpp` fornece cenários de código-fonte. Sua presença não constitui um resultado de teste.

<!-- docs-navigation -->

---

[Documentação do desenvolvedor](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/pt-BR/index.md)

Idioma: [en-US](../en-US/compile-processing.md) · [de-DE](../de-DE/compile-processing.md) · [es-ES](../es-ES/compile-processing.md) · [fr-FR](../fr-FR/compile-processing.md) · [it-IT](../it-IT/compile-processing.md) · [ja-JP](../ja-JP/compile-processing.md) · [ko-KR](../ko-KR/compile-processing.md) · [pt-BR](compile-processing.md) · [ru-RU](../ru-RU/compile-processing.md) · [zh-CN](../zh-CN/compile-processing.md) · [zh-TW](../zh-TW/compile-processing.md)
