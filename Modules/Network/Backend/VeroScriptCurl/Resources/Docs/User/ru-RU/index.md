# VeroScriptCurl

`vs-curl`

## Выбор и установка бэкенда

Curl предоставляет HTTP-клиенты, пулы соединений, cookies, перенаправления, повторные попытки и потоковую передачу. Передайте `Curl::CreateHttpClientService()` в `Http::FClient` или в `Http::FSseClientOptions::Service`. Контекст должен предоставлять совместимые невладеющие сервисы отслеживания сокетов и таймеров; этот исполнитель предоставляет Boost. Curl не выбирает и не устанавливает его автоматически. HTTPS использует выбранную реализацию TLS библиотеки curl независимо от TLS сервера.

В скриптах явно выбирайте `curl` для запросов HTTP-клиента или SSE и отдельно выбирайте совместимый контекст Network. Выбор и наследование следуют правилам [Network](../../../../../../VeroScriptNetwork/Resources/Docs/User/ru-RU/index.md#backend-selection); `curl` — это идентификатор провайдера, а не фиксированное значение по умолчанию.

## Использование нативного SDK

```cpp
#include <VeroScriptBoost.h>
#include <VeroScriptCurl.h>
#include <VeroScriptHttp.h>

VeroScript::Network::FContext context(VeroScript::Boost::CreateNetworkService());
VeroScript::Http::FClient client(context, VeroScript::Curl::CreateHttpClientService());
```

```cmake
find_package(VeroScriptBoost 0.7.1 EXACT CONFIG REQUIRED)
find_package(VeroScriptCurl 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Boost VeroScript::Curl)
```

Установите точные зависимости и исходные уведомления о лицензиях, требуемые выбранным SDK и исполнителем. При использовании исполнителя Boost, показанного выше, следуйте его [руководству по развёртыванию](../../../../../VeroScriptBoost/Resources/Docs/User/ru-RU/index.md). Эти нативные провайдеры не предоставляют браузерный транспорт.

[Network](../../../../../../VeroScriptNetwork/Resources/Docs/User/ru-RU/index.md) · [HTTP](../../../../../../VeroScriptHttp/Resources/Docs/User/ru-RU/index.md) · [WebSocket](../../../../../../VeroScriptWebSocket/Resources/Docs/User/ru-RU/index.md)

<a id="system-trust"></a>

Встроенная сборка curl для macOS включает OpenSSL с Apple SecTrust. Если `CaFile` явно не задан, используется нативная интеграция доверия; явный файл CA выбирает переданные для этого запроса сертификаты доверия. Встроенный curl для Windows использует Schannel, тогда как остальные встроенные нативные цели используют настроенные для них пути доверия OpenSSL. SDK с системной библиотекой libcurl следует конфигурации TLS и доверия этой библиотеки. Эти настройки не зависят от TLS сервера/WSS в Boost.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/ru-RU/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
