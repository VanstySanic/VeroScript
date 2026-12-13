# VeroScriptBoost

Модуль Boost отвечает за Asio/Beast, интеграцию OpenSSL и `Private/Runtime` (`VeroScriptBoostRuntime`). Конкретные реализации и перечни сторонних исходников должны оставаться в этом модуле; интерфейсный SDK не зависит от этих типов.

Общее владение контекстами и операциями, композиция реестра, границы SDK и параметры сборки поддерживаются в [Network](../../../../../../VeroScriptNetwork/Resources/Docs/Developer/ru-RU/index.md).

[CMakeLists.txt](../../../../CMakeLists.txt) · [README](../../../../README.md) · [Пользователь](../../User/ru-RU/index.md)

<a id="provider-registration"></a>

Провайдер `boost` регистрирует `network` (`veroscript.network`), а также `http-server` (`veroscript.http.server`) и `websocket-client` / `websocket-server` (`veroscript.websocket`), когда соответствующие протокольные цели включены. Эти контракты используют версию `0.1.1`. Полезной нагрузкой фабрик являются `Network::Backend::IService*`, `Http::Backend::IServerService*` и `WebSocket::Backend::IService*` соответственно. Фабрики не хранят состояния, регистрация не запускает ввод-вывод, а неизвестная конфигурация отклоняется. Динамическое обнаружение использует `veroscript_extension_query`; статическая регистрация использует `veroscript_boost_query` / `Boost::QueryModule`. Только Boost владеет `VeroScriptBoostRuntime`; фронтенды и Curl не должны устанавливать вторую копию. Проверяйте метаданные включённых/отключённых протоколов, аренду ресурсов (leases) и перенесённых потребителей в соответствии с идентификаторами foundation/Core.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/Developer/ru-RU/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
