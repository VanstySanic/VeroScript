# Сопровождение фронтенда P2P

`VeroScriptP2P.h` определяет независимый от провайдера C++-контракт. Сервис `p2p` использует `veroscript.p2p.data-transport` версии `0.1.1`. Относитесь к ней независимо от версии модуля. `CreatePeer` удерживает провайдер и сериализует операции узла. Возвращаемые каналы удерживают собственную аренду провайдера (lease). При перезапуске создавайте заменяющий транспорт до закрытия старого.

Включите `VEROSCRIPT_BUILD_P2P` для сборки фронтенда. [Провайдер DataChannel](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/Developer/ru-RU/index.md) включает его как зависимость и регистрирует транспорт отдельно. При включённом `VEROSCRIPT_NETWORK_BUILD_BINDINGS` запрашивайте компонент CMake `Bindings` с соответствующей сборкой Core. Сохраняйте `p2p.binding` и его аргумент `{0}` во всех ресурсах локализации в `Resources/Localization`.

Проверки пакетов модулей и потребителей SDK используют `Resources/Tests/PeerExchange.vs` для покрытия автоматического и явного выбора бэкенда, текстового и бинарного обмена и закрытия каналов. Общие правила регистрации провайдеров и работы с ресурсами описаны в [руководстве по сопровождению Network](../../../../../VeroScriptNetwork/Resources/Docs/Developer/ru-RU/index.md).

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
