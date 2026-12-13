# WebSocket-CONNECT-Proxy

Native `ws`/`wss`-Clients unterstützen explizites HTTP `CONNECT` ohne Http/curl. Akzeptiert wird ausschließlich `http://host:port` mit leerem Pfad oder `/`, ohne Query oder Fragment; nicht unterstützte Schemata ergeben `InvalidArgument`. Die Proxy-Umgebung des Prozesses wird weder gelesen noch verändert. Proxy-URL und Autorisierung sind jeweils ≤4096 Bytes lang; die Autorisierung enthält keine Steuerzeichen und ist der vollständige Feldwert.

Proxy-Auflösung, TCP-Verbindung, `CONNECT`, anschließend Ziel-TLS für `wss` und der WebSocket-Handshake teilen sich eine einzige ursprüngliche Frist und denselben Abbruchpfad. Der Ziel-Hostname steuert SNI, CA und Identität; die Proxy-Autorisierung geht ausschließlich an den Proxy. `CONNECT` akzeptiert 2xx und höchstens acht 1xx-Köpfe. Bei Erfolg wird unabhängig von `Content-Length`/`Transfer-Encoding` in den Tunnel eingetreten, wobei bereits vorab gelesene Protokollbytes erhalten bleiben. Header sind ≤64 KiB; Nicht-2xx, Kürzung, ungültige Daten oder Überschreitung schließen die Verbindung. Für den Handshake werden bis zur tatsächlichen Verbindungsfreigabe 320 KiB Kontextkontingent reserviert, ausgenommen vollständiger TLS-/Betriebssystemspeicher. Proxy-Optionen gelten nur für Clients; `Listen` und `AcceptUpgrade` lehnen sie ab.

Im Skript werden `options.set_proxy(url, authorization)`, `proxy_url` und `clear_proxy` (löscht beides) bei der Einreichung kopiert. Browser-natives Proxy-Verhalten entspricht nicht dieser nativen Option. Das Beispiel `proxy.vs` erfordert einen Echo-Peer und akzeptiert Proxy-URL, `ws`/`wss`-URL, Autorisierung und optionales CA-PEM; reguläre Anwendungen müssen ihr eigenes Nachrichtenprotokoll selbst handhaben.

## Beispiele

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

[WebSocket](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../../en-US/Reference/websocket-proxy.md) · [de-DE](websocket-proxy.md) · [es-ES](../../es-ES/Reference/websocket-proxy.md) · [fr-FR](../../fr-FR/Reference/websocket-proxy.md) · [it-IT](../../it-IT/Reference/websocket-proxy.md) · [ja-JP](../../ja-JP/Reference/websocket-proxy.md) · [ko-KR](../../ko-KR/Reference/websocket-proxy.md) · [pt-BR](../../pt-BR/Reference/websocket-proxy.md) · [ru-RU](../../ru-RU/Reference/websocket-proxy.md) · [zh-CN](../../zh-CN/Reference/websocket-proxy.md) · [zh-TW](../../zh-TW/Reference/websocket-proxy.md)
