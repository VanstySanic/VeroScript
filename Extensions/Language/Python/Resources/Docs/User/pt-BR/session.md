# Sessões e execução Python

Limpar uma sessão ou desabilitar a recarga a quente pode executar destrutores de script e callbacks Python. Exceções de callback são relatadas imediatamente como `CallbackError`; limpezas ou alterações de configuração já concluídas permanecem em vigor.

Fechar uma sessão ativa durante uma operação ou callback em andamento gera `Error` e a mantém utilizável. Feche-a após o retorno da operação externa. Durante a finalização, `closed` já é verdadeiro e chamadas repetidas a `close()` são inofensivas.

`Session` possui uma sessão do compilador/runtime do VeroScript. Use um
gerenciador de contexto para que ela seja fechada na thread que a criou:

```Python
from veroscript import Backend, Session

with Session(
	backend=Backend.MIXED,
	import_paths=("modules",),
	script_args=("release",),
	use_bytecode_cache=True,
	allow_circular_imports=True,
) as session:
	loaded = session.load_file("main.vs")
	if not loaded.success:
		print(loaded.diagnostics)
	else:
		run = session.run()
```

## Opções do construtor

| Opção | Significado |
| --- | --- |
| `backend` | `Backend.VM`, `Backend.MIXED` (padrão) ou `Backend.JIT`. |
| `import_paths` | Caminhos adicionais de busca de módulos. |
| `implicit_import_paths` | Módulos importados implicitamente em todo código-fonte compilado. |
| `script_args` | Valores passados para `main(string[] args)`. |
| `defines` | Macros semelhantes a objetos ou definições de compilação condicional. |
| `stdlib_search_paths` | Raízes adicionais da biblioteca padrão. |
| `source_overlays` | Mapeamento de caminho virtual para código-fonte em memória. |
| `bytecode_cache_directory` | Raiz do cache quando o cache de bytecode está habilitado. |
| `use_bytecode_cache` | Habilita o cache de bytecode em arquivo; padrão `False` para incorporação Python. |
| `max_call_depth` | Limite de profundidade de chamada por sessão; `0` usa o padrão do runtime. |
| `max_instructions` | Máximo de instruções da VM por execução; `0` significa ilimitado. |
| `timeout_milliseconds` | Limite de tempo real de execução; `0` significa ilimitado. |
| `enable_execution_control` | Habilita o token de cancelamento cooperativo para a sessão. |
| `capability_policy_enabled` | Restringe efeitos colaterais da biblioteca padrão a `allowed_script_capabilities` quando habilitado. |
| `allowed_script_capabilities` | Flags de bits para permissões de arquivo, ambiente, console e criação de tarefas. |
| `allow_circular_imports` | Permite importações cíclicas; o padrão do Python é `False`. |
| `allow_project_wide_access` | Compartilha declarações não exportadas em todo o escopo de projeto configurado. |
| `hot_reload_enabled` | Habilita operações de recarga com preservação de estado; padrão `False`. |
| `print_callback` | Recebe linhas de saída do script. |
| `diagnostic_callback` | Recebe linhas de diagnóstico. |

`load_source` compila código-fonte a partir de uma string; `load_file` lê um
arquivo; `load_package` carrega um `Package` analisado; e `reload_package`
substitui o pacote atual. `run(RunMode.SCRIPT)` invoca `main`; `RunMode.EVAL`
usa o caminho de avaliação incremental.

`clear()` descarta o estado do programa carregado. `set_input(text)` fornece o
buffer usado pelas funções de entrada da biblioteca padrão para a próxima
execução, e `set_hot_reload_enabled(True)` habilita a recarga de código-fonte
com preservação de estado após a construção.

## Limites de execução, cancelamento e capacidades

`max_instructions` e `timeout_milliseconds` são limites cooperativos por
execução. Zero desabilita o limite correspondente. A VM usa pontos seguros para
aplicar esses limites, e entradas nativas controladas compatíveis aplicam a
mesma governança. Limites e cancelamento entram em vigor na próxima verificação
após o retorno de um callback de host nativo bloqueante.

Quando `enable_execution_control=True`, chame `request_cancellation()` de
qualquer thread Python para solicitar o cancelamento da execução ativa. A sessão
deve permanecer viva até que a solicitação retorne. A solicitação de
cancelamento permanece definida para aquela sessão; crie uma nova `Session`
antes de iniciar outra execução.

Quando `capability_policy_enabled=True`, apenas os bits concedidos por
`allowed_script_capabilities` ficam disponíveis para efeitos colaterais da
biblioteca padrão: leitura/gravação/exclusão de arquivos, leitura/gravação de
ambiente, entrada/saída de console, criação de tarefas e
`PROCESS_DIRECTORY_CHANGE`. `chdir` exige tanto `ENVIRONMENT_WRITE` quanto
`PROCESS_DIRECTORY_CHANGE`. A política cobre built-ins; callbacks de host
continuam responsáveis por sua própria autorização. Com a política desabilitada,
o padrão é permitir todos esses built-ins.

## Resultados e erros

`RunResult` contém:

| Campo | Significado |
| --- | --- |
| `success` | Compilação/execução concluída normalmente. Uma saída de script diferente de zero ainda é sucesso. |
| `exit_requested` | O script chamou explicitamente `exit(n)`. |
| `exit_code` | O código de `int main` ou `exit(n)`, ou um código de falha do motor. |
| `diagnostics` | Registros `Diagnostic` estruturados com ID de mensagem, rótulo de arquivo, linha, coluna e argumentos. |

Métodos que retornam valores, como `call`, geram `VeroScriptError` quando o
`RunResult` retornado não é bem-sucedido. `Session.call`, `construct`,
`call_method`, `call_method_bypassing_interceptor` e chamar um
`RetainedCallable` também geram `VeroScriptError` em `exit(n)` explícito,
incluindo `exit(0)`. Leia o código de saída de `error.result.exit_code` ou use
`RetainedCallable.invoke` para receber o resultado completo da execução. Falhas
de transporte, tipo, thread ou callback geram `Error`, `TypeMismatchError`,
`ThreadError` ou `CallbackError`, conforme apropriado. Inspecione
`VeroScriptError.result` para a falha estruturada.

## Chamadas e acesso a estado

Após carregar um módulo, uma sessão pode chamar funções e métodos, construir
objetos, acessar campos e acessar globais:

```Python
with Session() as session:
	session.load_source("""
struct Counter { int value = 0; }
int Add(int left, int right) { return left + right; }
""", "api.vs")
	assert session.call("Add", 20, 22) == 42
	instance = session.construct("Counter")
	session.set_field(instance, "value", 7)
	assert session.get_field(instance, "value") == 7
```

Use `has_function(name, argument_count)` e `has_method(instance, name,
argument_count)` antes de chamadas opcionais. Leituras e gravações de globais
exigem suporte a estado de recarga a quente conforme o contrato do runtime do
núcleo.

Os nomes públicos de acesso a estado são `is_loaded`, `get_global(name)` e
`set_global(name, value)`. `load_source`, `load_file`, `load_package` e
`reload_package` retornam um `RunResult`; `call`, `construct`, `call_method`,
`get_field` e `set_field` geram `VeroScriptError` quando o resultado da operação
não é bem-sucedido. Use `clear()` para descartar o programa carregado e
`reload()` para recarga de código-fonte com preservação de estado.

## Backend e política JIT

`MIXED` é o ponto de partida normal. Funções suportadas podem usar execução
otimizada enquanto corpos não suportados recorrem à VM. `JIT` solicita
compilação antecipada, mas não é um modo estrito sem fallback. `VM` é somente
interpretador.


Use `JitPolicy` apenas quando o host precisar controlar orçamentos de compilação:

```Python
from veroscript import JitPolicy

session.set_jit_policy(JitPolicy(
	mixed_hot_call_threshold=2,
	max_compile_attempts=256,
	max_cached_entries=256,
	eager_compile_budget=64,
))
stats = session.jit_stats
```

Os campos da política controlam o limiar de aquecimento do modo misto, as
tentativas de compilação, as entradas em cache e a compilação antecipada. As
estatísticas são contadores diagnósticos, não garantias de desempenho. Compare
execuções normais sem depuração com entradas fixas e leve em conta o
aquecimento; o cache de bytecode altera o tempo de compilação, não o trabalho do
script. O mapeamento `jit_stats` inclui `direct_native_calls`, que conta
chamadas JIT com escopo de geração que alcançaram outra entrada nativa sem
passar pela ponte de valores da VM.

`jit_stats` é um snapshot próprio da última invocação. Entradas executáveis
reais são relatadas por `native_leaf_executions`, `native_cfg_executions`,
`bridge_executions`, `linear_executions`, `vm_trampoline_executions`,
`controlled_native_executions` e `aot_executions`, incluindo entradas que falham
ou transferem controle. Contagens de compilação e de entradas em cache são
separadas; `direct_native_calls`, caminhos rápidos escalares e laços tipados
contam eventos aninhados e não devem ser somados como entradas de função
independentes. A execução na VM deixa esses contadores de entradas executáveis
em zero. Uma nova invocação os redefine, mesmo quando código compilado é
reutilizado; `clear()` redefine o snapshot da sessão. `jit_cache_stats` retém
totais cumulativos de compilação e recursos para o contexto reutilizável.

### Cache reutilizável de código de sessão

<a id="session-jit-cache"></a>

`JitCacheLimits` controla código retido entre invocações comuns elegíveis de `Session.call`/nativa `CallFunction`; ele é separado do cache de bytecode. `JitPolicy.reuse_session_code` tem padrão `True`. Zero em `max_compile_attempts` ou `max_cached_entries` significa contagens ilimitadas, inclusive no contexto retido. A reutilização exige uma fábrica JIT compatível selecionada e uma política efetiva com capacidade JIT. Sessões persistentes e callbacks estáveis podem reutilizar código. Catálogos de vinculação nativos devem fornecer uma revisão de runtime. A execução nativa governada pode reutilizar um contexto com requisitos de governança correspondentes.

`max_native_bytes` tem padrão de 8 MiB e `max_retained_payload_bytes` de 32 MiB; zero não permite retenção desse recurso. Configure e inspecione por meio de `session.set_jit_cache_limits(...)`, `session.jit_cache_limits` e `session.jit_cache_stats`. As estatísticas são valores cumulativos consolidados do contexto, não medições de memória ao vivo ou de todo o processo. Alterar política, limites, configuração, módulo, backend ou um limite observável de host invalida o contexto; um limite de recurso seleciona um fallback seguro.

`Backend.MIXED` governado usa a VM por padrão. `session.set_jit_policy(JitPolicy(enable_controlled_mixed=True))` opta pela execução nativa controlada compatível; `Backend.JIT` explícito independe dessa opção. Entradas não suportadas recorrem ao fallback antes da execução. Depuração, inicialização retida e limpeza limitada usam a VM.

## Recarga e threading

`Session` é confinada à thread criadora. Feche-a na thread criadora. Chamadas
nativas liberam o GIL onde possível, mas uma `Session` e um `Value` não devem
ser mutados concorrentemente a partir de múltiplas threads Python. Callbacks de
script podem executar em threads de worker da VM, portanto sincronize o estado
Python compartilhado nos callbacks.

Com a recarga a quente habilitada, `reload()` recompila o código-fonte alterado e tenta migrar o estado compatível. Valores incompatíveis podem impedir a migração. A reversão de script mantém efeitos colaterais nativos intactos.


Verifique `CAPABILITIES & RuntimeCapabilities.RELOAD_STATUS` antes de ler `session.reload_status` em sua thread criadora. O snapshot `ReloadStatus` retornado identifica a recarga por `operation_id` e separa `current_generation` de `committed_generation`. `PENDING` significa que o candidato foi preparado e aguarda inicialização. `REJECTED` deixa o programa anterior intacto, e `ROLLED_BACK` significa que a restauração terminou. `APPLIED_WITH_ERRORS` significa que o candidato foi confirmado antes de a execução ou limpeza falhar. `RESET_REQUIRED` bloqueia execuções futuras. Recrie a sessão se `clear()` não conseguir redefini-la. Valores externos ativos podem impedir a preparação preservando o status anterior.

## Seleção de VM

O pacote Python padrão inclui a VM estática de bytecode, portanto sessões comuns não precisam de biblioteca de VM externa. `RuntimeCapabilities.VM_BACKEND_SELECTION` identifica suporte à API de seleção. Na thread criadora da sessão enquanto ociosa, use `set_vm_backend(path)` antes da primeira execução para selecionar um arquivo ou diretório de VM compatível; `None` ou uma string vazia limpa a seleção. Uma substituição com falha preserva a VM anterior. A execução congela a seleção, inclusive após `clear()`; crie uma nova sessão para alterá-la. Essa seleção independe da política de execução `Backend.VM`, `MIXED` ou `JIT`.

`get_vm_backend_info()` retorna um snapshot próprio `VmBackendInfo` com `id`, `version`, `target`, `library_path`, `capabilities`, `selected` e `frozen`. Uma VM estática tem `library_path` vazio; `selected` distingue isso de nenhuma VM selecionada. O snapshot permanece válido após substituição ou fechamento da sessão.

## Seleção explícita de JIT

A política de execução e a seleção de backend são separadas. Sem um ambiente de módulo instalado, o Runtime não fornece módulo padrão: mixed usa a VM sem um backend selecionado; jit forçado falha antes da execução. Selecione um arquivo ou diretório de biblioteca compatível instalado independentemente com `Session.set_jit_backend(path)` enquanto a Session estiver ociosa em sua thread proprietária. `set_jit_backend(None)` / `set_jit_backend("")` desabilita a seleção. Uma substituição com falha preserva o backend anterior. Use `get_jit_backend()` / `get_jit_backend_info()` para identidade real selecionada/capacidades nativas; `backend-services` sozinho é o contrato de serviços do Core. Chamadas elegíveis em sessões persistentes podem usar o backend selecionado. As regras de descoberta de arquivo/diretório e ABI são descritas no guia JIT.

[JIT](../../../../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/User/pt-BR/index.md)

```python
with Session(backend=Backend.MIXED) as session:
	session.set_jit_backend("/absolute/path/to/Jit")
	session.load_source("int main(){ return 0; }")
	result = session.run()
```

## Avaliação única e recursos de backend

Em sessões comuns, `run(RunMode.EVAL_ONCE)` executa o inicializador do módulo uma vez por chamada sem invocar `main` e permite a compilação do inicializador pelo backend JIT selecionado. `RunMode.EVAL` mantém o caminho incremental; `RunMode.SCRIPT` também invoca `main`. `RuntimeCapabilities.EVAL_ONCE` anuncia esse modo. Sessões com recarga a quente preservam globais inicializados e usam a VM para inicialização retida.

`get_jit_backend_info()` retorna um snapshot próprio `JitBackendInfo`. Seu
`capabilities` usa `JitBackendCapabilities`: `NATIVE_CODE`,
`PORTABLE_EXECUTION`, `NATIVE_TYPED_LOOPS` e `DIRECT_SCALAR_CALLS`. Use esse
snapshot para inspecionar o módulo selecionado; `CAPABILITIES` descreve serviços
de runtime do Core. O snapshot permanece válido após substituição do backend ou
fechamento da Session.

## Serviços de compilação e severidade de diagnóstico

`COMPILE_CAPABILITIES` e `CompileCapabilities.ANNOTATION_PROCESSING` descrevem serviços de compilação independentemente de `CAPABILITIES` e do backend JIT selecionado. `Diagnostic.severity` é um valor `DiagnosticSeverity`: `ERROR`, `WARNING`, `INFORMATION` ou `HINT`. Inspecione `RunResult.success` para determinar se a operação foi bem-sucedida; uma lista de diagnósticos não vazia pode conter mensagens não fatais.

`session.set_annotation_processing_service(handle)` anexa um handle opaco válido criado por uma extensão do SDK nativo enquanto a sessão está ociosa. A sessão copia sua configuração, de modo que o produtor pode liberar seu próprio handle em seguida. Mantenha o módulo de processador nativo e os dados de callback vivos até que o serviço seja limpo ou a sessão feche. `None` ou `0` o limpa. Endereços inteiros arbitrários não são handles de serviço. `register_annotation(...)` declara vocabulário de anotações; não instala um processador em tempo de compilação.

## Integração de console do host

`Session(console_query=..., console_control=..., console_write=...)` aceita callbacks opcionais de terminal. A consulta retorna `ConsoleInfo(output_terminal, color, cursor, clear, width, height)`; dimensões zero significam desconhecidas. O controlador recebe `ConsoleOperation` e dois inteiros: paleta ANSI 0..15/padrão=-1, modos de linha after/before/all=0/1/2, coluna/linha com base zero ou visibilidade 0/1. Retorne `True` para sucesso síncrono. O callback de gravação recebe texto exato sem quebra de linha e retorna `bool`. Omiti-lo mantém callbacks de impressão em buffer. Retenha/sincronize callbacks até o fechamento da sessão; exceções de callback Python são relatadas como `CallbackError`. Coordene sequências completas de terminal entre tarefas.

## Ambientes de módulo resolvidos e processamento geral

`Session(module_environment=handle)` aceita um handle de snapshot opaco criado por `VeroScript::Interop::CreateModuleEnvironment` no SDK nativo correspondente. A sessão retém o ambiente imutável; o produtor pode liberar seu handle após a construção. O ambiente define propriedade de código-fonte, importações exatas, recursos, serviços de compilação e dependências de execução. Ele deve fornecer quaisquer raízes stdlib e propriedade necessárias; o Python não adiciona raiz stdlib empacotada para esse modo. Crie uma nova sessão para substituir o snapshot. Um catálogo de vinculações pertencente ao ambiente rejeita registro local, portanto combine vinculações antes de publicá-lo. `None` ou `0` seleciona a configuração comum; endereços arbitrários são inválidos. Consulte `RuntimeCapabilities.MODULE_ENVIRONMENT` para verificar suporte.

`set_compile_processing_service(handle)` anexa um serviço de processamento geral do SDK nativo com as mesmas regras de ociosidade, thread criadora e tempo de vida do serviço de anotações. `None` ou `0` o limpa. Sua capacidade é `CompileCapabilities.GENERAL_PROCESSING`; configure extensões de compilação de script separadamente com `set_script_compile_extensions(...)`.

## Closures e armazenamento estático local

Valores de função de script suportam capturas inicializadas e `mutable`.
`Value.clone()` e `retain_callable()` compartilham o ambiente de closure
existente; avaliar a lambda novamente cria um ambiente separado. Capturas por
referência retêm seu armazenamento após o retorno da função de script criadora.
Um chamável retido torna-se inválido quando sua sessão fecha.

Variáveis `static` locais pertencem a um estado de execução. Operações comuns
`call()` criam estados novos; `hot_reload_enabled=True` retém o estado entre
chamadas. Fechar a sessão libera seu estado estático retido. O [Python AOT](aot.md)
autônomo rejeita lambdas de código-fonte e declarações `static` locais.

## Argumentos de seleção de backend de sessão

`Session.set_vm_backend` / `set_jit_backend`

Esses setters de Session aceitam um arquivo/diretório compatível ou um ID de backend instalado quando o ambiente de módulo fornecido provê seu resolvedor. `auto` solicita candidatos do ambiente; para VM, pode usar o fallback retido do produto. `none` ou uma string nativa vazia desabilita a seleção; `None` / `""` mapeiam para essa solicitação vazia. Em uma nova sessão, omitir uma configuração de backend permite seleção pelo ambiente; isso difere de limpar explicitamente essa configuração. Ao reconfigurar uma sessão existente, omitir a seleção de VM preserva seu domínio de execução. Uma seleção explícita com falha preserva o backend anterior. Defina na thread criadora ociosa; alterações de VM devem preceder a execução porque o domínio permanece congelado após Clear/reload. A seleção JIT continua independente da política de execução VM/Mixed/JIT.

As regras unificadas de seleção automática, explícita e desabilitada estão documentadas em [Seleção de backend de serviço](../../../../../../../VeroScript/Resources/Docs/User/pt-BR/introduction.md#backend-selection).

<!-- docs-navigation -->

---

[Documentação do usuário](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../en-US/session.md) · [de-DE](../de-DE/session.md) · [es-ES](../es-ES/session.md) · [fr-FR](../fr-FR/session.md) · [it-IT](../it-IT/session.md) · [ja-JP](../ja-JP/session.md) · [ko-KR](../ko-KR/session.md) · [pt-BR](session.md) · [ru-RU](../ru-RU/session.md) · [zh-CN](../zh-CN/session.md) · [zh-TW](../zh-TW/session.md)
