# Cliente SSE

`FSseClient` lê eventos de um fluxo de corpo HTTP limitado. Use `Poll`, os acessores e `Close` a partir de um único chamador lógico, sem chamadas simultâneas no mesmo cliente. Um contexto em segundo plano usa suas threads de E/S existentes. Com um contexto `HostDriven`, o host ainda chama `PollIo`. O cliente SSE não adiciona thread por conexão e não executa script em uma thread de E/S.

## Requisição e eventos

`FSseClient::Connect(context, options, error)` inicia a requisição inicial para `options.Request.Url`. Ele aceita um `GET` sem corpo. Deixe corpo, leitor de upload, fábrica de upload, comprimento de upload e dados multipart não definidos. O cliente define `Accept: text/event-stream` e gerencia `Last-Event-ID` entre reconexões. A requisição mantém seu CA, proxy e outros limites explícitos.

Por padrão, a requisição não tem tempo limite total nem limite de bytes do corpo. O tempo limite de inatividade é de 60 segundos e cobre esperas por cabeçalhos de resposta e dados do corpo. Substituir `Request` explicitamente usa o tempo limite e os limites de bytes próprios daquela requisição. Os padrões são um buffer circular de 256 KiB, 64 KiB por linha, 1 MiB por evento e 64 KiB de análise por `Poll`. O contexto contabiliza o armazenamento do pipe e do analisador. O chamador é proprietário das cópias de eventos que recebe.

O callback opcional `FSseWork` é emprestado para uma única chamada `Poll`. Ele verifica o cancelamento com zero unidades na entrada e antes de processar cada bloco de entrada, cobrando apenas os bytes consumidos, em blocos de no máximo 8 KiB. Bytes não consumidos são cobrados quando uma chamada posterior os lê. Retornar `false` relata `Cancelled`. Exceções comuns de callback relatam `Callback`. Cancelamento de script e esgotamento de orçamento propagam-se como falhas de chamada da VM.

| Resultado de `Poll` | Significado |
| --- | --- |
| `0 / Pending` | Aguardando E/S ou o próximo orçamento de análise. |
| `1 / EventReady` | Um evento completo está disponível e `Out` foi atualizado. |
| `2 / Reconnecting` | Aguardando antes de reconectar. |
| `3 / Closed` | Fechado explicitamente, pelo contexto, por HTTP 204 ou por EOF sem nova tentativa. |
| `4 / Failed` | Uma falha terminal está disponível por meio de `Error`. |

Somente `EventReady` atualiza `Out`. O servidor deve retornar HTTP 200 com tipo de mídia `text/event-stream`. HTTP 204 interrompe a reconexão. Para um status ou tipo de mídia inválido, `ResponseHead` retém os cabeçalhos e o status recebidos da resposta. EOF não conclui um evento inacabado.

## Reconexão

O atraso inicial de nova tentativa é de 3 segundos e o máximo é de 60 segundos por padrão. `MaxReconnects` conta as tentativas ao longo do tempo de vida do cliente, tem padrão `UINT32_MAX` e desabilita a reconexão automática em `0`. Falhas de EOF, resolução de nomes, conexão, leitura, escrita e tempo limite podem acionar uma nova tentativa. Falhas de protocolo, configuração, limite de análise e alocação são terminais. Com as novas tentativas esgotadas, um EOF normal torna-se `Closed` e um erro de rede torna-se `Failed`.

O atraso `retry` do servidor persiste entre reconexões e é limitado por `MaxReconnectDelay`. Um separador completo de linha em branco confirma o ID do evento, incluindo uma atualização contendo apenas um ID. Eventos posteriores sem novo ID o herdam. Requisições de reconexão começam em `Poll` após o atraso. `Close` é idempotente. O cliente envia o último ID de evento não vazio na próxima conexão. O servidor determina quais eventos enviar.

## API de script

Crie `VS::Http::sse_options` com `VS::Http::make_sse_options()`. Seus setters são `set_limits(line_bytes, event_bytes, buffer_bytes, poll_bytes)`, `set_reconnect(initial_ms, maximum_ms, maximum_reconnects)`, `set_idle_timeout(milliseconds)` (`-1` desabilita o tempo limite de inatividade), `set_request(request)` e `set_backend(id)`.

`VS::Http::connect_sse(context, url)` e `VS::Http::connect_sse_with_options(context, url, options)` retornam um `VS::Http::sse_client`. O argumento URL substitui a URL na requisição fornecida. Use `poll()` para avançá-lo e `close()` para parar. Leia `event_data()`, `event_type()` e `event_id()` após `poll()` retornar `1`. Os demais acessores são `last_event_id()`, `response_status()`, `reconnect_count()`, `reconnect_remaining()` (milissegundos), `error_code()`, `error()` e o identificador de diagnóstico `message_id()`.

Para uma resposta SSE contínua no servidor, use [`reply_stream`](streaming.md) com `text/event-stream`. Para uma resposta em buffer, use `create_response` e `reply_response`.

<!-- docs-navigation -->

---

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../../en-US/Reference/sse-client.md) · [de-DE](../../de-DE/Reference/sse-client.md) · [es-ES](../../es-ES/Reference/sse-client.md) · [fr-FR](../../fr-FR/Reference/sse-client.md) · [it-IT](../../it-IT/Reference/sse-client.md) · [ja-JP](../../ja-JP/Reference/sse-client.md) · [ko-KR](../../ko-KR/Reference/sse-client.md) · [pt-BR](sse-client.md) · [ru-RU](../../ru-RU/Reference/sse-client.md) · [zh-CN](../../zh-CN/Reference/sse-client.md) · [zh-TW](../../zh-TW/Reference/sse-client.md)
