# Диагностика и локализация

Модули Network, Http и WebSocket владеют файлами `network.json`, `http.json` и `websocket.json` в каталоге `Resources/Localization/<locale>`. `FError::Id()` стабилен, не выделяет память, пуст при успехе и возвращает `network.unknown` для неизвестного значения перечисления. Протокольные транспорты разделяют этот домен ошибок. `operation.message_id`, `error_code` и `error` предоставляют идентификатор, код и исходную подробность ошибки; у ожидающей операции идентификатор также может быть пустым, поэтому всё равно проверяйте состояние и признак успеха. Диагностика потоков, SSE, multipart, попыток/истории и переподключения следует тем же правилам.

Аргумент 0 содержит исходную подробность ошибки. Категории переводятся, а подробности от бэкенда остаются в исходном виде; никогда не стройте ветвление логики на переведённых сообщениях или сообщениях ОС. Синхронные ошибки привязок используют `network.binding`, `http.binding` и `websocket.binding` через `FScriptError.MessageId` и `MessageArgs`. Существующие ошибки и первый сбой сохраняются даже при ошибке выделения памяти под метаданные отображения. Независимые нативные SDK не имеют зависимости от Core или глобального языка.

Подключите `share/VeroScript<Module>/Resources/Localization` из каждого установленного модуля в резолвере ресурсов хоста. Модулям Http и WebSocket также необходим файл `network.json` их зависимости Network; они не дублируют его. Объединённый хост может подключать эти каталоги модулей по отдельности или развернуть объединённый корень каталогов, сохраняющий все необходимые файлы компонентов.

<!-- docs-navigation -->

---

[Network](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/ru-RU/index.md)

[en-US](../../en-US/Reference/diagnostics.md) · [de-DE](../../de-DE/Reference/diagnostics.md) · [es-ES](../../es-ES/Reference/diagnostics.md) · [fr-FR](../../fr-FR/Reference/diagnostics.md) · [it-IT](../../it-IT/Reference/diagnostics.md) · [ja-JP](../../ja-JP/Reference/diagnostics.md) · [ko-KR](../../ko-KR/Reference/diagnostics.md) · [pt-BR](../../pt-BR/Reference/diagnostics.md) · [ru-RU](diagnostics.md) · [zh-CN](../../zh-CN/Reference/diagnostics.md) · [zh-TW](../../zh-TW/Reference/diagnostics.md)
