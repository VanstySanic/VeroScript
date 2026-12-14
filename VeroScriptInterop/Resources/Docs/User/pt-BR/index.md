# Interop SDK

## Compatibilidade das estatísticas de JIT

Defina `struct_size` como `sizeof(vs_interop_jit_stats)` antes de chamar `vs_interop_session_get_last_jit_stats`. Buffers curtos e tamanhos zero são rejeitados. `native_typed_loop_executions` conta invocações de kernels nativos de laço tipado, inclusive aquelas que terminam após reportar uma falha de execução visível ao código-fonte. Não é um contador de sucessos.

`native_leaf_executions`, `native_cfg_executions`, `bridge_executions`, `linear_executions` e `vm_trampoline_executions` contam entradas executáveis comuns reais, inclusive entradas que terminam por erro ou transferência de controle. Os campos `*_entries` correspondentes contam artefatos compilados. Esses são contadores da última execução; um acerto de cache aquecido pode executar sem compilar. `scalar_native_fast_path_calls` conta chamadas de caminho rápido nativo do host. Chamadas diretas e invocações de laço tipado são eventos aninhados e não devem ser somados como chamadas de função independentes.

A API C expõe estatísticas agregadas. Snapshots diagnósticos opcionais por função, motivos de fallback e temporização estão disponíveis atualmente via Core/C++; a política JIT em C não habilita essa coleta.

`VeroScriptInterop` é uma ABI de processo neutra em relação à linguagem para C, Python, C#, Rust e outros adaptadores. Ela expõe sessões, valores, chamadas, bindings e pacotes do VeroScript sem depender de layouts de objetos C++ nem de tipos da STL. Para incorporação direta em C++, comece com [Integração de host](../../../../../Extensions/Language/Cpp/Resources/Docs/User/pt-BR/embedding.md); para uma fronteira entre linguagens ou uma biblioteca dinâmica estável, use o SDK descrito aqui.

Assinaturas de funções, layouts de estruturas, constantes e disponibilidade de recursos são definidos pelo cabeçalho público distribuído. Esta página explica os contratos e padrões de uso; consulte esse cabeçalho para a lista completa de declarações.

## ABI e instalação

O SDK fornece um cabeçalho público `VeroScriptInterop.h` válido em C11 e C++17:

```c
#define VS_INTEROP_ABI_VERSION UINT32_C(0x00000102)
```

Este lançamento estabelece a ABI 0.1.2 como a linha de base completa. Os 16 bits superiores codificam a versão major; os 8 bits seguintes codificam a versão minor e os 8 bits inferiores codificam a versão patch. Os bindings exigem correspondência exata de versão. Estruturas de descritor e de saída começam com `struct_size`; revisões futuras compatíveis adicionam campos ao final. Visualizações fixas de string e pares chave/valor intencionalmente não possuem `struct_size` porque seu layout é fixado pelo cabeçalho.

O pacote do SDK fornece a biblioteca de runtime, o cabeçalho C11 e o alvo importado do CMake. Um adaptador não precisa dos cabeçalhos C++ do VeroScript nem de uma ABI da STL.

```cmake
find_package(VeroScriptInterop CONFIG REQUIRED)
target_link_libraries(MyAdapter PRIVATE VeroScript::VeroScriptInterop)
```

No Windows, implante as DLLs de runtime do SDK, os recursos de localização e os avisos de licença do runtime ao lado do executável do seu host. Preserve esses arquivos ao distribuir o aplicativo; copiar apenas `VeroScriptInterop.dll` omite suas dependências de implantação. Obtenha exemplos de integração separadamente nas referências de documentação/código-fonte.

## Modelo de objetos opacos

A interface usa identificadores (handles) opacos. Adaptadores não devem inspecionar seu layout nem liberar memória gerenciada pelo módulo com o alocador do sistema.

| Handle | Finalidade |
| --- | --- |
| `vs_interop_session` | Sessão isolada de carregamento, compilação, execução e chamadas. |
| `vs_interop_value` | Valor escalar, objeto, contêiner, função ou objeto de host de script. |
| `vs_interop_callable` | Invocável (callable) de script retido além do callback nativo atual. |
| `vs_interop_call_context` | Lê argumentos de callback nativo, grava argumentos de referência e executa chamadas aninhadas locais ao callback. |
| `vs_interop_buffer` | Texto de erro, bytes de pacote ou saída de serialização gerenciados pelo módulo; libere com `vs_interop_buffer_destroy`. |
| `vs_interop_package` | Pacote `.vsapp`/`.vslib` validado em memória. |
| `vs_interop_intercept_context` | Receptor, destino resolvido e argumentos para um interceptador de instância. |
| `vs_interop_generic_type_context` | Define um tipo de valor de host genérico concreto, membros e protocolos. |
| `vs_interop_external_serialize_context` / `deserialize_context` | Contextos para callbacks externos de serialização e desserialização de objetos. |

O menor fluxo em C consiste em: criar uma sessão, aplicar a configuração, carregar código-fonte ou arquivo, executar, ler diagnósticos e destruir.

```c
#include "VeroScriptInterop.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

static vs_interop_string_view view(const char* text)
{
	vs_interop_string_view result;
	result.data = text;
	result.size = (uint64_t)strlen(text);
	return result;
}

int main(void)
{
	vs_interop_session* session = NULL;
	vs_interop_session_options options = {0};
	options.struct_size = sizeof(options);

	if (vs_interop_session_create(&options, &session) != VS_INTEROP_STATUS_OK)
	{
		return 1;
	}

	const vs_interop_string_view source = view(
		"int main()\n"
		"{\n"
		"\tprint(\"hello\");\n"
		"\treturn 0;\n"
		"}");
	vs_interop_run_result load = {0};
	load.struct_size = sizeof(load);

	const vs_interop_status load_status = vs_interop_session_load_source(
		session,
		source,
		view("main.vs"),
		&load);

	if (load_status != VS_INTEROP_STATUS_OK || !load.success)
	{
		vs_interop_session_destroy(session);
		return 2;
	}

	vs_interop_run_result run = {0};
	run.struct_size = sizeof(run);
	const vs_interop_status run_status = vs_interop_session_run(
		session,
		VS_INTEROP_RUN_SCRIPT,
		&run);

	const int result = run_status == VS_INTEROP_STATUS_OK && run.success ? 0 : 3;
	vs_interop_session_destroy(session);
	return result;
}
```

O script é passado com escape de string em C. Scripts reais devem seguir a convenção do projeto de indentação com Tab, chaves em linhas próprias e um ponto de entrada `int main`.

## Status, diagnósticos e semântica de saída

Todas as chamadas retornam valores `vs_interop_status` explícitos. Os status mais comuns incluem:

| Constante | Significado |
| --- | --- |
| `VS_INTEROP_STATUS_OK` | A chamada foi concluída. |
| `VS_INTEROP_STATUS_INVALID_ARGUMENT` | Um argumento de handle, ponteiro, visualização de string ou array é inválido. |
| `VS_INTEROP_STATUS_WRONG_THREAD` | Uma regra de thread da sessão ou do objeto foi violada. |
| `VS_INTEROP_STATUS_ENGINE_ERROR` | Falha no carregamento ou na execução. |
| `VS_INTEROP_STATUS_TYPE_MISMATCH` | O tipo de valor ou tipo de host não corresponde. |
| `VS_INTEROP_STATUS_CALLBACK_ERROR` | Um callback de host reportou falha. |
| `VS_INTEROP_STATUS_UNSUPPORTED` | A compilação atual não oferece a capacidade. |
| `VS_INTEROP_STATUS_OUT_OF_MEMORY` / `BUFFER_TOO_SMALL` / `INTERNAL_ERROR` | Falha de recursos, buffer de saída ou erro interno. |

`vs_interop_run_result` contém `struct_size`, `success`, `exit_requested`, `exit_code` e `diagnostic_count`:

- `success` informa compilação/execução normal, não se `exit_code` é zero;
- um `int main` bem-sucedido pode retornar um código de saída diferente de zero;
- `exit_requested` é definido apenas por um `exit(n)` explícito, incluindo `exit(0)`;
- um retorno comum de `int main` não define `exit_requested`;
- em caso de falha, `exit_code` é um código de erro do mecanismo ou da API, e não um código de saída normal do script.

Use `vs_interop_session_diagnostic_count` e `vs_interop_session_get_diagnostic` para ler diagnósticos. Cada diagnóstico possui `message`, `message_id`, `file_label`, `line` e `column`; argumentos podem ser lidos e formatados com as funções de argumentos de diagnóstico e `format_diagnostic`. As visualizações de string retornadas têm o tempo de vida documentado para a operação de sessão proprietária.

## Localização

A localização do Interop é mantida pelo núcleo como um único estado para todo o processo, e as próprias operações de localização são thread-safe. Não se trata de uma configuração independente em cada `vs_interop_session`. Uma alteração de idioma afeta diagnósticos formatados pelo núcleo após a alteração, incluindo `vs_interop_session_format_diagnostic`.

| Função | Finalidade |
| --- | --- |
| `vs_interop_locale_set_language` | Seleciona um idioma carregado a partir de uma tag BCP 47 canônica ou normalizável; retorna `VS_INTEROP_STATUS_OK` em caso de sucesso. |
| `vs_interop_locale_get_language` | Retorna a tag de cultura canônica que efetivamente correspondeu, como `en-US` ou `zh-CN`. |
| `vs_interop_locale_translate` | Retorna texto traduzido em UTF-8 gerenciado pelo módulo usando os catálogos carregados no processo; mensagens em inglês desconhecidas são copiadas sem alteração. Libere com `vs_interop_buffer_destroy`. |
| `vs_interop_locale_get_available_languages` | Retorna um buffer JSON em UTF-8 gerenciado pelo módulo contendo as tags de cultura canônicas atualmente carregadas. |
| `vs_interop_locale_load_catalog_directory` | Valida e substitui toda a árvore de localização do processo. |
| `vs_interop_locale_merge_catalog_directory` | Valida uma árvore e a mescla nos catálogos ativos; `override_existing != 0` substitui IDs de mensagem existentes. |

O diretório deve usar o layout `<culture>/<component>.json` descrito em [Localização de diagnósticos](../../../../../VeroScript/Resources/Docs/User/pt-BR/localization.md) e deve incluir uma linha de base `en-US` completa. Quando a validação ou o carregamento do catálogo falha, `load_catalog_directory` e `merge_catalog_directory` retornam `VS_INTEROP_STATUS_ENGINE_ERROR` e gravam um buffer de erro gerenciado pelo módulo em `out_error`; argumentos inválidos, falhas de alocação e exceções internas usam seus status correspondentes. Libere o buffer de erro e o buffer JSON de idiomas disponíveis com `vs_interop_buffer_destroy`. A visualização de string retornada por `vs_interop_locale_get_language` não pertence ao adaptador; copie-a quando precisar retê-la.

```c
/* O auxiliar view(...) do fluxo mínimo acima é reutilizado aqui. */
int ConfigureLocale(void)
{
	vs_interop_buffer* error = NULL;
	if (vs_interop_locale_load_catalog_directory(
			view("localization"),
			&error) != VS_INTEROP_STATUS_OK)
	{
		if (error != NULL)
		{
			vs_interop_buffer_destroy(error);
		}
		return 1;
	}

	if (vs_interop_locale_set_language(view("zh-CN")) != VS_INTEROP_STATUS_OK)
	{
		return 2;
	}
	return 0;
}
```

`vs_interop_locale_get_available_languages` retorna um array JSON contendo as tags de cultura canônicas atualmente carregadas. Um adaptador deve usar esse array retornado para preencher um seletor de idiomas sem varrer novamente o sistema de arquivos do host.

Adaptadores devem verificar se `vs_interop_get_capabilities()` contém `VS_INTEROP_CAP_LOCALIZATION` antes de chamar essas exportações opcionais. Catálogos podem ser carregados antes da criação de sessões ou enquanto o processo está em execução, mas um host que compartilhe um único processo entre threads ou sessões deve definir quando alterações de idioma são permitidas para que um mesmo lote de interface não misture idiomas.

## Configuração da sessão

`vs_interop_session_apply_config` aceita `vs_interop_config`:

| Campo | Finalidade |
| --- | --- |
| `import_paths` | Caminhos comuns de busca de módulos. |
| `implicit_import_paths` | Arquivos importados implicitamente em cada módulo de código-fonte; isso não edita nem reexporta declarações de origem. |
| `script_args` | Argumentos passados para `main(string[] args)`. |
| `defines` | Macros semelhantes a objetos ou definições de compilação condicional. |
| `stdlib_search_paths` | Raízes de busca da biblioteca padrão. |
| `source_overlays` | Sobreposições de caminho/código-fonte em memória. |
| `bytecode_cache_directory`, `use_bytecode_cache` | Local e chave de ativação do cache de bytecode. |
| `max_call_depth` | Limite de recursão/profundidade de chamada por execução; `0` usa o ambiente ou o padrão. |
| `max_instructions` | Número máximo de instruções de VM por execução; `0` significa ilimitado. |
| `timeout_milliseconds` | Limite de tempo real (wall-clock) de execução; `0` significa ilimitado. |
| `execution_backend` | `VM = 0`, `Mixed = 1`, `JIT = 2`. |
| `predefined_macros` | Macros estruturadas semelhantes a funções com nome, parâmetros, corpo, nome de origem e flag variádica. |
| `allow_circular_imports` | Indica se importações cíclicas são permitidas; habilitado por padrão. |
| `allow_project_wide_access` | Indica se declarações não exportadas podem ser compartilhadas em todo o projeto; desabilitado por padrão. |
| `enable_execution_control` | Instala o token cooperativo de cancelamento; uma configuração bem-sucedida redefine uma solicitação anterior de cancelamento. |
| `capability_policy_enabled` | Habilita a política de efeitos colaterais da biblioteca padrão. |
| `allowed_script_capabilities` | Máscara de bits de `FILE_READ`, `FILE_WRITE`, `FILE_DELETE`, `ENVIRONMENT_READ`, `ENVIRONMENT_WRITE`, `CONSOLE_INPUT`, `CONSOLE_OUTPUT`, `TASK_SPAWN` e `PROCESS_DIRECTORY_CHANGE`. Usada apenas quando a política está habilitada. `chdir` exige tanto `ENVIRONMENT_WRITE` quanto `PROCESS_DIRECTORY_CHANGE`. |

`max_instructions` e `timeout_milliseconds` são limites cooperativos por execução; zero desabilita o limite correspondente. Um limite diferente de zero ou `enable_execution_control` exige verificações cooperativas na VM ou em um caminho JIT controlado elegível. O modo Mixed governado usa a VM por padrão; defina `vs_interop_jit_policy.enable_controlled_mixed` somente após medir a carga de trabalho de destino. A seleção explícita de JIT é independente dessa opção. Consulte o bit `VS_INTEROP_JIT_CAP_CONTROLLED_EXECUTION` do backend selecionado e o contador `controlled_native_executions` da última execução; entradas não suportadas ou com preferência por VM mantêm o fallback governado para VM. `vs_interop_session_request_cancel` é thread-safe e solicita o cancelamento de uma sessão com controle de execução habilitado. Ela retorna `VS_INTEROP_STATUS_INVALID_ARGUMENT` quando o controle de execução não está habilitado e não encerra à força um callback nativo já em andamento. Mantenha a sessão viva até que a solicitação retorne.

Quando `capability_policy_enabled` é diferente de zero, apenas os bits em `allowed_script_capabilities` são concedidos às funções integradas da biblioteca padrão. Callbacks de host ficam fora dessa política e devem impor sua própria autorização. Verifique `VS_INTEROP_CAP_EXECUTION_GOVERNANCE` antes de depender desses recursos opcionais de governança.

`vs_interop_jit_policy` controla limiares de aquecimento (hotness) do backend misto, máximo de tentativas de compilação, capacidade do cache e orçamento de compilação antecipada (eager-compile). `vs_interop_session_get_last_jit_stats` retorna os contadores mais recentes de compilação, cache, despacho, fallback, pular por orçamento, caminho rápido e `direct_native_calls`. `direct_native_calls` conta chamadas JIT com escopo de geração que alcançaram outra entrada nativa sem passar pela ponte de valores da VM.

### Cache reutilizável de código da sessão

Primeiro verifique `VS_INTEROP_CAP_SESSION_JIT_CACHE`. Essa capacidade opcional expõe `vs_interop_jit_cache_limits` e `vs_interop_jit_cache_stats`, juntamente com as funções de definir/obter limites e obter estatísticas da sessão. Inicialize `struct_size` para cada estrutura extensível fornecida ou recebida. Os limites padrão são 8 MiB de código nativo e 32 MiB de payload total retido; um limite igual a zero desabilita a retenção para aquele recurso. Esse cache é separado do cache de bytecode e retém código compilado para execuções comuns elegíveis de `Run`, `EvalOnce` e chamadas de função. Suas estatísticas são valores cumulativos estabilizados do contexto, não medições em tempo real nem de memória do processo inteiro. Reconfiguração ou invalidação de contexto limpa o código retido, enquanto um limite de recurso recorre com segurança à execução em VM sem alterar a semântica do script.

Para reutilização, `vs_interop_jit_policy.reuse_session_code` deve ser diferente de zero (o padrão). Um orçamento de política igual a zero em `max_compile_attempts` ou `max_cached_entries` significa ilimitado para aquele contador; limites de retenção de código nativo e payload continuam válidos.

A elegibilidade exige um backend efetivo que não seja VM e uma revisão de binding estável. Sessões persistentes e de hot-reload podem reutilizar código vinculado à geração. Alterações em bindings nativos, interceptadores de instância ou callbacks de mutação invalidam o código retido. Depuração, inicialização retida e limpeza limitada usam a VM. A execução governada pode reter código controlado compatível e sua identidade de governança entre chamadas; isso não redefine a cota de compilação do contexto.

### Macros públicas e pacotes

`defines` e `predefined_macros` inicializam cada módulo de código-fonte. `#define` é privada; `#export define` publica a definição final do módulo (a grafia legada `#define_export` é rejeitada em tempo de compilação na 0.8.1). Um `import` explícito ativa macros públicas após sua string de caminho; `export import` e `#include` também as reexportam. `implicit_import_paths` expõe apenas declarações. Essas regras também se aplicam a `source_overlays`. Macros públicas semelhantes a funções expandem-se no ambiente do chamador e não capturam macros auxiliares privadas. Origens diferentes com o mesmo nome de macro entram em conflito; use `#undef` antes de substituir uma. Um fechamento cíclico de dependências de código-fonte contendo qualquer `#export define`, inclusive uma diretiva inativa, é rejeitado independentemente de `allow_circular_imports`.

Pacotes de biblioteca compilados pela ABI C retêm macros públicas com qualquer valor de `strip_debug_info`. Exportações condicionais são fixadas em tempo de compilação; `defines` do consumidor não as reavaliam. Pacotes de aplicativo não carregam macros públicas. O bytecode usa um identificador fixo `VSBC` e uma versão de formato separada que deve corresponder exatamente no carregamento; recompile a partir do código-fonte pacotes e caches contendo `VRS\0` / `VRS\1` / `VRS\2` / `VRS\3` / `VRS\4`. A ABI C pública continua sendo 0.1.2. Recompile backends JIT independentes contra o núcleo atual; impressões digitais/layouts de cabeçalho incompatíveis são rejeitados durante o carregamento.

## Tipos e valores

`vs_interop_value_create_array` canonicaliza o tipo de elemento e verifica cada valor. Um slot de objeto aceita um objeto derivado de script que implemente sua classe base ou interface declarada, usando os metadados de módulo do próprio valor de origem. Declarações de contêiner permanecem invariantes: isso não torna `array<Derived>` atribuível a `array<Base>` e não adiciona conversões implícitas numéricas nem de contêineres.

`vs_interop_native_type_desc` descreve recursivamente tipos de retorno, parâmetros e argumentos de tipo de contêineres para funções e membros de host. Os tipos nativos públicos incluem:

| Categoria | Identificadores de tipo |
| --- | --- |
| Escalares | `VOID`, `BOOL`, `INT32`, `UINT32`, `INT64`, `UINT64`, `FLOAT`, `DOUBLE`, `INT8`, `UINT8`, `INT16`, `UINT16`, `STRING`. |
| Host e enum | `HOST_OBJECT`, `ENUM`; o campo de nome carrega um tipo de host, nome de enum ou assinatura de função. |
| Contêineres | `ARRAY`, `MAP`, `SET`, `QUEUE`, `STACK`, `ORDERED_MAP`, `DEQUE`, `CHANNEL`, `MULTI_MAP`, `ORDERED_MULTI_MAP`, `PRIORITY_QUEUE`, `MULTI_SET`, `ORDERED_MULTI_SET`. |
| Invocável | `FUNCTION`. |

`vs_interop_value_kind` distingue adicionalmente `OBJECT`, `NATIVE_ARRAY`, `WSTRING`, `FUNCTION` e `HOST_OBJECT`. Valores numéricos de largura fixa são tipos distintos: `FLOAT` é binary32, `DOUBLE` é binary64, e `INT8`/`UINT8`/`INT16`/`UINT16` não devem ser reduzidos a `INT32` nem a um `int` C sem sinal por um adaptador.

Use pares de funções `vs_interop_value_set_*`/`get_*` para escalares. Texto UTF-8 usa `vs_interop_string_view` delimitado por comprimento; strings largas usam unidades de código UTF-16 mais um comprimento explícito. Valores podem ser criados, clonados, redefinidos e destruídos. `clone` copia a semântica de referência do wrapper de valor; não faz cópia profunda automática do payload de um contêiner ou objeto. Use `vs_interop_value_assign(destination, source)` para copiar um valor de runtime completo em um destino gravável preservando a semântica de identidade de contêineres e objetos. A operação rejeita destinos emprestados somente leitura.

Arrays, filas, pilhas, deques, mapas, conjuntos e canais possuem operações dedicadas de criação, contagem, leitura, pertinência (`contains`), envio, recebimento e fechamento. Chaves de mapas e conjuntos suportam os tipos de chave da linguagem, incluindo inteiros e strings suportados, enums com escopo, valores de host e objetos de classe de script. Objetos de script são comparados por identidade. Um objeto derivado pode ser usado com sua classe base de script como tipo de chave declarado. Valores de host usam identidade por padrão ou um protocolo registrado de igualdade e hash. Uma chave ausente em mapa retorna sucesso com `out_found == 0` e preserva o valor de saída. Para contêineres com chaves de struct de script, o C Interop oferece suporte a `count` e enumeração, enquanto a busca por chave (`vs_interop_value_map_get`, `vs_interop_value_set_contains`) e a criação no lado C (`vs_interop_value_create_map*`, `vs_interop_value_create_set*`) retornam explicitamente `VS_INTEROP_STATUS_UNSUPPORTED`. Receber de um canal aberto pode bloquear. Fechar um canal acorda quem aguarda.

## Tipos de valor na ABI

A ABI 0.1.2 inclui os tipos de valor `NULL`, `MULTI_MAP`, `ORDERED_MULTI_MAP`, `PRIORITY_QUEUE`, `MULTI_SET` e `ORDERED_MULTI_SET`. Use `vs_interop_value_set_null` e `vs_interop_value_is_null` para o `null` do script; `null` é um tipo de valor real, não um handle inválido. Chamadas nativas tipadas podem normalizar um valor `null` de objeto de host para a referência anulável de host declarada.

`vs_interop_value_create_sequence` aceita `PRIORITY_QUEUE` além de arrays, filas, pilhas e deques. Sua entrada aceita ordem arbitrária de inserção e a VM a normaliza conforme a semântica de fila de prioridade. Use `vs_interop_value_create_map_kind` para variantes comuns e multimap; multimaps preservam todas as associações repetidas de chave/valor, enquanto mapas comuns substituem uma chave duplicada. Use `vs_interop_value_create_set_kind` para variantes comuns e multiset; multisets preservam elementos duplicados.

`vs_interop_value_set_host_object_ex` adiciona um callback opcional `vs_interop_host_object_is_type`. O callback informa se um payload é compatível com um tipo de host esperado durante validação de sobrecarga ou de tipo. Ele não deve lançar exceções, reter a visualização emprestada do nome do tipo nem atravessar a fronteira da ABI com uma exceção. O construtor legado de objeto de host equivale à forma estendida sem callback de subtipo.

## Bindings nativos e chamadas

Adaptadores podem registrar:

- `vs_interop_session_register_native` para uma função nativa compacta;
- `vs_interop_session_register_host_function` para tipos de retorno estruturados, parâmetros, documentação, nomes de parâmetros, anotações e metadados genéricos;
- `vs_interop_session_register_host_type`, `vs_interop_session_register_host_member` e `vs_interop_session_register_host_protocol` para enums, structs, classes, construtores, métodos, propriedades, campos, membros estáticos, operadores, clonagem, igualdade, hashing e fábricas de subclasses.

As flags de parâmetro são flags de bits: `VS_INTEROP_PARAM_REF = 0x01` e `VS_INTEROP_PARAM_CONST_REF = 0x02`. `const ref` deve incluir o bit de referência. Callbacks de host podem ler argumentos, acessar argumentos mutáveis, obter `host_this` e a geração do programa, e executar invocação local ao callback de uma função de script ou de um invocável retido por meio de `vs_interop_call_context`.

Chamadas a funções de script, métodos, construtores, campos e globais usam:

| Capacidade | Funções representativas |
| --- | --- |
| Funções livres e métodos | `vs_interop_session_call_function`, `vs_interop_session_call_method`. |
| Ignorar interceptador | `vs_interop_session_call_method_bypassing_interceptor`. |
| Consultas | `vs_interop_session_has_function`, `vs_interop_session_has_method`. |
| Objetos e membros | `vs_interop_session_construct_object`, `vs_interop_session_get_field`, `vs_interop_session_set_field`, `vs_interop_session_get_global`, `vs_interop_session_set_global`. |
| Invocáveis retidos | `vs_interop_session_retain_callable`, `vs_interop_callable_invoke`, `vs_interop_callable_destroy`, `vs_interop_callable_is_valid`. |

Handles de argumentos devem ser graváveis porque chamadas bem-sucedidas confirmam os valores finais de `ref`/`out` de volta nesses handles. Argumentos por valor e `const ref` não são gravados de volta. Os argumentos são validados antes de o script executar, portanto argumentos inválidos não podem falhar após produzir efeitos colaterais no script. Um valor somente leitura emprestado de um contexto de callback nativo deve ser clonado antes de ser retido ou passado a uma chamada aninhada.

## Reflexão, interceptação e pontos de extensão

Sessões podem exportar duas visualizações JSON:

- `vs_interop_session_export_bindings_json` contém funções, tipos de host, membros, metadados de contêineres, flags de parâmetros, nomes de parâmetros, documentação e anotações para adaptadores de IDE, LSP e análise estática;
- `vs_interop_session_export_reflection_json` contém tipos do módulo carregado, campos, métodos, globais e metadados de declaração para ferramentas de runtime.

Um vocabulário de anotações descreve nomes e argumentos suportados; instâncias de anotação descrevem quais declarações efetivamente carregam essas anotações. São conceitos de dados separados.

A sessão também pode registrar:

- `vs_interop_session_set_instance_call_interceptor`, retornando `UNHANDLED`, `HANDLED` ou `FAILED`; `proceed` usa o destino e a sobrecarga já resolvidos;
- `vs_interop_session_set_mutation_callback` para escritas em campos, adições, remoções, atribuições e limpezas em contêineres, com tipo de objeto, campo, valor e geração de mutação;
- `vs_interop_session_apply_class_defaults` para padrões de classe fornecidos pelo host;
- `vs_interop_session_register_generic_host_type_template` e `vs_interop_session_instantiate_generic_host_type` para tipos de valor de host criados de forma síncrona por callback;
- `vs_interop_session_register_type_alias` para aliases transparentes de host;
- `vs_interop_session_register_external_serializer`, `vs_interop_session_serialize_object`, `vs_interop_session_deserialize_object` e `vs_interop_session_enumerate_object_references` para codificação externa, decodificação e travessia recursiva de referências.

Um desserializador externo pode adicionar atribuições nomeadas de campos a uma transação temporária, mas não pode acessar diretamente o armazenamento de objetos de script. Metadados desconhecidos de pacote de host são preservados byte a byte.

## Pacotes e hot reload

<a id="package-container-format"></a>

Um `.vslib` é uma imagem de biblioteca do Core. Uma imagem bruta de aplicativo do Core é o payload compilado dentro de um contêiner ZIP padrão `.vsapp`. Com o suporte a Application habilitado, as APIs de bytes de pacote também aceitam ZIPs comuns de aplicativo e compilações de aplicativo retornam contêineres ZIP; sem ele, compilações de aplicativo retornam imagens brutas do Core. Para ambiente de host explícito, assinatura ou opções de proteção, use a API de carregamento de Application. Os bytes canônicos assinados do pacote são os bytes originais do contêiner para um contêiner de aplicativo retido, ou os bytes canônicos do Core para uma imagem bruta. A análise (parsing) não estabelece confiança no publicador.

O Interop pode ler, validar, compilar e executar pacotes `.vsapp` e `.vslib` em memória:

- `vs_interop_package_read` executa validação de formato, versão e estrutura do núcleo;
- `vs_interop_package_get_kind`, `vs_interop_package_get_name`, `vs_interop_package_get_version`, `vs_interop_package_metadata_count` e `vs_interop_package_get_metadata` leem informações do pacote;
- `vs_interop_package_get_canonical_signed_bytes` retorna bytes emprestados estáveis entre plataformas; o host deve verificar assinaturas antes de cruzar uma fronteira de confiança;
- `vs_interop_session_load_package` carrega um pacote de aplicativo ou biblioteca;
- `vs_interop_session_reload_package` recarrega de forma transacional e consome o módulo somente em caso de sucesso;
- `vs_interop_session_build_package_file` compila bytes de pacote em memória.

Pacotes e caches de bytecode produzidos pelo layout de desenvolvimento anterior usam um número mágico (magic) de bytecode mais antigo. Recompile-os a partir do código-fonte antes de carregá-los com o runtime atual; `vs_interop_package_read` rejeita o layout antigo.

Habilite o hot reload de código-fonte com `vs_interop_session_set_hot_reload_enabled`. `vs_interop_session_reload` e `vs_interop_session_reload_package` podem preparar uma substituição para inicialização na próxima execução. Se `VS_INTEROP_CAP_RELOAD_STATUS` estiver definido, inicialize `vs_interop_reload_status.struct_size` e consulte `vs_interop_session_get_reload_status` na thread criadora. `PENDING` significa que o candidato está preparado e a geração anterior ainda está confirmada. `ROLLED_BACK` restaura a geração anterior. `APPLIED_WITH_ERRORS` mantém o candidato confirmado após um erro posterior de execução ou limpeza. `RESET_REQUIRED` exige limpar a sessão e carregar o programa novamente. Se `vs_interop_session_clear` reportar uma reversão não estabilizada, destrua e recrie a sessão. Use `operation_id` para correlacionar snapshots ao longo da estabilização.

Globais compatíveis, campos e identidade de objetos podem migrar. Alterações de tipo incompatíveis, canais ativos e closures com captura podem impedir a migração. Libere valores C gerenciados vinculados ao módulo atual antes de substituí-lo. Efeitos colaterais nativos ficam fora da transação do script.

## Threads, empréstimo e destruição

Adaptadores devem observar estes limites:

- criação da sessão, APIs comuns da sessão e destruição final são restritas à thread criadora;
- destruição em thread incorreta retorna `VS_INTEROP_STATUS_WRONG_THREAD` sem consumir o handle;
- um invocável retido com `owner_thread_only == 0` pode ser invocado a partir de outra thread somente quando o host serializa todo acesso à sessão; a sessão em si continua não sendo thread-safe;
- callbacks acionados pela execução de script podem originar-se em threads worker da VM e podem se sobrepor, portanto runtimes externos devem adquirir seu próprio bloqueio de runtime e sincronizar estado compartilhado;
- contextos de callback, visualizações de string, visualizações de elementos de contêineres e argumentos de metadados de host são emprestados pela duração documentada do callback ou operação; copie strings ou clone valores antes de retê-los;
- strings, bytes e visualizações gerenciados pelo módulo não devem ser liberados pelo adaptador; objetos `vs_interop_buffer` gerenciados pelo módulo são liberados apenas com `vs_interop_buffer_destroy`;
- callbacks externos não devem propagar exceções através da ABI C; armazene o erro no contexto e retorne `VS_INTEROP_CALLBACK_ERROR`;
- tempos de vida de valores, objetos e contêineres seguem a semântica de referência do VeroScript; copiar uma estrutura C não é uma operação de cópia profunda.

## Negociação de capacidades e compatibilidade

`vs_interop_get_capabilities()` informa bits opcionais de capacidade para pacotes, hot reload, bindings de host, JSON de bindings, JSON de reflexão, interceptação de instância, callbacks de mutação, valores de contêiner, invocáveis retidos, tipos genéricos de host, serialização externa, diagnósticos JIT, localização, primitivos numéricos distintos, enumeração de contêineres, governança de execução, cache reutilizável de código de sessão, seleção explícita de backend e inicialização única (one-shot). Verifique primeiro a ABI e depois as capacidades antes de chamar exportações opcionais. A descoberta de capacidades não altera `VS_INTEROP_ABI_VERSION`.

`vs_interop_get_capabilities()` anuncia recursos da API do processo, incluindo `VS_INTEROP_CAP_JIT_BACKEND_SELECTION`. Seu resultado global não define `VS_INTEROP_CAP_NATIVE_JIT` nem `VS_INTEROP_CAP_NATIVE_TYPED_LOOPS`: não existe backend implícito. Consulte `vs_interop_session_get_jit_backend_info` e inspecione `native_code`, `VS_INTEROP_JIT_CAP_NATIVE_CODE` e `VS_INTEROP_JIT_CAP_NATIVE_TYPED_LOOPS` para o backend selecionado na sessão. A string de plataforma do host não comprova capacidade nativa. A estrutura `vs_interop_jit_stats` atual inclui `cost_model_vm_fallbacks` e `native_typed_loop_executions`.

As regras de compatibilidade não alteram assinaturas existentes, valores de enumeração nem layouts de estruturas publicados. Novos campos de estrutura são adicionados ao final e protegidos por `struct_size`. Adaptadores podem registrar `vs_interop_get_runtime_version` e `vs_interop_get_host_platform` para diagnósticos em vez de fixar layouts de plataforma no código.

O SDK não prescreve política para Python, C#, Rust, Unreal ou AOT e não empacota esses runtimes. Ele depende da superfície pública de incorporação `VeroScriptCpp` sem alterar o núcleo da linguagem. Para pontos de entrada em memória seguros para navegador, consulte [WebAssembly/WASM SDK](../../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/pt-BR/index.md). Para o formato do catálogo de bindings em nível de campo, consulte [Bindings de host](../../../../../Extensions/Language/Cpp/Resources/Docs/User/pt-BR/bindings.md).

## Modos de execução

`VS_INTEROP_RUN_EVAL` mantém semântica de avaliação incremental. `VS_INTEROP_RUN_EVAL_ONCE`, anunciado por `VS_INTEROP_CAP_EVAL_ONCE`, executa o inicializador do módulo uma vez sem invocar `main` e permite que o backend JIT selecionado execute a inicialização. `VS_INTEROP_RUN_SCRIPT` invoca adicionalmente `main`. Defina a política de execução separadamente; sem um backend selecionado, Mixed usa a VM e JIT forçado falha antes da execução.

Em uma sessão comum, cada execução inicializa um estado novo; `EvalOnce` não faz execuções subsequentes pularem a inicialização. Sessões de hot-reload retêm globais inicializadas. A inicialização retida usa a VM. Execuções elegíveis usam o backend selecionado.

## Seleção explícita de JIT

Política de execução e seleção de backend são separadas. Sem um ambiente de módulos instalado, o Runtime não fornece nenhum módulo padrão: `mixed` usa a VM sem backend selecionado; `jit` forçado falha antes da execução. Selecione um arquivo de biblioteca ou diretório compatível instalado de forma independente com `vs_interop_session_set_jit_backend` enquanto a Session estiver ociosa em sua thread proprietária. `vs_interop_session_set_jit_backend(session, (vs_interop_string_view){NULL, 0})` desabilita a seleção. Uma substituição que falhe preserva o backend anterior. Use `vs_interop_session_get_jit_backend` / `vs_interop_session_get_jit_backend_info` para obter a identidade e as capacidades nativas efetivamente selecionadas; `backend-services` por si só é o contrato de serviço do Core. Depuração, inicialização retida e limpeza limitada usam a VM. O modo Mixed governado usa VM por padrão, a menos que `enable_controlled_mixed` esteja habilitado; o JIT explícito é independente dessa opção. Entradas controladas elegíveis podem usar JIT, com entradas não suportadas ou com preferência por VM recorrendo à VM mantendo as verificações. A descoberta de arquivos/diretórios e as regras de ABI estão descritas no guia de JIT.

Inicialize o `struct_size` da estrutura de informações antes de consultar. Suas visualizações de texto são emprestadas da fábrica selecionada; copie-as antes de alterar a seleção de backend ou destruir a Session.

[JIT](../../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/User/pt-BR/index.md)

## Memória gerenciada

API do host: `vs_interop_memory_*` / `vs_interop_session_set_memory_limits`. Consulte a referência de [`std::memory`](../../../../../VeroScript/Resources/Docs/User/pt-BR/standard-library/memory.md) para propriedade, cotas, expiração de visualizações e concessões (leases).

Descubra essa extensão aditiva com `VS_INTEROP_CAP_MEMORY`; layouts existentes e a versão da ABI permanecem inalterados. Forneça exatamente um contexto: uma `session` ociosa na thread proprietária, ou `call` durante seu callback nativo. Reentrância na sessão retorna `BUSY`; operações de callback usam as verificações de governança da VM ativa. Inicialize `struct_size` para limites, estatísticas e concessões. Cotas iguais a zero são ilimitadas. Aplicar configuração, `Run` e `Clear` preservam a contabilização das regiões retidas pelo host.

`from_array` exige elementos `uint8`; `to_array` e `clone` de memória copiam bytes de forma independente. Consultas de endereço exigem `VS_INTEROP_SCRIPT_CAP_MEMORY_ADDRESS` quando a política está habilitada; IDs de objeto e acesso limitado a bytes não exigem. Uma concessão de escrita exclui acesso concorrente a bytes; todas as concessões impedem redimensionamento e invalidação, e uma concessão de leitura exclui mutação de bytes. Sincronize o trabalho nativo antes de liberar o token exatamente uma vez. A liberação é thread-safe e permanece válida após a destruição da sessão. O registro externo bem-sucedido adota `owner`; seu callback executa uma vez na thread de liberação final. Em caso de falha, o host mantém a responsabilidade pelo proprietário. Mantenha seu código de callback e dados de usuário vivos até a liberação final.

## Anotações de compilação e severidade de diagnósticos

Verifique `vs_interop_get_compile_capabilities()` quanto a `VS_INTEROP_COMPILE_CAP_ANNOTATION_PROCESSING`. Hosts C++ nativos criam um serviço opaco com `CreateAnnotationProcessingService` de `VeroScriptInteropAnnotation.h` e um registro congelado, usando o Core SDK e a ABI de compilador/STL nativo correspondentes. Hosts C11 passam apenas o handle opaco. `vs_interop_annotation_service_retain` retorna outro handle gerenciado; libere cada um com `vs_interop_annotation_service_release`. Anexe na thread criadora ociosa com `vs_interop_session_set_annotation_service`. A sessão copia a configuração, portanto os handles do chamador podem ser liberados imediatamente; o `ApplyConfig` comum a preserva, e `NULL` a limpa explicitamente. Alterações de configuração a partir de callbacks de compilação ou de liberação do serviço são rejeitadas. Mantenha o código nativo e os dados de callback vivos até que todos os handles e sessões anexadas liberem o serviço. Handles são locais ao processo e não podem ser serializados.

O layout de diagnósticos existente e a ABI C 0.1.2 permanecem estáveis. Consulte a severidade com `vs_interop_session_get_diagnostic_severity`: `VS_INTEROP_DIAGNOSTIC_SEVERITY_ERROR`, `WARNING`, `INFORMATION` e `HINT` usam os valores 0, 1, 2 e 3 respectivamente com o mesmo prefixo. Consultas inválidas ou de thread estrangeira deixam a saída inalterada. Notas podem acompanhar compilações bem-sucedidas; use o status de resultado e a flag `success`. O texto de último erro seleciona o erro primário quando notas precedem uma falha.

## variant

<a id="exported-value-lifetime"></a>

Valores exportados pertencentes ao script são registrados como raízes da sessão. Leia e use-os na thread criadora. Liberar um wrapper em outra thread enfileira a limpeza para um ponto seguro do proprietário. Libere todos os snapshots gerenciados antes de substituir/recarregar/limpar um módulo; fechar a sessão invalida wrappers dependentes de módulo e executa a limpeza da linguagem. Caixas primitivas independentes permanecem utilizáveis após o fechamento. Nenhum mapeamento implícito a partir de `object`/`dynamic` do C# ou objetos Python arbitrários é realizado.

`VS_INTEROP_VALUE_VARIANT = 33`; `VS_INTEROP_NATIVE_VARIANT = 29`; `VS_INTEROP_CAP_VARIANT = 0x01000000`.

```c
vs_interop_value_set_variant_empty(box);
vs_interop_value_set_variant(session, box, type_name, payload);
vs_interop_variant_has_value(box, &present);
vs_interop_variant_get_type_name(box, &type_name);
vs_interop_variant_get(box, output);
```

Um destino `variant` conhecido encapsula implicitamente um valor concreto. A leitura usa `cast<T>` ou `try_cast<T>` explícitos; `variant_is<T>` testa o tipo exato armazenado sem conversão. `optional<T>` e `try_cast<T>` são internos do Core e não exigem importação de `core.vs`. `cast<T>` em um `variant` vazio falha; `try_cast<T>` em um `variant` vazio ou em incompatibilidade comum de conversão retorna um `optional` vazio. Falhas de cópia, cancelamento e limites continuam sendo erros.

Os valores permanecem como `HOST_OBJECT`; `numeric_kind` verifica 0 para outro/indisponível, 1 para `bigint`, 2 para `rational` e retorna 0 para valores pertencentes ao script que estejam fechados ou em thread estrangeira. Verifique `VS_INTEROP_CAP_NUMERICS`. `numeric_parse`/`to_text`/`convert` aceitam exatamente um contexto: uma sessão ociosa na thread proprietária ou o contexto emprestado da chamada nativa ativa. O texto possui comprimento UTF-8 explícito; `to_text` grava um valor de string. `convert` tem como alvo tags `VS_INTEROP_NATIVE_*` de inteiro/float/double de largura fixa, `exact_float` é 0 ou 1, e falhas preservam as saídas. Inicialize `numeric_limits.struct_size` e `reserved=0`; campos iguais a zero selecionam padrões finitos do Core, não um limite de heap do processo.

`vs_interop_session_set_numeric_limits`
`vs_interop_value_numeric_kind`
`vs_interop_numeric_parse`
`vs_interop_numeric_to_text`
`vs_interop_numeric_convert`

## Propriedade de valores dependentes de módulo

<a id="value-domain-confinement"></a>

Possuir um handle de valor não desvincula o payload de sua sessão. Objetos de script, funções e contêineres com slots de valor de módulo ficam confinados à thread criadora da sessão e tornam-se indisponíveis quando ela é fechada, mesmo quando o contêiner está vazio. Um mapa cujo tipo de chave é uma classe de script ou um conjunto cujo tipo de elemento é uma classe de script segue a mesma regra. Contêineres criados em C vinculam-se quando usados pela primeira vez por uma sessão. Aliases e clones preservam a propriedade. Callbacks de workers da VM podem exportar apenas valores gerenciados independentes. Isso exclui contêineres com chaves de objeto de script ou slots `variant`/função, inclusive contêineres vazios. Libere handles gerenciados após o uso, inclusive após o fechamento da sessão.

Para mapas e conjuntos, incluindo variantes ordenadas e múltiplas, uma chave de objeto de script ativo é comparada por identidade. O tipo de chave ou elemento de conjunto declarado deve ser a classe de script do objeto ou uma de suas classes base de script. Por exemplo, duas instâncias da mesma classe com campos idênticos são chaves distintas.

## Argumentos de seleção de backend da sessão

`vs_interop_session_set_vm_backend` / `vs_interop_session_set_jit_backend`

Esses setters de Session aceitam um arquivo/diretório compatível ou um ID de backend instalado quando o ambiente de módulos fornecido disponibiliza seu resolvedor. `auto` solicita candidatos do ambiente; para VM, pode usar o fallback de produto retido. `none` ou uma string nativa vazia desabilita a seleção; `{NULL, 0}` mapeia para essa solicitação vazia. Em uma nova sessão, omitir a configuração de backend permite a seleção pelo ambiente; isso difere de limpar explicitamente essa configuração. Ao reconfigurar uma sessão existente, omitir a seleção de VM preserva seu domínio de execução. Uma seleção explícita que falhe preserva o backend anterior. Defina na thread criadora ociosa; alterações de VM devem preceder a execução porque o domínio permanece congelado após `Clear`/reload. A seleção de JIT permanece independente da política de execução VM/Mixed/JIT.

As regras unificadas de seleção automática, explícita e desabilitada estão documentadas em [Seleção de backend de serviço](../../../../../VeroScript/Resources/Docs/User/pt-BR/introduction.md#backend-selection).

`VS_INTEROP_VM_CAP_COROUTINE` em `vs_interop_session_get_vm_backend_info` descreve o backend de VM selecionado. Chamadas de sessão em C permanecem síncronas. Use a [API de Session C++](../../../../../Extensions/Language/Cpp/Resources/Docs/User/pt-BR/embedding.md#host-driven-coroutines) para conduzir uma corrotina retomável.

<a id="host-memory-ownership"></a>

## Propriedade de memória compartilhada do host

Crie buffers, visualizações limitadas e snapshots de bytes por meio da API de memória da Session. Use a thread proprietária da Session enquanto ela estiver ociosa; dentro de um callback nativo registrado, use seu contexto de memória ativo. Um handle de valor copiado não transfere seu domínio de acesso à memória.

Defina os limites antes de alocar. Zero significa ilimitado. O limite por buffer aplica-se à capacidade; o limite retido inclui capacidade gerenciada e bytes externos, incluindo picos de crescimento. Reduzir limites abaixo do uso retido falha sem alterar a configuração. `Run`, `Clear` e reload não liberam regiões retidas pelo host nem redefinem sua contabilização. Essas são cotas de armazenamento de bytes, não um limite completo de heap nem um sandbox.

Uma concessão (lease) de escrita exclui acesso concorrente a bytes; todas as concessões impedem redimensionamento e invalidação, e concessões de leitura excluem escritas. Conclua o trabalho nativo antes de liberar uma concessão. A liberação de concessão pode ocorrer em outra thread e permanece válida após a destruição da Session, mas novas operações não podem usar uma Session destruída. O registro externo retém o proprietário até que o último alias ou concessão seja liberado; a invalidação expira todos os aliases. Observações de endereço bruto não preservam propriedade.

IDs de objeto preservam a identidade `uint64` e não estendem o tempo de vida do objeto. Consultas de endereço precisam da capacidade de endereço de memória do host quando a política está habilitada. Consulte argumentos de referência originais apenas durante seu callback nativo; cópias por valor não possuem endereço de referência original. Mantenha todos os contextos de callback dentro do escopo de seu callback.

<!-- docs-navigation -->

---

[Documentação do usuário](index.md) · [VeroScript](../../../../../Resources/Docs/User/pt-BR/index.md)

Idioma: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
