# Прокси CONNECT для WebSocket

Нативные клиенты `ws`/`wss` поддерживают явный HTTP CONNECT без Http и curl. Принимается только `http://host:port` с пустым путём или путём `/` без запроса и фрагмента; неподдерживаемые схемы возвращают `InvalidArgument`. Переменные окружения прокси процесса не читаются и не изменяются. URL прокси и заголовок авторизации не превышают 4096 байт каждый; строка авторизации не содержит управляющих символов и представляет собой полное значение поля.

Выполняются разрешение адреса прокси, TCP-соединение, CONNECT, затем TLS до целевого узла для `wss` и рукопожатие WebSocket — всё это разделяет единый исходный срок выполнения и путь отмены. Целевое имя хоста управляет SNI, CA и проверкой идентичности; авторизация прокси отправляется только на прокси. CONNECT принимает ответы 2xx и не более восьми заголовков 1xx. При успехе происходит вход в туннель независимо от `Content-Length`/`Transfer-Encoding` с сохранением предварительно прочитанных байтов протокола. Заголовки ограничены 64 КиБ; ответ не-2xx, усечение, некорректный формат или превышение закрывают соединение. На время рукопожатия резервируется 320 КиБ квоты контекста до фактического освобождения соединения (без учёта полной памяти TLS и ОС). Параметры прокси работают только на клиенте; `Listen`/`AcceptUpgrade` отклоняют их.

В скриптах `options.set_proxy(url,authorization)`, `proxy_url` и `clear_proxy` (очищает оба поля) копируются при отправке. Встроенное поведение прокси браузера не относится к этому нативному параметру. Пример `proxy.vs` требует эхо-узел и принимает URL прокси, URL `ws`/`wss`, авторизацию и необязательный CA в формате PEM; обычные приложения должны реализовывать собственный протокол сообщений.

## Примеры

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

[WebSocket](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/ru-RU/index.md)

[en-US](../../en-US/Reference/websocket-proxy.md) · [de-DE](../../de-DE/Reference/websocket-proxy.md) · [es-ES](../../es-ES/Reference/websocket-proxy.md) · [fr-FR](../../fr-FR/Reference/websocket-proxy.md) · [it-IT](../../it-IT/Reference/websocket-proxy.md) · [ja-JP](../../ja-JP/Reference/websocket-proxy.md) · [ko-KR](../../ko-KR/Reference/websocket-proxy.md) · [pt-BR](../../pt-BR/Reference/websocket-proxy.md) · [ru-RU](websocket-proxy.md) · [zh-CN](../../zh-CN/Reference/websocket-proxy.md) · [zh-TW](../../zh-TW/Reference/websocket-proxy.md)
