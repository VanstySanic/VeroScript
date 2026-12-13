# Network — Referência de rede

As regras compartilhadas de instalação de frontend e seleção de backend são especificadas em [Network](../index.md#backend-selection).

`vs-network` fornece contextos, operações, URLs, DNS, TCP/UDP, pipes de bytes, execução de arquivos e TLS compartilhado; Http e WebSocket permanecem módulos independentes. O ID de registro nativo é `network`, o namespace de script é `VS::Network` e o alvo CMake é `VeroScript::Network`. Bindings exigem o Core correspondente; um SDK nativo não exige Core. Http e WebSocket fixam o pacote Network correspondente; para instalação offline, declare seu arquivo local explicitamente.

FUrl::TryResolve segue a seção 5 da RFC 3986 para URLs de rede baseadas em autoridade. Apenas segmentos de ponto literais no caminho são normalizados; barras repetidas, escapes percentuais e pontos em query/fragmento permanecem. Query vazia difere de query ausente; uma referência vazia herda a query e remove o fragmento antigo. Uma autoridade com caminho vazio torna-se `/`; URIs opacas como g:h são rejeitadas. Falha preserva a saída. A codificação percentual ocorre uma vez por byte; o modo form mapeia explicitamente mais/espaço e strings preservam NUL.

O modo em segundo plano conduz uma thread de E/S nativa por contexto; HostDriven exige PollIo limitado na thread criadora. PollIo nunca despacha callbacks e não pode fazer recursão. Dispatch executa callbacks na thread criadora em lotes estáveis; um registro e um despacho de conclusão por operação. A publicação terminal pode preceder a inserção na fila, portanto continue conduzindo/despachando. Um registro de conclusão que falhou pode ser tentado novamente se a alocação da fila falhou. Falha de alocação no despacho preserva fila/cota e relata 0/Allocation. Falhas de callback retêm um código estruturado mesmo que a alocação de texto falhe.

Wait apenas observa: 0 Completed, 1 WaitTimedOut (sem cancelamento), 2 RequiresPoll para trabalho HostDriven inacabado. Tempos limite são em milissegundos, -1 ilimitado, 0 imediato; prazos de operação incluem o tempo em fila desde o envio. Cancelamento e conclusão publicam um único estado terminal. Result<T> deve corresponder ao resultado concluído; acesso pendente, com falha ou com tipo incorreto falha. Shutdown cancela o trabalho e fecha recursos registrados; resultados retidos e Owners de código podem sobreviver ao contexto público, mas não podem retomar E/S.

MaxRetainedBytes tem padrão de 256 MiB para buffers gerenciados de aplicação, pipes, filas, corpos de protocolo e resultados retidos. Conclusão lógica ou Shutdown não libera antecipadamente dados mantidos externamente. MemoryUsage expõe retained/peak/limit (no script: retained_bytes/peak_retained_bytes/memory_limit). Não é um limite rígido de RSS/SO/backend/alocador/cópias do chamador/realocações temporárias. Falha Allocation/Internal do executor fecha o contexto e desperta o trabalho; ainda assim faça Shutdown/destruição normalmente. A limpeza encerra sem exigir nova lista de operações ou alocação de string de erro. Chamadas nativas de DNS/arquivo podem sobreviver ao cancelamento lógico e atrasar o encerramento físico; fechamento atrasado dentro de PollIo pode aguardar trabalho nativo.

TCP permite uma leitura ativa mais uma fila serial limitada de escritas; MaxQueuedWrites e MaxBufferBytes limitam quantidade e bytes. Cancelar uma escrita enfileirada remove apenas ela; cancelar uma leitura/escrita ativa do sistema fecha o socket e demais trabalhos. FTcpListener suporta accept assíncrono e close idempotente. UDP preserva datagramas vazios; receive relata tamanhos copiado/original e truncamento. SetBroadcast e JoinMulticast/LeaveMulticast selecionam interfaces explicitamente; a entrega real depende da plataforma e da rede.

Script: parse_url/resolve_url retornam scheme/host/port/path/query/fragment/has_query/has_fragment/explicit_port/ipv6/authority/target/to_string/without_fragment. percent_encode/decode recebem modo form explícito. create_context(host_driven), resolve, connect, listen e bind_udp retornam handles/operações tipados; sockets expõem send/receive/accept assíncronos e close. operation fornece done/state/cancel/error/error_code/message_id/wait e resultados tipados; count é int64 verificado. Todos os handles retêm contexto/código durante o tempo de vida real do recurso. RetainCodeOwner desduplica propriedade compartilhada (incluindo handles de alias nulos), não endereço bruto; ponteiros nus sem bloco de controle são Owners inválidos.

Carregue Network antes dos módulos de protocolo selecionados e declare suas dependências de pacote. Implante a `VeroScriptBoostRuntime` correspondente com provedores Boost, ao lado dos hosts Windows ou no layout de módulo nativo. O iOS usa registro estático na mesma imagem de host. Essas APIs nativas não fornecem transporte para navegador/Node nem await/future no nível da linguagem.

- [Conclusão e tempo de vida do programa](completion.md)
- [Diagnósticos e localização](diagnostics.md)
- [Arquivos e saída atômica](files.md)
- [Fluxos de bytes limitados](streaming.md)
- [Configuração TLS](tls.md)

## Padrões

| API | Valor |
| --- | --- |
| `FContextOptions::MaxOperations` | `1024` |
| `MaxCallbacks` | `1024` |
| `MaxConnections` | `256` |
| `MaxQueuedWrites` | `64` |
| `MaxBufferBytes` | `16 MiB` |
| `MaxRetainedBytes` | `256 MiB` |

<!-- docs-navigation -->

---

[Network](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../../en-US/Reference/README.md) · [de-DE](../../de-DE/Reference/README.md) · [es-ES](../../es-ES/Reference/README.md) · [fr-FR](../../fr-FR/Reference/README.md) · [it-IT](../../it-IT/Reference/README.md) · [ja-JP](../../ja-JP/Reference/README.md) · [ko-KR](../../ko-KR/Reference/README.md) · [pt-BR](README.md) · [ru-RU](../../ru-RU/Reference/README.md) · [zh-CN](../../zh-CN/Reference/README.md) · [zh-TW](../../zh-TW/Reference/README.md)
