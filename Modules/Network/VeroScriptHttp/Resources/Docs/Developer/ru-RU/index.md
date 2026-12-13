# HTTP: распределение ответственности в исходном коде

Модуль Http отвечает за контракты фасадов запросов/ответов и клиента/сервера, привязки протокола и собственную конфигурацию пакета. Его перехватчики в `Internal/` подключают провайдеры клиента Curl и сервера Boost; общие транспортные контракты остаются в Network.

Общее владение контекстами и операциями, композиция реестра, границы SDK и параметры сборки поддерживаются в [Network](../../../../../VeroScriptNetwork/Resources/Docs/Developer/ru-RU/index.md).

[CMakeLists.txt](../../../../CMakeLists.txt) · [README](../../../../README.md) · [Пользователь](../../User/ru-RU/index.md)

<!-- docs-navigation -->

---

[Пользователь](../../User/ru-RU/index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/ru-RU/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
