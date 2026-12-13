# Диагностика и локализация

Используйте `FError::Code`/`Id()` и `error.message_id()` в скриптах для программной логики; исходный текст сообщения не является стабильным протоколом. Локализованная диагностика поставляется в `Resources/Localization/<locale>/json.json`. Категории, представление путей и ошибки привязок переводятся; подробности от бэкенда и пользовательских конвертеров остаются в исходном виде.

`FScriptError.MessageId`/`MessageArgs` могут форматироваться диагностическим сервисом хоста. Обычные ошибки JSON принимают два аргумента: исходную подробность и JSON Pointer экземпляра (пустой для корня). `json.mapping.declaration` принимает один аргумент с подробностью. При отсутствии каталогов или языков используется авторитетный английский без изменения категории или пути. Сбой выделения памяти для метаданных отображения сохраняет исходную ошибку.

Не выбрасывающий исключения тип `VS::Json::error` предоставляет `message_id`, `message` и `instance_pointer` с теми же правилами аргументов. Независимый C++ SDK не компонуется с Core и не владеет глобальным языковым состоянием. Подключите установленный каталог `share/VeroScriptJson/Resources/Localization` в резолвере ресурсов хоста; сохраняйте `json.json` при объединении с каталогами других модулей.

<!-- docs-navigation -->

---

[JSON](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/ru-RU/index.md)

[en-US](../../en-US/Reference/diagnostics.md) · [de-DE](../../de-DE/Reference/diagnostics.md) · [es-ES](../../es-ES/Reference/diagnostics.md) · [fr-FR](../../fr-FR/Reference/diagnostics.md) · [it-IT](../../it-IT/Reference/diagnostics.md) · [ja-JP](../../ja-JP/Reference/diagnostics.md) · [ko-KR](../../ko-KR/Reference/diagnostics.md) · [pt-BR](../../pt-BR/Reference/diagnostics.md) · [ru-RU](diagnostics.md) · [zh-CN](../../zh-CN/Reference/diagnostics.md) · [zh-TW](../../zh-TW/Reference/diagnostics.md)
