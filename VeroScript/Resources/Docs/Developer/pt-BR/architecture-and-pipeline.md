# Arquitetura do núcleo e pipeline de compilação

[Backends de VM substituíveis](vm-backends.md)

O bytecode usa o identificador fixo `VSBC` e um formato versionado de forma independente. Recompile artefatos de compilações de desenvolvimento anteriores com ferramentas correspondentes.

O núcleo é proprietário da implementação da linguagem e é a raiz de dependência para os adaptadores nativos. Suas áreas públicas abrangem analisador léxico, analisador sintático, AST, pré-processador, compilador, bytecode, VM, geração de código, JIT, carregamento de módulos, pacotes, depuração, vinculação de host, reflexão, serialização, concorrência, mutação e seleção de locale.

## Pipeline

A implementação resolve arquivos de código-fonte, sobreposições (*overlays*), importações e entradas de pacote; tokeniza e pré-processa preservando localizações de código-fonte; analisa sintaticamente a AST pública; realiza análise semântica e verificações de tipo/genérico/visibilidade; emite bytecode e metadados de depuração; vincula informações de módulo/pacote; e, em seguida, executa por meio da VM ou de uma política JIT selecionada.

Cada estágio retorna diagnósticos estruturados. Um consumidor não deve inferir sucesso a partir de uma mensagem de fluxo ou de um objeto de bytecode parcialmente preenchido.

`VeroScriptCompile::InspectFile` e `InspectSource` usam o mesmo carregador e a mesma preparação que a compilação. O modo padrão `Declarations` para após a vinculação de declarações, processadores de compilação e avaliação obrigatória de constantes. `GetDeclarations()` expõe as declarações preparadas. `FullCompile` continua para a validação de corpos de função e geração de bytecode usando o mesmo programa preparado. Ambos os modos retornam diagnósticos, caminhos de módulos carregados e mapas de linhas de pré-processamento. `bTrackInputSnapshot` registra os arquivos físicos lidos e candidatos de importação. Compare o plano de build e as opções de compilação antes de usar `InputSnapshot->AreInputsCurrent()` para decidir se reutiliza um resultado.

## Grafo de módulos e entradas do carregador

`VeroScriptModuleLoader` resolve o módulo principal, importações comuns, importações implícitas, módulos da biblioteca padrão e grafos de módulos de pacote/template antes de mesclar o programa. Caminhos de importação e raízes da biblioteca padrão são normalizados e desduplicados. Sobreposições de código-fonte substituem leituras em disco por caminho normalizado, o que permite que um editor ou host Web compile um grafo em memória sem gravar arquivos.

Definições `-D` do pré-processador e macros predefinidas estruturadas são normalizadas antes de afetarem a impressão digital do código-fonte. Nomes de tipos de host são fornecidos antes da análise sintática para que declarações como `Counter c = Counter(1);` sejam classificadas com o catálogo de vinculações do host. Políticas de importação circular e de acesso em todo o projeto são configurações explícitas do carregador, não estado global oculto do compilador.

Quando uma raiz de biblioteca padrão ou recurso de módulo é introduzido, o carregador pode mesclar uma árvore `localization/` irmã. A mesclagem de locale é chaveada por IDs canônicos de catálogo e retém o fallback `en-US`; um pacote de recursos deve, portanto, implantar seus diretórios de biblioteca padrão e de localização juntos.

## Limite público/privado

`Public/` contém cabeçalhos suportados. `Private/` contém compilador, analisador sintático, VM, JIT e estruturas de dados internas. Os testes de cabeçalhos públicos garantem que cabeçalhos instalados não dependam de arquivos privados ausentes. Ferramentas externas e adaptadores usam contratos públicos. Alvos na árvore de código-fonte que precisam da AST do compilador ou de detalhes internos do runtime devem receber um caminho de inclusão privado explicitamente no CMake e são tratados como dependências amigas revisadas, nunca como consumidores do SDK.

## Declarações estáticas, genéricos e capturas

Campos estáticos são registrados como globais pertencentes ao módulo e inicializados durante a inicialização do módulo. Um acesso estático pode usar um receptor de tipo ou um receptor de objeto avaliado; este último ainda avalia o receptor quanto a efeitos colaterais antes de ler a global de suporte. Instanciações de tipos genéricos substituem o tipo do campo e registram seu armazenamento estático de forma independente.

O compilador registra capturas de lambda e restrições genéricas na AST e leva suas localizações de código-fonte para diagnósticos de bytecode. Restrições de tipo estático, validade de captura, restrições de argumento de tipo e regras de herança são semântica do compilador. Um frontend, emissor AOT ou consumidor de ferramentas deve usar a identidade de declaração registrada e não reconstruir essas regras a partir de nomes de exibição.

## Controle de análise com escopo e metadados de dependência

`FAnalysisControlScope` é proprietário de callbacks de cancelamento e criação de perfil (*profiling*) para análise síncrona na thread chamadora. Escopos aninhados restauram o controle anterior; capturas de callback devem permanecer válidas durante todo o escopo e cada `FAnalysisStage` deve terminar antes de seu escopo de controle. `CheckAnalysisCancellation()` lança `FAnalysisCancelled` quando o predicado retorna verdadeiro. Isso é separado de diagnósticos de sintaxe e não cancela a execução da VM. Um analisador léxico cancelado pode ser tokenizado novamente sem reter um fluxo parcial.

`FAnalysisStage` relata milissegundos decorridos nessa mesma thread; seu nome deve sobreviver ao estágio. Exceções de observadores são ignoradas para que não possam substituir exceções de cancelamento ou do analisador durante o desenrolamento. Tempos de estágios aninhados se sobrepõem e não devem ser somados como trabalho independente.

`VeroScriptModuleLoader::GetLoadedFileStamps()` expõe o horário de modificação e o tamanho capturados antes de leituras físicas de código-fonte ou pacote. Entradas em memória e sobreposições não têm carimbo de disco. A referência retornada é válida até o próximo carregamento ou destruição do carregador. Consumidores de cache rejeitam `bValid == false` e verificam novamente metadados em disco antes de reutilizar uma AST, incluindo alterações durante a análise sintática. Esses carimbos são verificações de metadados, não hashes de bytes; versões de documento, opções e sobreposições exigem sua própria invalidação.

## Comprimentos e índices

Comprimentos de coleções e índices lineares usam `int64`. O armazenamento nativo permanece `size_t`; conversões verificam tanto o intervalo do script quanto o intervalo da plataforma antes do estreitamento. Contêineres C# mantêm os limites do CLR. A assinatura mágica de layout de bytecode é `0x43425356` (`VSBC`) para essa semântica. Bytecode em cache anterior com resultados de comprimento de 32 bits deve ser recompilado a partir do código-fonte. Recompile hosts C++ e saídas AOT geradas com os cabeçalhos e a biblioteca padrão atualizados.

## Seleção de backend

<a id="core-vm-ownership"></a>

O Core é proprietário dos programas, valores, quadros lógicos, operações de linguagem, governança e despacho. O interpretador completo de bytecode pertence a `VeroScriptBytecodeVm` em `Modules/Execution/VeroScriptBytecodeVm`. Seu ID de backend é `vs-bytecode`; seu nome de pacote é `vs-bytecode-vm`. O Core puro não seleciona implicitamente nem uma VM nem um JIT. O Runtime monta explicitamente a biblioteca dinâmica oficial em `Vm/`; produtos estáticos Interop, Web e móveis injetam explicitamente sua VM. JIT: `Modules/Execution/VeroScriptAsmJit`; Core: `Private/JitSupport`.

## Macros públicas

Consulte [Pré-processador — Macros públicas](../../User/pt-BR/language-basics/preprocessor.md#exported-macro-contract).

`VSBC` também anexa a tabela validada de macros públicas. Caches de código-fonte e bibliotecas `.vslib` a retêm; `.vsapp` grava uma tabela vazia. Recompile pacotes binários antigos bem como caches de bytecode. O pré-processamento de módulos pausa em caminhos de importação emitidos e retoma após a interface de destino estar pronta; a preparação de módulos usa uma pilha limitada em heap.

## Processamento de anotações em tempo de compilação

Um registro congelado de processadores nativos é passado via `FCompileOptions.AnnotationProcessing`, Engine/Session C++, Tooling ou `FCodegenOptions`. `@Name` simples equivale a `@Name()`; flags ordenadas, argumentos escalares nomeados e grupos aninhados são preservados. Anotações desconhecidas permanecem metadados. Um estágio de declaração vincula definições de código-fonte antes de adicionar corpos de método e métodos auxiliares; verificação comum, despacho virtual e substituição genérica são então aplicados. Definições entre arquivos exigem que tanto o módulo de declaração quanto o de implementação estejam carregados. Membros gerados e templates abertos sobrevivem à exportação de pacote sem o processador produtor. O Tooling expõe `GeneratedDocuments` somente leitura; ferramentas de embarque devem exibir esses documentos virtuais. Processadores nativos são registrados pelo host, não carregados automaticamente por ferramentas independentes. C# e Python anexam um handle de serviço nativo por meio de Interop. `VSBC` inclui anotações estruturadas e operações geradas; recompile caches antigos e pacotes binários. O exemplo de integração nativa está em `VeroScript/Resources/Examples/AnnotationProcessing`.

A regressão da CLI cobre duas bibliotecas com especializações de atributos compiladas e saída de aplicação depurada (*stripped*).

## Sobrecargas de host

Consulte [Vinculações de host e catálogos de vinculação — Sobrecargas de host](../../../../../Extensions/Language/Cpp/Resources/Docs/User/pt-BR/bindings.md#host-overload-resolution).

## Serviços compartilhados de templates

`VeroScriptTemplate.h` é proprietário do esquema ordenado de parâmetros de Tipo/Valor, constantes tipadas exatas, avaliação pura limitada, codificação de argumentos e snapshots de declaração/instância. Especializações de propriedade do compilador deixam as ASTs de entrada inalteradas. Padrões vinculam-se em seu contexto de declaração. Chaves de instância incluem argumentos envolventes e próprios; VM, JIT e Core AOT executam o bytecode concreto e os layouts resultantes.

`ModuleMeta::EnumerateTemplateDeclarations` retorna snapshots próprios de declarações abertas sem executar corpos. Snapshots de função e tipo carregam `TemplateInstance`, separando argumentos próprios de argumentos envolventes. Argumentos de tipo usam nomes canônicos de tipo; argumentos de valor usam codificações exatas `@value:` decodificadas por `DecodeTemplateArgument` após remover esse prefixo. Valores nunca passam por `double`. Strings e esquemas de snapshot vivem com seu proprietário retornado; visualizações de callback de processamento permanecem válidas apenas durante o callback.

Visualizações de processamento nativas expõem `TemplateParameters`; em script `declaration_info.template_parameters` expõe os mesmos tipos ordenados, padrões e flags envolventes. Bibliotecas retêm métodos abertos mesmo em proprietários exportados comuns, junto com dependências privadas necessárias e registros de reprodução. O carregamento de aplicações fechadas não executa processadores. Alterações invalidam as identidades internas de layout/build. Recompile consumidores de código-fonte/AST com cabeçalhos e bibliotecas do Core correspondentes. Exportadores independentes de código-fonte diagnosticam templates de método/valor e referências não suportados antes da saída; o Core AOT usa as instâncias concretas selecionadas.

`FTemplateCallTypeQuery` em `VeroScriptTemplateQuery.h` consulta assinaturas em um programa imutável preparado usando inferência do Core, padrões e seleção de sobrecargas. Ele não compila corpos nem executa processadores/chamadas nativas. Chamadores filtram visibilidade e acesso. A grafia de tipo retornada serve para busca, não para exibição ou identidade serializada. O programa e as vinculações devem sobreviver à consulta; cada consulta pertence a uma thread de análise e propaga cancelamento.

## Limites de otimização de runtime

Planos de chamada inteira limitados exigem execução sem depuração, recarregamento a quente ou governança e preservam limites de profundidade de chamada. Argumentos e capturas por valor devem ser `int`. Sondagens falhas de campos inteiros não confirmam escritas e retornam à VM comum, preservando efeitos parciais em erros. Observadores de mutação desabilitam planos de campo. Planos não cruzam gerações de módulo ou programa; caches de módulos emprestados são limpos nos limites de execução. Hashes de BigInt são armazenados em cache atomicamente sob demanda em payloads imutáveis; cópias numéricas ainda criam wrappers distintos e mantêm caminhos de protocolo personalizados.

Bases de host `FScriptObject` usam `GetHostBase()`/`SetHostBase()`. Objetos comuns não alocam nenhum registro auxiliar de host/construção por cópia, e registros copiados desanexam antes da mutação. Recompile consumidores do SDK C++ e backends JIT com cabeçalhos e identidade do Core correspondentes; a ABI C permanece inalterada.

A identidade de tipo de objeto usa `FScriptObject::GetTypeName()`/`SetTypeName()`. Nomes compartilham armazenamento imutável por meio de um cache limitado de nomes e permanecem válidos após a liberação da VM/módulo. Uma referência emprestada de nome expira quando esse objeto altera seu nome de tipo; alterar o nome invalida sua dica de layout em tempo de execução. Caches de assinatura de chamáveis retêm esquemas imutáveis através de reentrada e validam o módulo ativo, geração e assinatura; verificações de argumento, referência e retorno permanecem autoritativas.

## Padrões de campos e preparação de dependências estáticas

`RegisterStaticMethodDeclarations` publica assinaturas chamáveis antes de layouts comuns de campos. Structs/classes/interfaces genéricas fechadas registram armazenamento estático e publicam seus descritores de proprietário e declarações de método antes de `CompileOwnFieldDefaults` vincular padrões por instância. Preserve namespace, contexto de acesso, substituições de tipo/valor e metadados de campo; readquira descritores por índice após callbacks que possam expandir as tabelas. A busca de autotipo no analisador sintático usa identidades léxicas de declaração preservando argumentos envolventes explícitos, qualificação raiz e vinculações de valor.

`FStaticInitializationDeferral` impede que código de inicialização de módulo entre em um buffer de campo por instância. `bStaticFieldInitializationStarted` separa o layout inicial da fase de inicialização estática; `PendingGenericStaticFieldInits` mantém proprietários pendentes até serem necessários. `FlushPendingGenericStaticFieldInitializers(RequiredType)` remove apenas o proprietário solicitado e preserva a ordem não relacionada. O código inicializador é emitido uma vez por global de suporte, em vez de ser incorporado em cada padrão de instância ou emitido novamente a cada leitura estática em tempo de execução.

`Private/Compiler/VeroScriptStaticInitializationDependencies.cpp` prepara dependências a partir do bytecode inicializador desanexado e rebaixado. `PrepareStaticInitializationDependencies` segue chamadas/construtores selecionados, padrões de campo, cópias e destruição local; ele rastreia procedência de chamáveis, capturas e escritas por referência com revisões de estado. Closures armazenadas, alocações retidas, campos anuláveis e contêineres vazios não devem adquirir dependências de destruição/execução apenas por seus tipos declarados. Alvos de callback desconhecidos não constituem um grafo exaustivo de chamadas em tempo de execução, e efeitos colaterais de callbacks nativos não são executados por essa análise.

Compile a expressão consumidora em um buffer temporário, prepare suas dependências e, em seguida, anexe-a com posições de depuração e intervalos de inicialização global correspondentes. Mantenha a inicialização genérica necessária fora de ramificações de curto-circuito e buffers por campo. A análise verifica cancelamento, faz snapshot de descritores antes da preparação recursiva e usa guardas de ativo/revisão em vez de executar código de negócio. Preserve a ordem normal de inicialização não relacionada; não reivindique resolução arbitrária de dependências cíclicas.

Revise padrões de campo chamando declarações estáticas posteriores, autotipos aninhados, aliases, acesso const/por referência, construtores selecionados, escritas em chamáveis/referências, tempos de vida de cópia/destrutor e proprietários não relacionados. Valide os caminhos de Core VM, JIT selecionado e Core AOT separadamente; exportação independente de código-fonte é um contrato diferente. Os cenários de código-fonte estão em `Private/Tests/VeroScriptStaticMemberTests.cpp`, na suíte diferencial de backends e na suíte C++ Core AOT. Sua presença não estabelece um resultado de teste.

## Implementação de conversão decimal

`Shared/Private/VeroScriptFloatParsing.h` compartilha `FromCharsDecimal` entre o analisador sintático e serviços escalares de texto. Detecte suporte a `std::from_chars` de ponto flutuante; o fallback converte diretamente para a largura de destino, limita o prefixo significativo com um dígito pegajoso (*sticky digit*), usa locale numérico C e arredondamento para o mais próximo, e restaura o estado do chamador. Subnormais não zero são válidos; entrada não zero arredondando para zero relata falha de intervalo sem atribuir saída. `ParserDetail::ParseFloatLiteral` retém separadamente a exceção de underflow de double representável para literais `f`. Mantenha distintos os casos de ponto médio, zero negativo, mantissa longa, locale e preservação de falha; a presença de testes no código-fonte não é aceitação de plataforma.

O JSON do catálogo de vinculações do Core e o JSON de LSP/DAP do Tooling também usam essa conversão. `vs_use_shared_private_headers` fornece caminhos de inclusão privados; o cabeçalho compartilhado não é API pública do SDK.

`Shared/Private/VeroScriptJsonString.h` fornece escape de strings JSON para catálogos de vinculações, Interop e ferramentas nativas de linguagem sem dependência do runtime do Core. A operação de anexação grava o conteúdo da string sem aspas externas ou validação UTF-8; chamadores preservam seu estilo existente de escape de caracteres de controle e fornecem entrada sem alias. Essa entrada privada de build deve acompanhar distribuições de código-fonte e participar da impressão digital de implementação de cada consumidor.

<a id="floating-formatting-support"></a>

`Shared/Private/VeroScriptFloatFormatting.h` fornece `ToCharsDecimal` e `ToCharsGeneral` para serialização de macros de pacotes, i18n de aplicações, JSON do Tooling, Json e controles numéricos da GUI. Use a sobrecarga de ponto flutuante `std::to_chars` quando disponível; o caminho de compatibilidade usa locale numérico C, preserva a largura original de `float`/`double` para seleção de ida e volta e restaura `errno` e o estado de arredondamento do chamador. Isto é suporte privado de implementação, não uma API pública do SDK. Inclua-o nas impressões digitais de compilação de Core/target-AOT, vinculação Json e GUI e nas distribuições de código-fonte; valide o fallback separadamente do `charconv` da biblioteca padrão.

## CFG de atribuição definitiva e `const` em dois níveis

`Private/Compiler/VeroScriptLocalDefiniteAssignment.cpp` executa análise completa de grafo de fluxo de controle (CFG) para variáveis locais mutáveis adiadas explicitamente tipadas. O CFG modela arestas de lançamento de operadores sobrecarregados, manipuladores `catch` tipados em ordem de declaração, caminhos de inicialização `try`/`finally` aninhados e cadeias `goto` reversas. A primeira atribuição completa a uma variável local de struct adiada é rebaixada como construção; atribuições subsequentes usam operadores de atribuição. Regressões vivem em `Private/Tests/VeroScriptLocalDefiniteAssignmentTests.cpp`.

`Private/Compiler/VeroScriptCompilerTypeSystem.cpp` separa `const` de alvo vs de slot em handles simples de classe/interface (`const C`, `C const`, `const C const`) de tipos de valor wrapper (`shared<T>`, `handle<T>`, `weak<T>`, `optional<T>`), onde `const` externo trava o slot do wrapper e `const` interno qualifica o payload. `readonly<T>` é mantido em `Private/VeroScriptParser.cpp` exclusivamente para emitir um diagnóstico de migração.

## Reutilização incremental, compilação paralela e cache em disco `VSIC v3`

- **Prova em três fases e grafo de dependências em nível de membro (`CORE-03..10`)**: `FCompileReuseSession` rastreia `Types`, `Members` e `Bodies` (`CompileInputProofVersion = 3`) junto com `FSymbolProofIndex` (com chaves em memória `vs-prep-v2`, `vs-pqs-v3` e domínio de prova de símbolo `proof:v3`), que separa membros que afetam o layout de métodos não virtuais não referenciados, rastreia sobrecargas entre módulos, argumentos padrão e anotações de reflexão, e reproduz funções realocáveis na fronteira de módulo via `BytecodeRemap::RemapCode`.
- **Campos finais somente de anexação em `FCompileOptions`**: `MaxParallelCompileThreads`, `IncrementalCacheDirectory` e `IncrementalCacheMaxBytes` (padrão 64 MiB) são anexados estritamente ao final de `FCompileOptions` com padrões, preservando inicialização agregada e a ABI C Interop `0x102`.
- **Compilação paralela controlada (`CORE-09`)**: `FCompileThreadArena` e `ResolveEffectiveCompileThreads` (`0` seleciona o limite automático `<= min(75% dos núcleos, 8)`; `1` seleciona o modo explícito de thread única; WebAssembly é sempre single-thread) paralelizam análise léxica/sintática independente de múltiplos arquivos, pré-computação de provas e otimização de bytecode por função, preservando 100% de ordenação determinística de bytecode e diagnósticos.
- **Cache persistente em disco (`CORE-11`)**: fragmentos por módulo `mod_<sha256_24>.vsic` (`Magic="VSIC"`, `FormatVersion=3`, `VEROSCRIPT_CORE_IMPLEMENTATION_ID`, resumo SHA-256 do payload, `FRelocatableFunctionRecord` sem ponteiros com `ProofFormatVersion`, `ProgramSurfaceDigest` e `ParameterScopeDigest`, escritas atômicas com renomeação temporária, despejo por mtime) invalidam shards legados `VSIC v1`/`v2` e fazem fallback silencioso para compilação em memória em caso de incompatibilidade de contrato/versão, corrupção, processadores com `Cacheable=false`, avisos ou diretórios sem permissão de escrita. Ele não altera o bytecode `VSBC` congelado, `.vsapp`/`.vslib` ou a ABI C Interop `0x102`.
- **Corpos sob demanda no modo `Declarations` (`CORE-12`)**: `EDeclarationInspectionMode::Declarations` ignora a emissão de corpos de função não essenciais sem reduzir diagnósticos estáticos ou de atribuição definitiva de `FullCompile`.

## Limites de caminho rápido do AsmJit (`JIT-01`)

Aplica-se apenas a alvos compilados com `Modules/Execution/VeroScriptAsmJit`. Expande caminhos rápidos de despacho polimórfico dinâmico com argumentos escalares (`int`/`uint`/`int64`/`uint64`/`float`/`double`), introduz `FDirectI32TransformMethodCache` indexado por tipo em tempo de execução e elimina verificações redundantes de limites/tipo e reduções de módulo em acessos indiretos repetidos de array usando o mesmo índice, preservando integralmente a semântica de alocação, exceção, governança e recarregamento a quente.

<!-- docs-navigation -->

---

[Documentação do desenvolvedor](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/pt-BR/index.md)

Idioma: [en-US](../en-US/architecture-and-pipeline.md) · [de-DE](../de-DE/architecture-and-pipeline.md) · [es-ES](../es-ES/architecture-and-pipeline.md) · [fr-FR](../fr-FR/architecture-and-pipeline.md) · [it-IT](../it-IT/architecture-and-pipeline.md) · [ja-JP](../ja-JP/architecture-and-pipeline.md) · [ko-KR](../ko-KR/architecture-and-pipeline.md) · [pt-BR](architecture-and-pipeline.md) · [ru-RU](../ru-RU/architecture-and-pipeline.md) · [zh-CN](../zh-CN/architecture-and-pipeline.md) · [zh-TW](../zh-TW/architecture-and-pipeline.md)
