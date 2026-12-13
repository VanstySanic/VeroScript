# Proxy CONNECT WebSocket

Clientes ws/wss nativos oferecem suporte a HTTP CONNECT explícito sem Http/curl. Somente http://host:port com caminho vazio ou /, sem query nem fragmento, é aceito; esquemas não suportados geram InvalidArgument. O ambiente de proxy do processo não é lido nem alterado. A URL de proxy e a autorização têm cada uma ≤4096 bytes; a autorização não possui caracteres de controle e corresponde ao valor completo do campo.

Resolve o proxy, faz conexão TCP, envia CONNECT e depois realiza o TLS de destino para wss e o handshake WebSocket, compartilhando um único caminho original de prazo e cancelamento. O hostname de destino guia SNI/CA/identidade; a autorização de proxy vai apenas para o proxy. CONNECT aceita 2xx e no máximo oito cabeçalhos 1xx. Em caso de sucesso, entra no túnel independentemente de Content-Length/Transfer-Encoding, preservando bytes de protocolo pré-lidos. Cabeçalhos ≤64 KiB; status não 2xx, truncamento, inválido ou excesso fecha a conexão. Reserva 320 KiB de cota do contexto para o handshake até a liberação real da conexão, excluindo a memória total de TLS/SO. Opções de proxy são apenas para cliente; Listen e AcceptUpgrade as rejeitam.

No script, options.set_proxy(url,authorization), proxy_url e clear_proxy (limpa ambos) são copiados no envio. O comportamento de proxy nativo de navegador não corresponde a esta opção nativa. O exemplo proxy.vs exige um peer de eco e aceita URL de proxy, URL ws/wss, autorização e CA PEM opcional; aplicações comuns devem tratar seu próprio protocolo de mensagens.

## Exemplos

```cpp
WebSocket::FOptions options;
options.ProxyUrl = "http://127.0.0.1:8080";
options.ProxyAuthorization = "Basic ..."; // Full proxy Authorization value; empty if not required.
options.Operation.Timeout = std::chrono::seconds(10);
auto operation = WebSocket::FConnection::Connect(context, "wss://example.com/socket", options);
```

```VeroScript
VS::WebSocket::options options=VS::WebSocket::make_options();
options.set_proxy("http://127.0.0.1:8080", "");
options.set_timeout(10000);
VS::WebSocket::operation opening=VS::WebSocket::connect_with_options(context,"ws://example.com/socket",options);
```

<!-- docs-navigation -->

---

[WebSocket](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../../en-US/Reference/websocket-proxy.md) · [de-DE](../../de-DE/Reference/websocket-proxy.md) · [es-ES](../../es-ES/Reference/websocket-proxy.md) · [fr-FR](../../fr-FR/Reference/websocket-proxy.md) · [it-IT](../../it-IT/Reference/websocket-proxy.md) · [ja-JP](../../ja-JP/Reference/websocket-proxy.md) · [ko-KR](../../ko-KR/Reference/websocket-proxy.md) · [pt-BR](websocket-proxy.md) · [ru-RU](../../ru-RU/Reference/websocket-proxy.md) · [zh-CN](../../zh-CN/Reference/websocket-proxy.md) · [zh-TW](../../zh-TW/Reference/websocket-proxy.md)
