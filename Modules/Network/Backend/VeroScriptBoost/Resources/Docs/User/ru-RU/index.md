# VeroScriptBoost

`vs-boost`

## Выбор и установка бэкенда

Boost предоставляет DNS, TCP и UDP, а также возможности HTTP-сервера и WebSocket, входящие в установленный SDK. Передайте `Boost::CreateNetworkService()` в `Network::FContext`. Передайте `CreateHttpServerService()` через `Http::FServerOptions::Service`, а `CreateWebSocketService()` — через `WebSocket::FOptions::Service`. Серверные и WebSocket-сервисы требуют совместимого контекста.

В скриптах явно выбирайте `boost` для установленных сервисов Network, HTTP-сервера или WebSocket. Выбор и наследование следуют правилам [Network](../../../../../../VeroScriptNetwork/Resources/Docs/User/ru-RU/index.md#backend-selection); `boost` — это идентификатор провайдера, а не фиксированное значение по умолчанию.

## Использование нативного SDK

```cpp
#include <VeroScriptBoost.h>
#include <VeroScriptNetwork.h>

VeroScript::Network::FContext context(VeroScript::Boost::CreateNetworkService());
```

```cmake
find_package(VeroScriptBoost 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Boost)
```

Установите все точные зависимости, требуемые выбранными пакетами, включая их исходные уведомления о лицензиях. Boost владеет общей библиотекой `VeroScriptBoostRuntime`; на хостах Windows соответствующая DLL должна находиться рядом с исполняемым файлом или в каталоге нативных модулей. В Linux и macOS используйте установленные относительные пути загрузчика. На iOS используется статическая регистрация в одном образе хоста. Эти нативные бэкенды не предоставляют браузерный транспорт.

[Network](../../../../../../VeroScriptNetwork/Resources/Docs/User/ru-RU/index.md) · [HTTP](../../../../../../VeroScriptHttp/Resources/Docs/User/ru-RU/index.md) · [WebSocket](../../../../../../VeroScriptWebSocket/Resources/Docs/User/ru-RU/index.md)

<a id="system-trust"></a>

Когда для клиента включён флаг `bUseSystemTrust`, Boost добавляет системные корневые сертификаты доверия в свой контекст OpenSSL: хранилище Windows ROOT или системные якоря доверия macOS наряду со стандартными путями OpenSSL. В macOS импортируются корневые сертификаты, при этом проверка по-прежнему выполняется транспортом OpenSSL. Укажите `TrustPem` для явного добавления дополнительных корневых сертификатов или отключите системное доверие, если должны использоваться только переданные вами корни. Доступность хранилища доверия и целевую среду развёртывания необходимо проверять на реальной системе.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/ru-RU/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
