# Поддержка VeroScriptFont

## Владение исходным кодом и проверка

Этот модуль отвечает за контракты шрифтов, шейпинга и текстовой вёрстки. Его публичный интерфейс объявлен в [`Public/VeroScriptFontLayout.h`](../../../../Public/VeroScriptFontLayout.h); специфичные для модуля тестовые данные находятся в [`Resources/Tests`](../../../Tests).

Общие границы провайдеров, требования к пересборке, проверке и работе с юридическими ресурсами поддерживаются в разделе [Поддержка мультимедиа](../../../../../../../Resources/Docs/Developer/ru-RU/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Руководство пользователя](../../User/ru-RU/index.md)
- [Стандарты](../../../../../../../Resources/Docs/Standards/ru-RU/GENERAL.md)

<a id="font-layout-maintenance"></a>

Неизменяемые макеты удерживают свой текст и выбранный сервис. Их синхронизированный кэш строковых прогонов (line-run cache) хранит не более четырёх неизменяемых анализов; стилизованные фрагменты выбирают пересекающиеся логические прогоны. Пропускайте проверку UTF-8 только тогда, когда проверенный макет владеет точным буфером и длиной. Сохраняйте проверку диапазонов кластеров и порядок глифов при резервном шейпинге. `VeroScriptFontContractTests` и `VeroScriptFontLayoutContractTests` используют моки без конкретного провайдера; тесты корпуса бэкенда и скриптовые тесты относятся к FontBackend. Привязки должны явно выбирать ВМ, а не зависеть от приватных тестовых заголовков Core.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/ru-RU/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
