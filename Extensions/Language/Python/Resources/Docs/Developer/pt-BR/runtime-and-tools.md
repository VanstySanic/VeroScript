# Runtime e ferramentas estáticas Python

## Estatística de laços tipados

`native_typed_loop_executions` conta invocações nativas de kernels de laços tipados, incluindo uma invocação que termina após relatar uma falha em tempo de execução visível no código-fonte. É um contador de observabilidade de execução, não um contador de sucesso.

## Adaptador de runtime

`VeroScriptPython` expõe `Session`, `Value`, `Package`, chamáveis retidos,
`HostParameter`, funções de host e classes de host sobre `VeroScriptInterop`.
Sessões e chamáveis retidos são confinados à thread criadora onde documentado e
devem ser fechados explicitamente. Operações nativas liberam o GIL onde
permitido; callbacks o readquirem e podem entrar concorrentemente ao longo do
tempo, portanto o estado pertencente a callbacks precisa de sincronização
externa.

A superfície pública de runtime também inclui `ExternalReference` e seu tipo de
referência, `GenericHostClass`, `available_languages`, `get_language`,
`set_language` e `merge_catalog_directory`. A descoberta de idiomas é retornada
a partir da árvore de catálogos implantada. A mesclagem de catálogos valida a
linha de base e preserva a distinção entre diagnósticos de runtime e texto de UI
do produto host; wrappers Python não devem traduzir nomes de API, chaves de
catálogo ou valores de tipo de referência.

`Value` usa tipos de elementos explícitos para arrays, mapas, mapas ordenados,
conjuntos, filas, pilhas e deques. A enumeração retorna snapshots próprios.
Exceções de callbacks de mutação são relatadas após a mutação nativa e não a
revertem. `char`/`int8` com sinal é representado como um `int` Python em
`-128..127`. Chaves de mapa de caracteres e elementos de conjunto preservam essa
representação em snapshots, consultas e `to_python()`; entradas fora do intervalo
são rejeitadas, não truncadas.

## Front-end estático

`VeroScriptPythonFrontend` analisa declarações Python tipadas sem importar nem
executar módulos de entrada. Ele registra intervalos de código-fonte, funções,
classes, enums, campos, parâmetros, decoradores, documentação, importações e
anotações de tipo normalizadas. Execução de nível superior não suportada e
instruções aninhadas não suportadas falham com diagnósticos estruturados.

`VeroScriptPythonBindGen` consome essa AST e emite metadados do Binding Catalog,
uma referência de API por entrada e um manifesto de projeto.
`VeroScriptPythonTranspiler` reduz o subconjunto tipado suportado para
VeroScript, resolve importações relativas ao projeto fornecidas, emite mapas de
código-fonte e valida a árvore gerada completa.

BindGen e Transpiler também rejeitam nomes gerados que não sejam identificadores
ASCII do VeroScript ou que sejam palavras-chave da linguagem como `do`. Essa
verificação ainda se aplica quando a validação do compilador está desabilitada.
O Transpiler igualmente impõe o limite de aninhamento de 32 níveis de instruções
do núcleo e emite `pass` do Python como um bloco VeroScript vazio válido. Classes
e funções de nível superior cujos nomes começam com `_` não são exportadas e não
podem ser referenciadas por contratos públicos gerados.
Constantes numéricas emitidas pelo Transpiler devem ser finitas e caber no
intervalo de literais inteiros de 32 bits com sinal sem sufixo do núcleo.
Literais Python de lista, conjunto e dicionário são aceitos apenas como
inicializadores de declarações tipadas, correspondendo à gramática de
inicializador com chaves do núcleo.
Anotações opcionais e comparações de identidade do Python são rejeitadas até que
o subconjunto tipado tenha um contrato de tipo anulável. `None` é emitido apenas
como um retorno nu de uma função ou construtor que retorna `None`.
`break` e `continue` exigem um laço `while` emitido envolvente.
Expressões inteiras suportadas de `IntEnum` e `IntFlag` são dobradas com
segurança para os literais de 64 bits com sinal exigidos pela gramática de enum
do núcleo.
`self` é reescrito para `this` apenas como receptor de método de instância;
identificadores comuns de nível superior e de métodos estáticos chamados `self`
permanecem inalterados.
Funções não void devem retornar em todos os caminhos suportados estaticamente.
Variáveis locais anotadas devem ser declaradas diretamente no corpo da função;
declarações dentro de blocos `if` ou `while` são rejeitadas para evitar
divergência de escopo entre Python e VeroScript.
Projetos com múltiplos arquivos rejeitam colisões de variáveis de módulo
exportadas com outra variável de módulo ou tipo antes da emissão, correspondendo
ao espaço de nomes de símbolos do núcleo.

## Contrato de execução de sessão

A superfície `Session` do Python espelha o ciclo de vida da sessão nativa. Os
pontos de entrada de runtime são `load_source`, `load_file`, `load_package`,
`reload_package`, `build_package_file`, `run`, `reload`, `diagnostics` e
`set_input`. `set_hot_reload_enabled` controla a recarga com preservação de
estado, enquanto `request_cancellation` solicita cancelamento cooperativo a
partir de outra thread; ele não interrompe forçosamente um callback de host ativo.
`set_jit_policy` e `jit_stats` expõem a mesma política de backend adaptativo e
estatísticas da última execução que a VM do núcleo. `CAPABILITIES` descreve
serviços do Core e é decodificado com `RuntimeCapabilities`. Consulte
`session.get_jit_backend_info()` para o módulo selecionado: `native_code` relata
emissão nativa e `capabilities` é uma máscara `JitBackendCapabilities`. Suas
flags `NATIVE_CODE`, `PORTABLE_EXECUTION`, `NATIVE_TYPED_LOOPS` e
`DIRECT_SCALAR_CALLS` descrevem o backend selecionado independentemente de
`HOST_PLATFORM`. `cost_model_vm_fallbacks` e `native_typed_loop_executions`
relatam as decisões e execuções correspondentes da última execução.

O adaptador Python encaminha `reuse_session_code`, `enable_controlled_mixed`,
limites de cache e estatísticas para a Session nativa. Mantenha a contabilidade
de elegibilidade e geração em [Sessão C++](../../../../../Cpp/Resources/Docs/Developer/pt-BR/session.md#session-jit-cache); a API voltada ao Python, os padrões e os significados de cota são mantidos em [Sessão Python](../../User/pt-BR/session.md#session-jit-cache). Não imponha um requisito separado de contagem não zero nem desabilite a reutilização governada no adaptador.

## Valores, chamadas e canais

`Value.channel` cria um canal ilimitado ou limitado. `send`, `try_send` e
`send_for` são as formas bloqueante, não bloqueante e temporizada de envio;
`receive`, `try_receive` e `receive_for` são as formas correspondentes de
recebimento, e `close_channel` fecha o ponto de extremidade de sincronização.
Valores de canal são o mecanismo explícito de compartilhamento entre workers;
globais comuns de script permanecem locais ao worker.

A superfície de chamada da sessão inclui `has_function`, `has_method`, `call`,
`call_method`, `call_method_bypassing_interceptor`, `construct_object`,
`retain_callable`, `get_field`, `set_field`, `get_global`, `set_global` e
`apply_class_defaults`. Ignorar um interceptor de entrada não desabilita
interceptores para chamadas aninhadas feitas pelo corpo do método.

## Vinculações de host, reflexão e persistência

Os pontos de entrada de registro incluem `register_function`,
`register_annotation`, `register_type_alias`, `register_generic_host_type`,
`instantiate_generic_host_type`, `register_host_class`, `register_host_enum`,
`register_host_protocol` e `register_host_member`. Exportações de reflexão e
vinculação estão disponíveis por meio de `export_reflection_json` e
`export_bindings_json`.

`register_serializer`, `serialize_object`, `deserialize_object` e
`enumerate_object_references` compartilham as regras de serialização externa e
referências emprestadas do Interop. `set_mutation_callback` relata mutações de
campos e contêineres, e `set_instance_call_interceptor` recebe o destino
resolvido e pode continuá-lo ou tratá-lo. Nomes de API, chaves JSON, nomes de
tipos e diagnósticos permanecem exatos e não são localizados.

## Limite de threading Python

As operações de canal bloqueantes, temporizadas e não bloqueantes liberam o GIL
do Python enquanto a operação nativa de canal está em andamento. Isso evita que
um canal em espera bloqueie threads Python não relacionadas, mas não torna uma
Session ou um Value geralmente seguro para threads. Operações de sessão mantêm
suas regras nativas de thread proprietária.

`request_cancellation` é a única operação de Session explicitamente segura a
partir de outra thread Python. O chamador deve reter o objeto Session até que a
solicitação nativa retorne. Exceções de callbacks nativos são registradas e
convertidas de volta para Python após o limite de chamada. O mapeamento de
estatísticas JIT inclui `direct_native_calls` como um contador separado.

<!-- docs-navigation -->

---

[Documentação de desenvolvimento](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/pt-BR/index.md)

Idioma: [en-US](../en-US/runtime-and-tools.md) · [de-DE](../de-DE/runtime-and-tools.md) · [es-ES](../es-ES/runtime-and-tools.md) · [fr-FR](../fr-FR/runtime-and-tools.md) · [it-IT](../it-IT/runtime-and-tools.md) · [ja-JP](../ja-JP/runtime-and-tools.md) · [ko-KR](../ko-KR/runtime-and-tools.md) · [pt-BR](runtime-and-tools.md) · [ru-RU](../ru-RU/runtime-and-tools.md) · [zh-CN](../zh-CN/runtime-and-tools.md) · [zh-TW](../zh-TW/runtime-and-tools.md)
