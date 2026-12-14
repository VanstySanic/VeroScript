# SDK WebAssembly/WASM

`VeroScriptWebAssembly` é um SDK WebAssembly sem interface gráfica para navegadores e outros hosts
JavaScript. Ele fornece verificação e execução de código-fonte em memória. Não inclui
HTML, CSS, editor nem framework de UI; o host é responsável por
renderizar saídas e diagnósticos.

Um host de navegador precisa de suporte a WebAssembly, módulos ECMAScript e `bigint` para
inteiros Wasm de 64 bits. Compile o wrapper TypeScript para um módulo ECMAScript como
parte do build da aplicação host. Implantações com worker também usam Web Workers.

<a id="runtime-factory-configuration"></a>

As fábricas TypeScript copiam a configuração do chamador antes de criar uma instância Emscripten. O mesmo objeto de opções, incluindo um objeto congelado, pode ser reutilizado para runtimes independentes sem compartilhar suas exportações, heaps ou propriedade. As opções declaradas `locateFile` e `wasmBinary` são preservadas mesmo quando herdadas.

## Artefatos e implantação

Implante o runtime gerado e suas declarações como um conjunto correspondente:

| Artefato | Finalidade |
| --- | --- |
| `veroscript-engine.mjs` | Módulo Emscripten com suporte a entrada interativa. |
| `veroscript-engine.wasm` | Binário WebAssembly para o runtime regular. |
| `veroscript-engine-fast.mjs` | Módulo Emscripten para execuções não interativas de baixa latência. |
| `veroscript-engine-fast.wasm` | Binário WebAssembly para o runtime rápido. |
| `veroscript-webassembly.ts` | Código-fonte do wrapper TypeScript. |
| `veroscript-webassembly.d.ts` | Declarações TypeScript para o wrapper e a C ABI WebAssembly. |
| `veroscript-engine.d.mts` e `veroscript-engine-fast.d.mts` | Declarações de opções de módulo Emscripten. |

A biblioteca padrão e os catálogos de localização são incorporados no sistema de arquivos
virtual do módulo gerado. Importações como `import "string.vs"` portanto não
exigem um download separado da biblioteca padrão.

O ponto de entrada TypeScript carrega o motor Emscripten selecionado sob demanda.
Importar o wrapper não baixa nenhum dos motores; escolher o runtime rápido
carrega apenas o motor rápido, e escolher o runtime regular carrega apenas
o motor interativo.

O SDK WebAssembly não contém a CLI desktop, a biblioteca compartilhada Interop nem
recursos de UI. Se compilá-lo você mesmo, use o Emscripten SDK e mantenha juntas as
versões de `.mjs`, `.wasm`, declarações e ABI. Arquivos gerados são
artefatos de lançamento e não devem ser editados manualmente.

## Escolha de um runtime

Use `createVeroScriptRuntime` quando um script puder pausar para entrada assíncrona.
Use `createFastVeroScriptRuntime` para verificação e execuções comuns em que toda a
entrada já esteja disponível:

```TypeScript
import {
	createFastVeroScriptRuntime,
	createVeroScriptRuntime,
} from "./veroscript-webassembly";

const runtime = await createFastVeroScriptRuntime();
console.log(runtime.supportsInteractiveInput); // false
runtime.dispose();

const interactive = await createVeroScriptRuntime();
console.log(interactive.supportsInteractiveInput); // true
interactive.dispose();
```

O runtime rápido omite a instrumentação Asyncify de todo o programa. Ele não pode executar
`runSourceInteractive`; chamar esse método gera erro. O runtime regular
suporta callbacks assíncronos `readLine` e mantém o script suspenso
até que a promise retornada seja resolvida.

## Backends de execução

`runSource` e `runSourceInteractive` aceitam `vm`, `mixed` ou `jit`:

Os módulos publicados não selecionam backend JIT. `vm` interpreta bytecode; `mixed` continua sendo o padrão e também executa pela VM. `jit` retorna o diagnóstico estruturado `diag.jit_execution_requires_an_explicitly_selected_backend_file_directory_or_factory` antes de executar inicializadores de aplicação ou `main`, ou solicitar entrada. Chamadores existentes que usavam `jit` devem selecionar `vm` ou `mixed`. Os nomes de política e IDs da C ABI permanecem estáveis; `result.backend` registra a política solicitada e todos os contadores JIT são zero.

## API TypeScript

O wrapper exporta os seguintes tipos e funções públicos:

| API | Significado |
| --- | --- |
| `VeroScriptDiagnosticSeverity` | `"error"`, `"warning"`, `"info"` ou `"hint"`. |
| `VeroScriptExecutionBackend` | `"vm" \| "mixed" \| "jit"`. |
| `VeroScriptLanguage` | Tipo string aberto contendo uma tag BCP 47 canônica. |
| `VeroScriptDiagnostic` | Severidade, mensagem, código, arquivo e linha e coluna com base 1. |
| `VeroScriptResult` | `abiVersion`, `operation`, `success`, `exitCode`, `exitRequested`, `backend`, `output`, `errorOutput`, `diagnostics`, `programHandle` opcional, `timings` e `jit`. |
| `VeroScriptJitStatistics` | `compileAttempts`, `compiledEntries`, `bridgeTrampolineEntries`, `linearTrampolineEntries`, `vmTrampolineEntries`, `unsupportedEntries`, `dispatchAttempts`, `dispatches`, `fallbacks`, `hotFunctions` e `directNativeCalls` para uma execução. `directNativeCalls` conta chamadas nativas com escopo de geração que ignoram a ponte de valores da VM. |
| `VeroScriptRuntime.supportsThreads` | Indica se o artefato anuncia concorrência em nível de script baseada em pthread. Os artefatos publicados de navegador retornam `false`. |
| `VeroScriptRuntime.supportsCompiledPrograms` | Indica se o artefato suporta handles de programa do tipo compilar uma vez e executar várias vezes. Os artefatos publicados atuais retornam `true`. |
| `VeroScriptVirtualFile` | Sobreposição de importação `{ path: string; source: string }`. |
| `VeroScriptSourceOptions` | `fileLabel` opcional e `files` virtuais. |
| `VeroScriptRunOptions` | Opções de código-fonte mais `input`, `args` e `backend`. |
| `VeroScriptInteractiveRunOptions` | Opções de código-fonte mais `args`, `backend` e `readLine`. |
| `VeroScriptInputRequest` | Índice com base zero da solicitação de entrada passada para `readLine`. |
| `VeroScriptProgram` | Um programa compilado com as operações `disposed`, `run`, `runInteractive` e `dispose`. |
| `VeroScriptCompileResult` | O resultado da compilação e um `VeroScriptProgram` opcional; compilação com falha nunca retorna um programa. |
| `VeroScriptProgramRunOptions` | `input`, `args` e `backend` por execução para um programa compilado. |
| `VeroScriptProgramInteractiveRunOptions` | `args`, `backend` e `readLine` por execução para uma execução interativa de programa compilado. |
| `VeroScriptRuntime` | Estado do runtime, seleção de idioma, verificação, execução e descarte. |
| `VeroScriptEngineModuleOptions` | Opções de módulo Emscripten encaminhadas pelas fábricas: `locateFile(path, prefix)` ou um `wasmBinary` pré-carregado. |
| `createVeroScriptRuntime(options?)` | Cria um runtime com suporte a entrada interativa. |
| `createFastVeroScriptRuntime(options?)` | Cria um runtime não interativo de baixa latência. |
| `runtime.compileSource(source, options?)` | Compila código-fonte e arquivos virtuais uma vez para execuções repetidas. |

O padrão normal de execução é:

```TypeScript
import { createVeroScriptRuntime } from "./veroscript-webassembly";

const runtime = await createVeroScriptRuntime();
try {
	runtime.setLanguage("zh-CN");
	const result = runtime.runSource(
		`int main(string[] args)
{
	print("argument count={}", len(args));
	return 0;
}`,
		{
			fileLabel: "main.vs",
			args: ["alpha", "beta"],
			backend: "mixed",
		},
	);
	console.log(result.output, result.diagnostics);
}
finally
{
	runtime.dispose();
}
```

Chamadas de métodos vinculados e outras reentradas nativas na VM estão sujeitas à proteção de pilha de plataforma do core. Aninhamento excessivo retorna `diag.call_stack_overflow`. Essa proteção é separada do limite de profundidade de chamada para recursão interpretada comum. Reduza o aninhamento de reentrada nativa antes de tentar novamente.

## Compilar uma vez, executar várias

Para execuções repetidas de código-fonte inalterado, chame `compileSource` uma vez e reutilize o
programa retornado. Isso evita repetir análise léxica/sintática, resolução de importações, análise
semântica e geração de bytecode:

```TypeScript
const compiled = runtime.compileSource(
	`int main(string[] args)
{
	return len(args);
}`,
	{ fileLabel: "main.vs" },
);

if (compiled.program) {
	const first = compiled.program.run({ args: ["one", "two"], backend: "mixed" });
	const second = compiled.program.run({ args: ["one"], backend: "vm" });
	console.log(first.exitCode, first.timings?.executeMs, first.jit?.dispatches);
	console.log(second.exitCode, second.timings?.executeMs);
	compiled.program.dispose();
}
```

A compilação aceita o mesmo `fileLabel` e a mesma sobreposição virtual `files` que a verificação
de código-fonte, mas não `input`, `args` ou `backend` de tempo de execução. Cada
`program.run` subsequente recebe estado de execução novo e pode escolher sua própria entrada,
argumentos e backend. O bytecode compilado é compartilhado; o estado da VM e as estatísticas
JIT são por execução.

O runtime regular também suporta `program.runInteractive({ args, backend,
readLine })`. O runtime rápido não suporta execução interativa. Use os sinalizadores de capacidade
`supportsCompiledPrograms` e `supportsInteractiveInput` ao
trabalhar com artefatos cujas declarações possam vir de um lançamento diferente.
Chame `program.dispose()` quando o handle não for mais necessário; descartar o
runtime libera todos os handles de programa restantes.

As `options` da fábrica são encaminhadas ao módulo Emscripten gerado. Use
`locateFile(path, prefix)` quando o arquivo `.wasm` for servido de uma URL personalizada, ou
`wasmBinary` quando o binário já tiver sido carregado como `ArrayBuffer` ou
`Uint8Array`.

`checkSource` valida o código-fonte sem invocar `main`. `runSource` verifica e
executa o código-fonte. Tanto `void main(string[] args)` quanto `int main(string[] args)` são
pontos de entrada válidos. Um `int main` bem-sucedido diferente de zero mantém `success` como true e
é relatado por meio de `exitCode`. O wrapper rejeita caracteres NUL e
valida o JSON da ABI retornado antes de expô-lo ao host.

## Resultados e estado de saída

`VeroScriptResult.success` informa se a compilação e a execução foram concluídas
normalmente; não equivale a `exitCode === 0`. Um `int main` bem-sucedido
pode retornar um código de saída diferente de zero. `exitRequested` é true apenas quando o script
chamou explicitamente `exit(n)`; um retorno comum de `int main` não o define.

`backend` contém o backend selecionado para uma execução e é `null` para verificações ou
erros de API. Uma compilação bem-sucedida tem `operation: "compile"` e um
`programHandle` não nulo; uma compilação com falha não possui programa. `timings.compileMs`
mede a compilação e `timings.executeMs` mede a execução de um programa. O objeto
opcional `jit` relata atividade JIT para aquela execução; os módulos publicados têm
contadores JIT zerados. `output` e `errorOutput` contêm o texto capturado.
Diagnósticos usam coordenadas de código-fonte com base 1.

## Seleção de idioma

Runtimes Web iniciam com `en-US` determinístico. Use os metadados de catálogo em vez de
fixar uma lista de idiomas no código:

```TypeScript
const languages = runtime.availableLanguages;
runtime.setLanguage("ja-JP");
console.log(runtime.language);
```

Apenas catálogos incorporados na compilação Web atual podem ser selecionados. O idioma
selecionado é reaplicado antes de cada operação do wrapper. O estado de localidade
subjacente abrange todo o processo dentro de um módulo Wasm, portanto não use concorrentemente dois
runtimes em um único módulo com requisitos de idioma diferentes; use Web Workers
separados para isolamento.

## Arquivos virtuais importados

`files` fornece módulos não salvos para uma verificação ou execução. Os caminhos e códigos-fonte
devem formar entradas pareadas, e a sobreposição não grava em um sistema de arquivos real:

```TypeScript
const result = runtime.runSource(
	`import "helper.vs";

int main()
{
	return answer();
}`,
	{
		fileLabel: "main.vs",
		files: [{
			path: "helper.vs",
			source: `export int answer()
{
	return 42;
}`,
		}],
	},
);
```

## Entrada interativa

Use o runtime regular e `runSourceInteractive` quando o script usar
`read_line`, entrada tipada ou `pause`:

```TypeScript
const result = await runtime.runSourceInteractive(source, {
	args: [],
	readLine: async ({ index }) => terminal.readLine(index),
});
```

Retorne `null` para fim de arquivo (EOF). Apenas uma execução interativa pode aguardar em um módulo
Wasm por vez. O wrapper TypeScript rejeita outras operações e descarte
enquanto há entrada pendente. No nível bruto da C ABI, todo o módulo fica protegido:
criação e getters de texto retornam null, operações de texto com estado retornam falha de
API, getters numéricos e operações de programa retornam zero, e destroy é
ignorado até a conclusão da chamada interativa. Operações de memória retornam Busy (9),
getters de resultado de memória retornam zero, e a liberação de concessões permanece disponível.

Uma falha de alocação na ponte de entrada ou uma linha que exceda o intervalo de alocação Wasm32 retorna um resultado de API com falha. O módulo permanece disponível para execuções subsequentes; `null` continua sinalizando EOF normal.

## Limites de host e página

Chamadas comuns `runSource` e `checkSource` são síncronas após a criação do módulo.
Execute-as em um Web Worker para que um script ilimitado não bloqueie a thread principal
da página; encerre o Worker para interromper tal script. Reutilize um runtime em vez
de criar um módulo WebAssembly para cada solicitação.

A linha de base atual de navegador não promete `spawn` em nível de script como uma
API de concorrência entre navegadores. Pthreads de navegador não são necessários, de modo que a
integração publicada não precisa de cabeçalhos COOP/COEP. `supportsThreads` é
`false` para ambos os artefatos publicados. Operações de canal, mutex, semáforo e
valor sincronizado que não disparam uma tarefa permanecem disponíveis em uma
execução; tentar disparar uma tarefa relata `diag.failed_to_spawn_task_thread`.
Execute programas independentes em Web Workers separados. Entrada assíncrona é suportada
apenas pelo runtime regular. Para o fluxo passo a passo de entrada interativa,
consulte o [tutorial de entrada interativa do SDK
WebAssembly](../../../../../../../Resources/Docs/Tutorials/pt-BR/toolchain/16-web-interactive-input.md).

## Fachada C++ e C ABI

Execuções bem-sucedidas de código-fonte por meio de `FRuntime` também expõem as mesmas estatísticas JIT
que o resultado JSON, incluindo `directNativeCalls`.

Código WebAssembly pode usar `VeroScript::WebAssembly::FRuntime`, incluindo seleção de
idioma, verificação de código-fonte, execução de código-fonte, arquivos virtuais, fluxos de entrada,
nomes de backend e conversão de resultado JSON. A fachada C++ atual expõe
operações de verificação/execução de código-fonte diretamente; a propriedade de programa compilar-uma-vez é exposta
pela C ABI e pelo wrapper TypeScript.

Hosts que não usam o wrapper TypeScript podem incluir `VeroScriptWebAssemblyC.h`.
A C ABI também expõe `vero_web_compile_source_with_context`,
`vero_web_run_program`, `vero_web_run_program_interactive` e
`vero_web_destroy_program`. Um handle de programa compilado pertence ao seu runtime,
pode ser executado com estado novo e deve ser liberado antes que o runtime seja
destruído. Os IDs de backend são `0 = VM`, `1 = Mixed` e `2 = JIT`. A string de idioma
permanece válida até uma alteração bem-sucedida de idioma ou destruição do runtime.
A string JSON de idiomas disponíveis permanece válida até a próxima consulta de
idiomas disponíveis ou destruição do runtime. Outros JSONs retornados pertencem
ao runtime até a próxima chamada de API que retorne texto de propriedade do runtime ou
destruição; strings e arrays de entrada são emprestados apenas durante a
chamada.

Para a ABI de processo entre linguagens de nível mais baixo, consulte o [SDK Interop](../../../../../../../VeroScriptInterop/Resources/Docs/User/pt-BR/index.md).

## Memória gerenciada

API do host: `runtime.memory` / `runtime.memory.setLimits` (bigint). Consulte a referência de [`std::memory`](../../../../../../../VeroScript/Resources/Docs/User/pt-BR/standard-library/memory.md) para propriedade, cotas, expiração de views e concessões.

<a id="managed-memory-contract"></a>

A fachada do host suporta buffers, fatias, cópias, leituras/gravações escalares, snapshots e concessões explícitas. Tamanhos, deslocamentos, cotas, IDs e inteiros de 64 bits usam `bigint`; leituras/gravações escalares aceitam little ou big endian. `fromArray` cria um snapshot próprio, incluindo entradas `Buffer` do Node.js, e `toArray` retorna uma cópia. Descarte regiões ao terminar. Uma concessão fixa seu armazenamento de respaldo, impede redimensionamento e permanece liberável após o descarte do runtime. `withBytes` aceita apenas callbacks síncronos: não libere essa concessão, não retenha views graváveis nem cresça o heap Wasm dentro do callback. Concessões somente leitura expõem cópias; views graváveis são reconstruídas entre callbacks após crescimento do heap. Chamadas de memória com estado são rejeitadas enquanto a entrada interativa está ativa.

Regiões do host e sessões de script têm cotas separadas, inicialmente 16 MiB por buffer e 32 MiB retidos em cada contexto. `runtime.memory.setLimits` altera apenas as cotas de região do host; zero significa ilimitado. Essas cotas cobrem armazenamento gerenciado de bytes, não todo o heap Wasm nem um sandbox completo.

## Compatibilidade do Core e diagnósticos

<a id="compiler-diagnostics"></a>

O compilador incorporado prepara declarações entre arquivos e aceita anotações estruturadas; anotações desconhecidas permanecem metadados. O SDK para navegador não registra processadores nativos de anotação. Importe `delegate.vs` para `std::delegate` e `std::multicast_delegate`, cujos membros usam nomes em minúsculas. Diagnósticos preservam `error`, `warning`, `info` e `hint`; resultados bem-sucedidos podem conter diagnósticos que não são de erro. A execução de código-fonte mantém diagnósticos de compilação, enquanto programas reutilizáveis os expõem no resultado da compilação. O bytecode usa o identificador fixo `VSBC` e a versão de formato `0.7.1`. Recompile pacotes e caches de compilações de desenvolvimento mais antigas.

## Propriedade interativa

Chamadas interativas reverificam o módulo após ler as opções. Solicitações reentrantes ou descartadas são rejeitadas antes de assumir a propriedade do provedor de entrada, preservando uma execução ativa e sua entrada restante.

<a id="input-provider-failures"></a>

Erros de provedor de entrada do SDK e promises rejeitadas abortam a execução atual e rejeitam com o erro original; tipos de resultado inválidos e linhas contendo NUL rejeitam com `TypeError`. A falha retoma a pilha nativa e executa limpeza, para que não seja confundida com EOF seguido de execução comum do script. O runtime e o programa compilado permanecem reutilizáveis. `null` continua significando EOF normal. Provedores de módulo bruto não marcados mantêm seu fallback de EOF existente para entrada rejeitada ou inválida.

## Saída de console e capacidades

<a id="console-capabilities"></a>

`std::console::write` anexa texto sem quebra de linha a `output`; `flush` descarrega a saída padrão. `std::console::error` usa o canal de linhas de diagnóstico do host: uma linha final sem terminador ganha uma quebra de linha em `errorOutput`. O SDK não possui host de terminal: consultas de capacidade retornam `false`, dimensões são zero e operações válidas de cor, cursor e limpeza retornam `false` sem sequências de escape nem exclusão do texto capturado. O suporte a entrada assíncrona independe das capacidades de terminal.

Nomes de cor inválidos, modos de limpeza, coordenadas de cursor, tipos de argumento ou contagens de argumento ainda produzem diagnósticos antes do fallback de terminal sem suporte. O runtime permanece reutilizável após a rejeição. O texto capturado é retornado em `VeroScriptResult` quando a execução é concluída.

## Recursos atuais da linguagem

<a id="compiler-and-application-services"></a>

Ambos os motores suportam `pair<T, U>` / `std::pair` em minúsculas, `std::attribute<T>`, `std::bind_method` e os módulos incorporados `attribute.vs`, `callable.vs`, `i18n.vs`, `compiler.vs` e `traits.vs`. `std::i18n::context` da aplicação suporta texto literal, formatação nomeada tipada e snapshots independentes; seu idioma não altera o idioma de diagnóstico do SDK. O SDK não fornece provedores de recursos ou formatadores de aplicação.

`import compiler "builder.vs";` pode carregar uma extensão de compilação de script a partir de `files` durante `checkSource`, `compileSource` ou `runSource`. A verificação pode, portanto, executar código de extensão mesmo sem chamar `main` da aplicação. O Core aplica seus limites padrão de extensão e política de capacidades. Use um Web Worker quando a compilação precisar permanecer interrompível pelo frontend. Falhas de extensão produzem diagnósticos e deixam o runtime reutilizável.

## Área de trabalho de pilha interativa

A entrada interativa pode suspender dentro de chamadas aninhadas de métodos vinculados. Reentrada nativa profunda continua sujeita à pilha de chamadas do host; o motor rápido exige que a entrada seja fornecida antes da execução.

## Correspondência de nomes de anotação

<a id="annotation-name-matching"></a>

Nomes de anotação são sensíveis a maiúsculas e minúsculas por padrão. Uma extensão de compilação de script pode definir `annotation_definition.case_sensitive = false` antes do registro para selecionar correspondência ASCII insensível a maiúsculas e minúsculas independente de localidade para aquela definição. Assinaturas de processadores e reflexão via `has_annotation`, `find_annotations` e `annotation_info.matches_name` seguem a política. `name()` e `raw_text()` preservam a grafia de origem; `definition().case_sensitive()` informa a política. Para anotações `@Name`, `find_annotations` e `matches_name` exigem o prefixo `@`; `has_annotation` permite omiti-lo. Nomes de argumentos, chaves de metadados e anotações não registradas permanecem sensíveis a maiúsculas e minúsculas.

## Execução do Core e limites

<a id="numeric-and-library-limits"></a>

O Core fornece `std::bigint` e `std::rational` por meio de `bigint.vs`, `rational.vs` e `core.vs`. Eles preservam valores inteiros e racionais exatos dentro da VM; use `to_string()` ao exportar texto exato. Eles são separados do `bigint` do JavaScript usado para argumentos de largura fixa da ABI Wasm. Tipos genéricos aninhados, tipos aninhados herdados e tipos locais seguem as regras de escopo e acesso do Core.

`runtime.setStandardLibraryLimits(maxTextBytes, maxReadBytes, maxSplitParts)` aceita limites `bigint` sem sinal de 64 bits para bytes de texto por operação, bytes de leitura em lote e partes de divisão. Zero não adiciona limite do host; argumentos omitidos redefinem para zero. As alterações aplicam-se a execuções subsequentes de código-fonte e interativas e à próxima execução de programas compilados existentes. Alterações são rejeitadas enquanto aguarda entrada interativa. Esses limites são separados das cotas de memória gerenciada e dos limites numéricos do Core; eles não limitam todo o heap Wasm. A API Web usa os limites numéricos padrão finitos do Core.

<!-- docs-navigation -->

---

[Documentação do usuário](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
