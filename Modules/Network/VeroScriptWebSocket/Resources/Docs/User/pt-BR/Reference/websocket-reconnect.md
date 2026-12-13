# Reconexão WebSocket limitada

ConnectWithRetry cria uma rodada explícita limitada de conexão, retornando o mesmo tipo normal de conexão que Connect. Ele não substitui um handle antigo nem envia/reproduz automaticamente dados de negócio. Chame novamente após o fechamento de uma conexão antiga, se desejado. Padrão MaxAttempts=1, máximo 32 incluindo o primeiro handshake. Delay≥0, MaxDelay≥Delay, backoff exponencial por padrão. MaxElapsed positivo limita envio, fila, proxy, TLS, handshake e backoff, com configurações de tempo ≤um ano. options.Operation.Timeout por tentativa é limitado ao tempo restante da rodada e nunca o reinicia; o tempo limite de observação de Wait não o altera.

Resolve/Connect/Read/Write/Closed/TimedOut podem tentar novamente; Protocol somente se bRetryProtocolErrors=true. InvalidArgument/Unsupported/QueueFull/Limit/Allocation/Cancelled não tentam novamente. Temporizadores assíncronos exigem PollIo contínuo em HostDriven, mas não despacho de conclusão de script. Uma rodada reserva um slot de operação total e no máximo um slot de tentativa atual, além das conexões reais. Cancelar interrompe tentativas atuais/aguardando e futuras, mas não pode provar que o lado remoto não viu nenhuma requisição. A limpeza física segue Shutdown. IDs de geração/tentativa rejeitam conclusões tardias de rodadas anteriores. As aplicações são responsáveis por confirmações, sequenciamento e desduplicação.

TrySnapshot produz uma cópia por valor de propriedade própria, e Snapshot produz uma cópia compartilhada imutável contabilizada enquanto retida. Campos: Generation/Attempts/bFinal/Error; cada tentativa tem Number/bComplete/bConnected/Error. Códigos estáveis e do sistema sobrevivem ao truncamento de diagnóstico, com texto ≤4 KiB em limite UTF-8 e bMessageTruncated. Falhas anteriores à admissão podem não ter histórico: inspecione Operation.Error primeiro. Snapshots nunca mudam, podem ser copiados após o fechamento do contexto sob cotas e não iniciam E/S nem retêm serviços de VM emprestados.

No script, make_reconnect_policy/set_limits/set_backoff/set_retry_protocol_errors e connect_with_retry(context,url,options,policy) usam cópias por valor. task.operation/snapshot expõe generation/is_final/size/at/error_code/system_code/error/message_truncated; attempt adiciona number/complete/connected. Uma tentativa retém seu snapshot após a liberação do relatório. O exemplo reconnect.vs envia explicitamente uma vez na conexão resultante e demonstra proxy, CA opcional e propriedade do relatório.

## Exemplos

```cpp
WebSocket::FReconnectPolicy policy;
policy.MaxAttempts = 3;
policy.Delay = std::chrono::milliseconds(100);
policy.MaxDelay = std::chrono::seconds(2);
policy.MaxElapsed = std::chrono::seconds(15);
auto task = WebSocket::ConnectWithRetry(context, url, policy, options);
auto operation = task.Operation();
```

```VeroScript
VS::WebSocket::reconnect_policy policy=VS::WebSocket::make_reconnect_policy();
policy.set_limits(3,15000);
policy.set_backoff(100,2000,true);
VS::WebSocket::reconnect_task task=VS::WebSocket::connect_with_retry(context,url,options,policy);
VS::WebSocket::operation opening=task.operation();
```

<!-- docs-navigation -->

---

[WebSocket](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../../en-US/Reference/websocket-reconnect.md) · [de-DE](../../de-DE/Reference/websocket-reconnect.md) · [es-ES](../../es-ES/Reference/websocket-reconnect.md) · [fr-FR](../../fr-FR/Reference/websocket-reconnect.md) · [it-IT](../../it-IT/Reference/websocket-reconnect.md) · [ja-JP](../../ja-JP/Reference/websocket-reconnect.md) · [ko-KR](../../ko-KR/Reference/websocket-reconnect.md) · [pt-BR](websocket-reconnect.md) · [ru-RU](../../ru-RU/Reference/websocket-reconnect.md) · [zh-CN](../../zh-CN/Reference/websocket-reconnect.md) · [zh-TW](../../zh-TW/Reference/websocket-reconnect.md)
