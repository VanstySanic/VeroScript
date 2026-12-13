# Fluxos de bytes limitados

SendStream(request,buffer_bytes) retorna uma operação, Body e TryHead: um cabeçalho pendente retorna false sem erro, um cabeçalho pronto é imutável e Body não é duplicado em response.Body. O sucesso final inclui BodyBytes e trailers. A capacidade da fila é de pelo menos 16 KiB e no máximo o limite de buffer único do contexto; os limites de corpo são independentes. Drene durante a transferência, não após aguardar, para evitar deadlock de contrapressão. Blocos completos do curl pausam/reproduzem sem contagem dupla; upload e download pausam de forma independente e outras conexões progridem. O cancelamento ou a liberação do leitor cancela a requisição; bytes enfileirados são drenados antes de um erro terminal posterior. As cotas não limitam todo o armazenamento de TLS/curl/HTTP2/SO.

Um leitor de upload tem um único consumidor. Quando `UploadLength` não é especificado, o backend escolhe o enquadramento HTTP/1.1. `MaxUploadBytes` tem padrão de 64 MiB. Se a fonte terminar antes do comprimento especificado, o upload falha. `WouldBlock` pausa a transferência até que a fonte receba mais dados ou seja finalizada. Um upload de uso único de nível superior não pode ser reutilizado, combinado com corpo em buffer ou multipart, enviado com `HEAD` nem redirecionado automaticamente. O `UploadFactory` nativo habilita reprodução explícita. Um corpo multipart pode conter tanto partes em buffer quanto partes em stream. O backend define `Content-Length` e `Transfer-Encoding` e rejeita conflitos. Em scripts, chame `request.set_upload(reader, length)` com ambos os argumentos e passe `-1` para comprimento desconhecido. Use `request.set_upload_limit(bytes)` para definir o limite de upload. `send_stream` expõe `operation()`, `body()`, `head_ready()` e `head()` na operação de stream retornada. A resposta final expõe `body_bytes()`. O trabalho da VM permanece limitado. Ceda em `WouldBlock` e continue conduzindo E/S no modo `HostDriven`.

ReplyStream cria snapshot dos cabeçalhos de resposta e trailers fixos e consome uma única BodySource; response.Body não vazio entra em conflito com um leitor. Estados: 0 Uncommitted, 1 HeadersSent, 2 BodyStreaming, 3 Finished, 4 Aborted. BodyBytes conta blocos totalmente gravados. A conclusão significa aceitação local, não processamento pela aplicação remota; bytes enviados não podem ser revertidos. HTTP/1.1 usa chunked para comprimento desconhecido/trailers e Content-Length caso contrário; HTTP/1.0 com comprimento desconhecido fecha a conexão, sem trailers. HEAD envia apenas cabeçalhos de representação, e 204/304 não enviam corpo e cancelam a entrada. Comprimento errado gera Protocol; exceder MaxStreamBodyBytes gera Limit. Cabeçalhos de enquadramento e Trailer são reconstruídos; trailers não podem carregar campos de enquadramento/conexão/roteamento. Argumentos inválidos antes do commit não consomem a exchange. Blocos de transferência têm no máximo 16 KiB, cobrados separadamente da capacidade do pipe. Falha, cancelamento, tempo limite ou fechamento da fonte encerra a conexão. ResponseTimeout é de inatividade e options.Timeout é o total a partir do envio; SSE longo pode desabilitar explicitamente o total, mas ainda obedece aos limites de bytes. No script, reply_stream(response,reader,length,total_timeout) usa -1 para desconhecido/ilimitado, pipe do mesmo contexto e operation/state/body_bytes; add_trailer/set_trailer precedem o envio.

No servidor, bStreamRequests tem padrão false. Quando habilitado, Accept retorna após os cabeçalhos, com Request.Body vazio, BodyStream de leitor único e BodyOperation; o request_body_result final fornece body_bytes e trailers, sem mutar os cabeçalhos iniciais. Expect:100-continue precede a leitura. RequestStreamBufferBytes tem padrão de 64 KiB; MaxStreamBodyBytes limita os totais, com blocos de no máximo 16 KiB/capacidade. Drene ou cancele o leitor. As próximas requisições aguardam tanto o corpo quanto a resposta; exchanges antigas não podem responder a requisições posteriores. Streams de entrada e saída progridem de forma independente. No script, server_options controla stream_requests/request_stream_buffer_bytes/max_stream_body_bytes, limites normais de corpo/cabeçalho/pendentes/tempo e TLS por valor. Exchanges em buffer rejeitam acesso ao body-stream; strings preservam NUL.

server.Shutdown(grace,operation_options) interrompe novas conexões/requisições e Accepts pendentes, fecha trabalho não aceito/ocioso e permite que exchanges entregues drenem dentro do período grace sem aceitar outra requisição. A expiração força o fechamento (bForced); ClosedConnections conta conexões ativas no início do encerramento, não a liberação física de recursos. Grace varia de 0 a 365 dias; o prazo total da operação também se aplica. Cancelamento, tempo limite ou Close encerra o trabalho com seu erro original. Encerramento concorrente relata State; um servidor já fechado repete com sucesso e 0 conexões. Retenha o handle do servidor; a destruição equivale a Close. No script, shutdown(grace_ms,total_timeout_ms), shutdown_forced/shutdown_connections e consultas de cabeçalho/trailer sem diferenciação de maiúsculas/minúsculas seguem as regras de resultados tipados.

## Exemplos

```VeroScript
VS::Network::byte_pipe output = VS::Network::create_byte_pipe(context, 65536);
VS::Http::response_builder response = VS::Http::create_response(200, "");
response.set_header("Content-Type", "text/event-stream");
VS::Http::response_stream_operation sending = exchange.reply_stream(response, output.reader(), -1, -1);
VS::Network::writable_stream writer = output.writer();
writer.write(VS::Http::encode_sse("hello", "", ""));
// On WouldBlock yield; retry the unaccepted suffix on a later tick.
writer.finish();
```

<!-- docs-navigation -->

---

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../../en-US/Reference/streaming.md) · [de-DE](../../de-DE/Reference/streaming.md) · [es-ES](../../es-ES/Reference/streaming.md) · [fr-FR](../../fr-FR/Reference/streaming.md) · [it-IT](../../it-IT/Reference/streaming.md) · [ja-JP](../../ja-JP/Reference/streaming.md) · [ko-KR](../../ko-KR/Reference/streaming.md) · [pt-BR](streaming.md) · [ru-RU](../../ru-RU/Reference/streaming.md) · [zh-CN](../../zh-CN/Reference/streaming.md) · [zh-TW](../../zh-TW/Reference/streaming.md)
