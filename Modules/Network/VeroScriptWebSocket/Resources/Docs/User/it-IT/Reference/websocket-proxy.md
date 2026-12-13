# Proxy CONNECT per WebSocket

I client nativi `ws`/`wss` supportano HTTP `CONNECT` esplicito senza Http né curl. È accettato solo `http://host:port` con percorso vuoto o `/`, senza query né frammento; gli schemi non supportati producono `InvalidArgument`. L'ambiente proxy del processo non viene né letto né modificato. URL del proxy e autorizzazione hanno ciascuno lunghezza ≤4096 byte; l'autorizzazione non contiene caratteri di controllo ed è il valore completo del campo header.

Il client risolve il proxy, stabilisce la connessione TCP, invia `CONNECT`, quindi esegue il TLS verso il target per `wss` e l'handshake WebSocket, condividendo un'unica scadenza originale e un unico percorso di annullamento. L'hostname del target guida SNI, CA e verifica dell'identità; l'autorizzazione del proxy viene inviata esclusivamente al proxy. `CONNECT` accetta risposte `2xx` e al massimo otto intestazioni `1xx`. In caso di successo entra nel tunnel indipendentemente da `Content-Length` o `Transfer-Encoding`, preservando i byte di protocollo preletti. Gli header sono limitati a ≤64 KiB; risposte non `2xx`, troncamento, formato non valido o superamento chiudono la connessione. Viene riservata una quota di contesto di 320 KiB per l'handshake fino al rilascio effettivo della connessione, esclusa la memoria completa TLS e del sistema operativo. Le opzioni proxy sono solo lato client; `Listen` e `AcceptUpgrade` le rifiutano.

Negli script, `options.set_proxy(url, authorization)`, `proxy_url` e `clear_proxy` (che azzera entrambi) vengono copiati al momento dell'invio. Il comportamento proxy nativo del browser non corrisponde a questa opzione nativa. L'esempio `proxy.vs` richiede un peer echo e accetta URL del proxy, URL `ws`/`wss`, autorizzazione e PEM CA opzionale; le normali applicazioni devono gestire il proprio protocollo di messaggistica.

## Esempi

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

[WebSocket](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../../en-US/Reference/websocket-proxy.md) · [de-DE](../../de-DE/Reference/websocket-proxy.md) · [es-ES](../../es-ES/Reference/websocket-proxy.md) · [fr-FR](../../fr-FR/Reference/websocket-proxy.md) · [it-IT](websocket-proxy.md) · [ja-JP](../../ja-JP/Reference/websocket-proxy.md) · [ko-KR](../../ko-KR/Reference/websocket-proxy.md) · [pt-BR](../../pt-BR/Reference/websocket-proxy.md) · [ru-RU](../../ru-RU/Reference/websocket-proxy.md) · [zh-CN](../../zh-CN/Reference/websocket-proxy.md) · [zh-TW](../../zh-TW/Reference/websocket-proxy.md)
