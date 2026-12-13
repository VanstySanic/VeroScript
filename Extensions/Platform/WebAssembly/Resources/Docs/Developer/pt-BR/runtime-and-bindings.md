# Runtime e vinculações WebAssembly

## Fábricas de runtime

`createVeroScriptRuntime()` é a fábrica com suporte a Asyncify para entrada
interativa. `createFastVeroScriptRuntime()` omite a instrumentação de pilha Asyncify
em todo o programa e é o caminho preferido quando toda a entrada é fornecida antes da
execução. Ambas as fábricas expõem o mesmo contrato de linguagem e resultado onde os
sinalizadores de capacidade permitirem.

`runSource` é síncrono após a criação do módulo. `runSourceInteractive` mantém o
estado da VM/script suspenso enquanto um provedor de entrada aguarda uma linha lógica. Apenas
uma execução interativa pode estar ativa em um módulo Wasm. Uma exceção do provedor
rejeita a promise após o runtime sair com segurança da espera por entrada.

Consulte [SDK WebAssembly/WASM](../../User/pt-BR/index.md#runtime-factory-configuration).

## Entradas e resultados

As execuções aceitam um rótulo de arquivo, arquivos virtuais opcionais, entrada padrão, argumentos
de script e um backend selecionado `vm`, `mixed` ou `jit`. `void main(string[]
args)` e `int main(string[] args)` são suportados. Um resultado inteiro diferente de zero
continua sendo uma execução bem-sucedida e é retornado como `exitCode`. Entrada com NUL
embutido é rejeitada.

A linha de base do navegador não anuncia threads worker em nível de script. Um
programa ilimitado é interrompido encerrando seu Web Worker proprietário. Programas
independentes devem usar módulos de runtime ou workers independentes.

Consulte [ABI, artefatos e contrato de lançamento WebAssembly — Recursos de programa e entrada](release-contract.md#web-execution-policy).

A reflexão executável de campos e métodos funciona nos backends `vm` e `mixed`.
O disparo de tarefas chamáveis, assim como o disparo legado de tarefas, não está disponível nos
módulos publicados de navegador sem pthread. Os auxiliares `is_file`, `is_directory` e
`remove_dir` acessam apenas o sistema de arquivos virtual do módulo, incluindo
arquivos incorporados da biblioteca padrão; eles não podem acessar arquivos locais do visitante.

## Programas compilados

`compileSource` aceita o rótulo de arquivo de origem e arquivos virtuais em memória e
retorna um resultado mais um `VeroScriptProgram` opcional de propriedade do chamador. O handle do programa
pode ser executado repetidamente com novas entradas, argumentos e seleção de backend sem
reanalisar o grafo de código-fonte. Cada execução tem estado de execução novo; diagnósticos
de compilação permanecem no resultado da compilação.

`VeroScriptProgram.dispose()` libera o handle nativo e é idempotente na fronteira
do SDK. O runtime rastreia programas ativos e os libera durante o descarte do
runtime. A execução compilada interativa exige o artefato Asyncify, um provedor
`readLine` e nenhuma outra execução interativa ativa naquele módulo WebAssembly.

## Superfície completa de código-fonte e programas compilados

O SDK TypeScript mapeia `runSource` para `vero_web_run_source_with_context`,
incluindo argumentos de script, o backend selecionado e arquivos virtuais em memória
pareados. `compileSource` mapeia para `vero_web_compile_source_with_context`; um resultado
bem-sucedido detém um `VeroScriptProgram`. `VeroScriptProgram.run` usa
`vero_web_run_program`, e `runInteractive` usa a função exclusiva de Asyncify
`vero_web_run_program_interactive`. Uma execução de programa recebe estado novo da VM e
pode selecionar sua própria entrada, argumentos e backend.

A superfície C++ nativa possui as operações correspondentes `FRuntime::RunSource`,
`RunSourceWithInputStream` e `CheckSource`, além de `SetLanguage` e
`GetAvailableLanguages`. A C ABI expõe adicionalmente pontos de entrada de argumento, opção,
contexto, compilação, programa, interativo e verificação de contexto. Arrays e strings da C ABI
são emprestados durante a chamada; JSON e ponteiros de resultado retornados seguem as regras de
tempo de vida de propriedade do runtime.
`VeroScriptResult` mantém `backend`, `output`, `errorOutput`, `diagnostics`, `timings`,
`programHandle` e estatísticas JIT por execução como campos separados.

## Mapeamento de campos de resultado e JIT

`VeroScriptResult.jit` é `null` para verificação, compilação, erros de API ou uma execução de código-fonte que falha ao carregar. Uma execução carregada retorna contadores por execução mesmo quando a execução é rejeitada antes da inicialização do script, como em uma solicitação explícita de `jit` sem backend. Todos os contadores são zero nos módulos publicados. `directNativeCalls` e `compileAttempts` são estatísticas, não valores de versão de linguagem ou ABI.

## Memória gerenciada

Consulte [SDK WebAssembly/WASM — Memória gerenciada](../../User/pt-BR/index.md#managed-memory-contract).

## Limpeza de falhas e snapshots

Falha de alocação na ponte de entrada e estouro de tamanho Wasm32 retomam a pilha nativa e retornam um resultado de API com falha, preservando o módulo para execuções subsequentes. A injeção de falhas cobre execução de código-fonte e compilada com `vm` e `mixed`, incluindo recuperação após cada falha. EOF normal mantém seu comportamento existente.

A limpeza de falhas preserva a propriedade: a alocação de entrada interativa é liberada mesmo se a cópia da linha lançar exceção, e um programa compilado é removido se seu JSON de resultado não puder ser produzido antes que seu handle chegue ao chamador. Concessões somente leitura criam um snapshot próprio; `toArray` retorna esse snapshot sem uma segunda cópia completa. Regressões cobrem tempo de vida independente de snapshot e globais novos de memória gerenciada após uma execução compilada com falha.

## Compatibilidade do Core e diagnósticos

Consulte [SDK WebAssembly/WASM — Compatibilidade do Core e diagnósticos](../../User/pt-BR/index.md#compiler-diagnostics).

## Propriedade interativa

Chamadas interativas reverificam o módulo após ler as opções. Solicitações reentrantes ou descartadas são rejeitadas antes de assumir a propriedade do provedor de entrada, preservando uma execução ativa e sua entrada restante.

Tabelas de ponteiros de strings são alocadas a partir da contagem real de itens serializados, de modo que iteração personalizada ou mutável de arrays não possa gravar além de uma alocação baseada no comprimento inicial. Tanto auxiliares síncronos quanto assíncronos validam o limite Wasm32. O descarte do runtime percorre programas rastreados sem criar um segundo array.

Consulte [SDK WebAssembly/WASM — Propriedade interativa](../../User/pt-BR/index.md#input-provider-failures).

## Saída de console e capacidades

Consulte [SDK WebAssembly/WASM — Saída de console e capacidades](../../User/pt-BR/index.md#console-capabilities).

Nomes de cor inválidos, modos de limpeza, coordenadas de cursor, tipos de argumento ou contagens de argumento ainda produzem diagnósticos antes do fallback de terminal sem suporte. O runtime permanece reutilizável após a rejeição. O texto capturado é retornado em `VeroScriptResult` quando a execução é concluída.

## Recursos atuais da linguagem

Consulte [SDK WebAssembly/WASM — Recursos atuais da linguagem](../../User/pt-BR/index.md#compiler-and-application-services).

A C ABI publicada e as opções TypeScript não expõem `FModuleEnvironment`, registro de extensões nativas, provedores de recursos nem `FEngineConfig::I18nServices`. O Core suporta registro nativo estático em WebAssembly para compilações C++ personalizadas; bibliotecas dinâmicas desktop não podem ser carregadas nos motores publicados. Essas integrações de host exigem um artefato configurado separadamente. Sobreposições de código-fonte existentes e propriedade de programas mantêm seus contratos.

## Correspondência de nomes de anotação

Consulte [SDK WebAssembly/WASM — Correspondência de nomes de anotação](../../User/pt-BR/index.md#annotation-name-matching).

Registros conflitantes de anotação com nomes aceitos sobrepostos produzem um diagnóstico de compilação. Ambos os motores aplicam a mesma política durante verificação, execução de código-fonte e criação de programa compilado. Programas compilados mantêm suas políticas de definição; recompile para alterá-las. A C ABI Web e as opções TypeScript permanecem inalteradas. Recompile pacotes de desenvolvimento e caches mais antigos após alterações no contrato de metadados de código-fonte; handles de programa do SDK permanecem em memória.

## Execução do Core e limites

Consulte [SDK WebAssembly/WASM — Execução do Core e limites](../../User/pt-BR/index.md#numeric-and-library-limits).

Execuções repetidas de programas compilados podem reutilizar área de trabalho interna enquanto cada execução começa com globais, locais e argumentos de script novos, inclusive após falha. Recompile ambas as variantes Wasm e execute novamente as etapas existentes de lançamento do SDK após alterações no Core. Registros anteriores de verificação do SDK cobrem apenas seus artefatos registrados.

<!-- docs-navigation -->

---

[Documentação do desenvolvedor](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/pt-BR/index.md)

Idioma: [en-US](../en-US/runtime-and-bindings.md) · [de-DE](../de-DE/runtime-and-bindings.md) · [es-ES](../es-ES/runtime-and-bindings.md) · [fr-FR](../fr-FR/runtime-and-bindings.md) · [it-IT](../it-IT/runtime-and-bindings.md) · [ja-JP](../ja-JP/runtime-and-bindings.md) · [ko-KR](../ko-KR/runtime-and-bindings.md) · [pt-BR](runtime-and-bindings.md) · [ru-RU](../ru-RU/runtime-and-bindings.md) · [zh-CN](../zh-CN/runtime-and-bindings.md) · [zh-TW](../zh-TW/runtime-and-bindings.md)
