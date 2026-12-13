# ABI e tempo de vida do Interop

`VeroScriptInterop` é uma ABI de processo compatível com C11. O cabeçalho público define identificadores (handles) opacos para sessões, valores, invocáveis (callables), pacotes, buffers, contextos de chamada, interceptação, tipos genéricos de host e serialização externa.

## Seleção de backend de VM

`VS_INTEROP_CAP_VM_BACKEND_SELECTION` descobre `vs_interop_session_set_vm_backend` e `vs_interop_session_get_vm_backend_info`. O produto Interop padrão monta explicitamente a VM de bytecode estática; compilações personalizadas podem usar `VEROSCRIPT_INTEROP_DEFAULT_VM=OFF` e selecionar uma VM externa compatível. Essa seleção é independente da política VM/Mixed/JIT. Defina-a na thread criadora ociosa antes da execução; um caminho vazio limpa a seleção. Uma alteração que falhe preserva a seleção anterior. O Core congela a seleção quando a execução é confirmada, incluindo execução JIT; `vs_interop_session_clear` não a descongela.

Inicialize o `struct_size` de saída. Consultas de metadados que falhem preservam a saída. `VS_INTEROP_VM_SELECTED` e `VS_INTEROP_VM_FROZEN` descrevem o domínio; `VS_INTEROP_VM_CAP_*` descreve as capacidades do backend. Visualizações de texto duram até substituição ou destruição da sessão; uma seleção estática possui `library_path` vazio. `ApplyConfig` preserva a seleção, e extensões de compilação de script herdam a VM da sessão.

## Versão e status

Versão da ABI, versão semântica do runtime, bits de capacidade, backend de execução, modo de execução, tipo de pacote, tipo de valor e códigos de status são campos distintos. As funções de consulta da ABI os reportam separadamente. Um binding não deve exibir nem comparar um valor de ABI como se fosse a versão do produto.

A `VS_INTEROP_ABI_VERSION` atual é `0x00000102` (0.1.2), codificada como `(major << 16) | (minor << 8) | patch`: 16 bits para major e 8 bits cada para minor e patch. Os adaptadores C# e CPython exigem igualdade exata; bits de capacidade e campos somente acréscimo (append-only) governados por `struct_size` não dispensam essa verificação de versão. Revise alterações de ABI independentemente da versão de pacote de cada produto.

Cada operação retorna um status da ABI quando aplicável. O buffer de último erro destina-se a falhas em nível de operação; diagnósticos estruturados são lidos por meio das APIs de diagnóstico da sessão e formatados apenas na fronteira de apresentação.

### Conclusão de callback nativo aninhado

Use o mesmo cabeçalho C e lançamento de biblioteca. Bindings dinâmicos chamam `vs_interop_get_abi_version` primeiro e exigem exatamente `0x00000102`. O cabeçalho C mapeia os nomes de origem afetados para as exportações físicas `_abi102`. Importações dinâmicas usam os nomes exportados no [manifesto](../../../../Private/VeroScriptInterop.def). Inicialize cada argumento dimensionado com o tamanho atual da estrutura.

Tanto `vs_interop_call_context_invoke_function` quanto `vs_interop_call_context_invoke_callable` recebem um `vs_interop_nested_result*` obrigatório após o slot opcional de retorno. O chamador é proprietário desse resultado de 16 bytes. Inicialize seu `struct_size` com `sizeof(vs_interop_nested_result)`.

- `OK + RETURNED` publica o valor de retorno e substituições mutáveis de referência (`ref`).
- `OK + EXITED` carrega o código de saída exato do script, incluindo zero. Os slots de retorno e de `ref` mantêm seus valores. Uma chamada aninhada subsequente reporta a mesma saída pendente sem iniciar outro quadro de script. O callback nativo pode concluir sem definir seu próprio valor de retorno.
- Uma chamada que falhe reporta `FAILED` assim que a validação de entrada for bem-sucedida e preserva os slots de retorno e `ref`. Argumentos de entrada inválidos também preservam o resultado.

Bindings com uma API conveniente somente de valor propagam a saída por meio do mecanismo de fluxo de controle da linguagem host. O resultado da sessão externa reporta a saída do script. Seu status de sucesso é independente do código de saída.

## Propriedade

Identificadores opacos são proprietários explícitos ou referências emprestadas dependendo da função. Visualizações de string e bytes não detêm propriedade. Buffers retornados pela ABI devem ser destruídos pela função de buffer correspondente ou copiados antes que seu proprietário seja liberado. Contextos de callback e valores de enumeração emprestados são válidos apenas durante a chamada documentada.

O cabeçalho C é compilado e linkado tanto em C quanto em C++; convenção de chamada, layout de estruturas, valores de enumeração, nulabilidade e nomes de símbolos fazem, portanto, parte da ABI. Funções aditivas ainda exigem atualizações sincronizadas de cabeçalho, implementação, testes e adaptadores.

## Propriedade de protocolos de host

Valores de host mantêm metadados nativos de ponte para clone/igualdade/hash após o fechamento de sua sessão de origem. O tempo de vida do `user_data` externo continua sendo responsabilidade do host. Após o registro do protocolo, `vs_interop_session_retain_callback_user_data` pode transferir esse tempo de vida para as pontes de protocolo correspondentes. A propriedade é transferida apenas em caso de `OK`; dados sem correspondência, transferências duplicadas, funções de liberação nulas e chamadas rejeitadas não invocam a função de liberação. A função de liberação é executada exatamente uma vez após a sessão e seu último valor de host relacionado liberarem suas pontes, potencialmente em outra thread. Essa exportação aditiva preserva os layouts existentes das estruturas C e a versão 0.1.2 da ABI.

## Extensão de cache JIT da sessão

Forneça a estrutura completa atual `vs_interop_jit_policy`. Defina `reuse_session_code` como 1 para habilitar a reutilização ou como 0 para desabilitá-la.

A reutilização retém código compilado para execuções elegíveis, incluindo sessões persistentes. Ela exige um backend compatível e uma revisão de binding estável. Alterações em interceptadores ou callbacks de mutação invalidam o código retido. O backend de VM efetivo ignora esse cache. A execução governada pode reter um cache de backend controlado compatível, incluindo sua identidade de governança; chamadas repetidas consomem uma única cota cumulativa de compilação. Orçamentos de política iguais a zero para tentativas de compilação/entradas em cache são ilimitados para esses contadores; os limites de código nativo retido e payload continuam limitando o contexto. `vs_interop_session_set_jit_cache_limits` invalida o contexto atual. Seus padrões de código nativo e payload completo são 8 MiB e 32 MiB; zero não permite nenhum recurso retido daquele tipo.

O modo Mixed governado usa VM por padrão. `enable_controlled_mixed` opta por ativá-lo após medir a carga de trabalho de destino; a seleção explícita de JIT é independente. O backend selecionado anuncia `VS_INTEROP_JIT_CAP_CONTROLLED_EXECUTION`; entradas nativas controladas efetivas são reportadas por `controlled_native_executions`. Entradas não suportadas ou com preferência por VM mantêm as verificações cooperativas do Core no caminho da VM.

`vs_interop_session_get_jit_cache_stats` reporta tentativas cumulativas de compilação, bytes retidos estabilizados e o bloqueio (latch) de limite de recursos do contexto atual. Isso é distinto do delta da última execução retornado por `vs_interop_session_get_last_jit_stats` e não é um limite de pico de memória do processo. Alterações de política, limites, backend, módulo e observabilidade relevante de host podem invalidar o contexto e redefinir suas estatísticas.

## Novos contratos de contexto e canal

Operações de canal usam o contrato de handle de valor e não transformam um valor em um objeto de callback emprestado. Operações bloqueantes, temporizadas e não bloqueantes possuem símbolos e semânticas de resultado distintos; `close` é o ponto de sincronização para quem aguarda. Hosts não devem inferir um resultado de timeout ou fechado a partir de um valor `VeroScriptStatus` não relacionado.

Ponteiros de contexto de tipo genérico de host, chamada, interceptação e serialização externa são emprestados pela duração de seu callback. Seus acessores, modificadores, definidores de erro e funções de continuação/invocação são válidos apenas enquanto esse callback estiver ativo. Nenhum ponteiro de contexto, visualização de argumento, visualização de campo ou visualização de bytes pode ser retido após o retorno. Uma exceção de callback ou falha do host deve ser convertida para o canal de erro do contexto antes de retornar.

Handles invocáveis (callables) possuem operações explícitas de retenção, validade, invocação e destruição. Invocação exclusiva na thread proprietária e captura fraca de `this` são opções independentes; elas não tornam uma sessão thread-safe de modo geral. Bytes de serializador externo e valores de visitante de referências devem ser copiados quando o host precisar deles após o callback. Essas regras aplicam-se igualmente aos adaptadores C, C++ e gerenciados.

<a id="localization-abi"></a>

## ABI de localização

`vs_interop_locale_translate` aloca um buffer gerenciado pelo módulo usando a inicialização normal de localidade e a seleção de idioma do processo. Bytes desconhecidos, incluindo NUL, são preservados; entrada inválida limpa a saída. Destrua o buffer em todos os caminhos. Mantenha o cabeçalho C e as exportações `.def` alinhados e verifique a validação nativa e a substituição localizada. Falha na alocação de memória pode reter um fallback de erro em inglês.

## Verificações de publicação

O empacotamento Interop autônomo e de lançamento completo compila e executa o teste do cabeçalho C11 contra o SDK preparado, linkando todas as funções públicas. Uma exportação ou entrada de biblioteca de importação ausente rejeita o pacote. O exemplo externo aceita `VEROSCRIPT_SDK_ABI_TEST_SOURCE` para habilitar essa verificação. Testes de biblioteca compartilhada no Linux também injetam falha de alocação no caminho de erro de reflexão de módulo não carregado e exigem `OUT_OF_MEMORY` sem que uma exceção escape pela ABI C; o caso comum de módulo não carregado retorna `ENGINE_ERROR`.

Os testes de fronteira também cobrem falha de alocação na consulta de versão a frio (visualização vazia, retentativa bem-sucedida), falha na substituição de serializador (bytes anteriores preservados), contagens de multiconjunto sem alocação e o status de falha original da proteção de memória. Falha de alocação de visualização UTF-16 retorna `OUT_OF_MEMORY` sem alterar parâmetros de saída; a retentativa preserva todas as unidades de código e leituras posteriores reutilizam a visualização em cache.

Passe a estrutura completa atual `vs_interop_session_options` quando opções forem fornecidas. Callbacks de consulta e controle descrevem operações de terminal. O callback opcional de escrita recebe os bytes UTF-8 exatos. Aplicam-se as regras de tempo de vida de callback e de thread worker. Os testes estendidos executam callbacks nativos, de interceptação e de mutação a partir de destrutores de script durante o encerramento final da sessão. Dados de callback do host devem permanecer vivos até a conclusão da destruição.

Testes de regressão de macros usam a ABI C pública para compilar, analisar, importar e executar uma biblioteca com macros reexportadas de objeto/função/variádicas, com e sem remoção de informações de depuração. Eles verificam exportações condicionais em tempo de compilação, expansão no chamador, isolamento de macros privadas, localizações físicas de erros de importação e rejeição de payloads `VRS\0` / `VRS\1` / `VRS\2` / `VRS\3` / `VRS\4` pelo leitor `VSBC` atual.

O teste do SDK nativo de anotações instalado verifica a validação de registro congelado, retenção/liberação independente do serviço, preservação em `ApplyConfig`, verificações da thread criadora e reentrância de configuração a partir de processadores e callbacks de liberação. Ele gera/invoca um método, verifica todas as quatro severidades de diagnóstico e a seleção do erro primário, e confirma que limpar o serviço desabilita a geração. O criador nativo exige o Core C++ SDK correspondente; as cinco exportações C adicionadas preservam a ABI 0.1.2 e os layouts de diagnóstico existentes.

O teste também exercita cópia e destruição de functor de serviço durante `ApplyConfig`: reentrância de configuração é rejeitada, falha de alocação retorna `OUT_OF_MEMORY` sem perder o serviço instalado e retentativa bem-sucedida limpa erros obsoletos.

Verificações de regressão também rejeitam chamadas comuns de função, execução e substituição de código-fonte a partir desses callbacks de cópia/destruição, preservando o programa carregado. Descritores de configuração inválidos são validados antes de os functors de serviço serem copiados, para que callbacks de ciclo de vida não possam substituir o erro de validação original. A invocação por contexto de callback nativo continua disponível para execução aninhada de script suportada.

Regressões adicionais preenchem o resultado com flags antigas de sucesso/saída antes de uma reentrância rejeitada e verificam um novo resultado de falha e diagnóstico de sessão, incluindo chamadas com saída de resultado `NULL`. Invocáveis expirados reportam falha sem alterar o valor de retorno. Durante a destruição síncrona da sessão, o wrapper opaco permanece alocado até que os callbacks finais terminem, com a sessão marcada como fechada; acessos à API de sessão a partir de callbacks e destruições repetidas são rejeitados com segurança. Após o retorno de `destroy`, o handle é inválido. O encerramento adiado a partir de uma chamada ativa exige que os dados de callback permaneçam vivos até o retorno dessa chamada.

Dados de protocolos de host podem ser transferidos com `vs_interop_session_retain_callback_user_data`. Somente sucesso transfere propriedade; o callback de liberação executa uma vez após a referência final de registro/valor proprietário, possivelmente após o encerramento da sessão em outra thread. Protocolos comuns e genéricos posteriores que compartilhem esses dados reutilizam seu proprietário. Testes de regressão cobrem valores copiados que escapam da sessão, liberação final em thread externa e falha de alocação seguida de retentativa segura de registro de membro.

## Processamento geral e de compilação de scripts

`VS_INTEROP_COMPILE_CAP_GENERAL_PROCESSING` identifica o serviço nativo em `VeroScriptInteropCompileProcessing.h`. Crie-o com `CreateCompileProcessingService` e um `FCompileProcessorRegistry` congelado; `retain`/`release` criam handles opacos independentes. `vs_interop_session_set_compile_processing_service` anexa sua configuração; `NULL` a limpa. `ApplyConfig` preserva o serviço. Use SDKs nativos Core/Interop correspondentes e mantenha código/dados dos processadores vivos até a liberação final. A configuração exige a thread criadora ociosa; reentrância de processador e de cópia/liberação do serviço é rejeitada.

`VS_INTEROP_COMPILE_CAP_SCRIPT_EXTENSIONS` identifica `vs_interop_session_set_script_compile_options`. Forneça o `struct_size` completo atual. Raízes, entradas de registro opcionais, configuração e diretórios permitidos são copiados. Caminhos/nomes de entrada rejeitam NUL incorporado; chaves de configuração duplicadas, pares inválidos de ponteiro/contagem, bytes reservados e booleanos inválidos são rejeitados sem substituir as opções aceitas. Os limites são 64 raízes e 4096 entradas de configuração/diretórios permitidos. Entradas de registro vazias selecionam `register_extension`.

`NULL` restaura os padrões do Core: nenhuma raiz configurada, importações de código-fonte habilitadas, 1.000.000 de instruções e 2.000 ms. Limites explícitos de execução iguais a zero são ilimitados. Desabilitar importações de código-fonte ainda permite raízes configuradas. Aplicam-se os caminhos normais de sobreposições/importação/stdlib; uma extensão que importe código-fonte da stdlib precisa de um diretório correspondente contendo `compiler.vs`. Extensões de compilação executam em uma VM isolada, herdam o cancelamento da sessão e são preservadas por `ApplyConfig`. Bindings de produto não são expostos implicitamente. Pacotes de produto gerados não executam extensões produtoras; o JIT em tempo de execução executa o código de produto gerado.

Regressões em C verificam estado entre fases, entradas copiadas, geração/diagnósticos, reversão de entrada rejeitada, falhas de orçamento e cancelamento, recuperação, política de importação de código-fonte e execução de pacotes. Consumidores nativos instalados verificam tempo de vida do serviço, preservação de configuração e reentrância de callback/cópia/liberação.

## Ambientes de módulos resolvidos

`VS_INTEROP_CAP_MODULE_ENVIRONMENT` identifica a ponte de ambiente. Com SDKs nativos Core/Interop correspondentes, crie um `FModuleEnvironment` imutável e envolva-o com `CreateModuleEnvironment` de `VeroScriptInteropModuleEnvironment.h`. C usa apenas o handle opaco: `vs_interop_module_environment_retain` cria outro handle gerenciado, e cada handle é liberado uma vez. Uma sessão configurada retém independentemente o snapshot, seus recursos, proprietários de código nativo e contratos de dependência.

`vs_interop_session_apply_config_with_environment(session, config, environment)` aplica uma configuração completa e seleciona o snapshot; `NULL` o remove. O `vs_interop_session_apply_config` comum preserva a seleção atual. Ambos exigem a thread criadora ociosa. Limpe um programa carregado antes de trocar snapshots. Um conflito com bindings locais existentes retorna `ENGINE_ERROR` antes de alterar configuração ou cancelamento. Um catálogo pertencente ao ambiente rejeita mutação de bindings locais com `ENGINE_ERROR`; prepare um catálogo imutável combinado em código nativo. Um ambiente sem catálogo permite o registro C comum.

Fontes mapeadas em memória/arquivo, recursos de compilação, serviços de localização e verificações exatas de dependências externas seguem o contrato de ambiente do Core para carregamento, execução, pacotes e JIT externo. Essa ponte consome um ambiente já resolvido; ela não instala pacotes nem descobre extensões nativas. Mantenha os callbacks publicados imutáveis e use binários de SDK nativo correspondentes. Proprietários podem ser liberados durante a configuração ou na destruição final da sessão; seus destrutores não devem lançar exceções, e reentrância de configuração/execução é rejeitada. Falha de alocação/interna durante a aplicação no Core ainda exige tentar novamente uma configuração completa antes de confiar em suas definições.

Uma rejeição de resolução de backend retorna `ENGINE_ERROR` antes que o estado de configuração ou cancelamento seja confirmado. Tente novamente com um ambiente válido. Uma definição de hot-reload rejeitada também retorna `ENGINE_ERROR`. Se a reversão limitada permanecer em `RESET_REQUIRED`, destrua e recrie a sessão antes de continuar a execução.

<a id="interop-regression-targets"></a>

Os alvos CMake de validação do módulo incluem `VeroScriptInteropTests`, `VeroScriptInteropExtendedTests`, `VeroScriptInteropTypeTests`, `VeroScriptInteropMemoryTests` e o teste C11 `VeroScriptInteropCHeaderTest`. Consumidores nativos instalados são cobertos por `VeroScriptInteropNativeSdkTests` quando habilitado. Mantenha os símbolos efetivamente exportados alinhados ao manifesto público da ABI e valide o exemplo C11 obtido separadamente contra um SDK extraído. Exercite o tempo de vida do serviço de compilador, rejeição de thread incorreta, callbacks e valores retidos com o Core/VM correspondente. Registre resultados reais e itens ignorados; cobertura de código-fonte por si só não constitui aceitação de lançamento.

<!-- docs-navigation -->

---

[Documentação do desenvolvedor](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/pt-BR/index.md)

Idioma: [en-US](../en-US/abi-and-lifetime.md) · [de-DE](../de-DE/abi-and-lifetime.md) · [es-ES](../es-ES/abi-and-lifetime.md) · [fr-FR](../fr-FR/abi-and-lifetime.md) · [it-IT](../it-IT/abi-and-lifetime.md) · [ja-JP](../ja-JP/abi-and-lifetime.md) · [ko-KR](../ko-KR/abi-and-lifetime.md) · [pt-BR](abi-and-lifetime.md) · [ru-RU](../ru-RU/abi-and-lifetime.md) · [zh-CN](../zh-CN/abi-and-lifetime.md) · [zh-TW](../zh-TW/abi-and-lifetime.md)
