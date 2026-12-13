# VeroScriptCurl

Модуль Curl отвечает за конкретную реализацию HTTP-клиента в `Private/HttpClient.cpp`, конфигурацию зависимостей curl и исходные уведомления о лицензиях curl. Его провайдер реализует контракт Http; он не владеет транспортом Boost или сервисами WebSocket.

Общее владение контекстами и операциями, композиция реестра, границы SDK и параметры сборки поддерживаются в [Network](../../../../../../VeroScriptNetwork/Resources/Docs/Developer/ru-RU/index.md).

[CMakeLists.txt](../../../../CMakeLists.txt) · [README](../../../../README.md) · [Пользователь](../../User/ru-RU/index.md)

<a id="provider-registration"></a>

Провайдер `curl` регистрирует `http-client` / `veroscript.http.client` / `0.1.1` с полезной нагрузкой фабрики `Http::Backend::IClientService*`. Фабрики не хранят состояния; регистрация не запускает ввод-вывод и отклоняет неизвестную конфигурацию. Динамическое обнаружение использует `veroscript_extension_query`; статическая регистрация использует `veroscript_curl_query` / `Curl::QueryModule`. Curl потребляет непрозрачные невладеющие перехватчики готовности сокетов и таймеров и не имеет зависимости от заголовочных файлов или библиотек Boost. Его HTTPS-бэкенд следует собственной конфигурации TLS библиотеки curl. Храните встроенные патчи curl, конфигурацию развёртывания статических зависимостей и требования к системным библиотекам Unix в этом модуле; проверяйте отсутствующие или несовместимые сервисы, аренду ресурсов (leases) и перенесённых потребителей SDK/пакетов на реальной сборке.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/Developer/ru-RU/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
