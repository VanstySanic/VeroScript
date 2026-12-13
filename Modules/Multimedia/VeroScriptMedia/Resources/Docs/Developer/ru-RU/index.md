# Поддержка VeroScriptMedia

## Владение исходным кодом и границы

Этот модуль отвечает за независимый от бэкенда контракт воспроизведения мультимедиа (`IService`, `ISession`, `FVideoFrame`, `IAudioOutputSink`, `FSessionDeliveryGuard` и `FProviderRegistry`). Его публичный интерфейс объявлен в [`Public/VeroScriptMedia.h`](../../../../Public/VeroScriptMedia.h) и должен оставаться свободным от зависимостей от GStreamer, FFmpeg, GUI или Core, чтобы провайдеры и расширения UI оставались чётко разделены.

## Сборка, цели и проверка

Собирается как статическая библиотека `VeroScriptMedia` (`VeroScript::Media`), включается опционально через `VEROSCRIPT_BUILD_MEDIA=OFF` (автоматически включается при `VEROSCRIPT_BUILD_MEDIA_GSTREAMER` или `VEROSCRIPT_BUILD_GUI_MEDIA`). Устанавливается в составе компонента `VeroScriptMedia` с файлом конфигурации CMake точной версии `VeroScriptMediaConfig.cmake`. Контрактные тесты находятся в [`Resources/Tests/MediaContractTests.cpp`](../../../Tests/MediaContractTests.cpp) (`VeroScriptMediaContractTests`).

Общие границы провайдеров, требования к пересборке, проверке и работе с юридическими ресурсами поддерживаются в разделе [Поддержка мультимедиа](../../../../../../../Resources/Docs/Developer/ru-RU/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Руководство пользователя](../../User/ru-RU/index.md)
- [Стандарты](../../../../../../../Resources/Docs/Standards/ru-RU/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/ru-RU/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
