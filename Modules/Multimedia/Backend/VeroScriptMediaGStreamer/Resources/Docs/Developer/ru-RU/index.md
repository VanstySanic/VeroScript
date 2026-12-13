# Поддержка VeroScriptMediaGStreamer

## Владение исходным кодом и границы

Этот модуль бэкенда отвечает за реализацию `gstreamer` для `VeroScript::Media`. Его публичный интерфейс объявлен в [`Public/VeroScriptMediaGStreamer.h`](../../../../Public/VeroScriptMediaGStreamer.h), а все заголовки и библиотеки GStreamer остаются приватными в `Private/VeroScriptMediaGStreamer.cpp`. Поиск SDK проверяет `VEROSCRIPT_GSTREAMER_ROOT`, переменные Windows `GSTREAMER_1_0_ROOT_MSVC_{X86_64,ARM64,X86}`, `pkg-config` (`gstreamer-1.0`, `gstreamer-app-1.0`, `gstreamer-video-1.0`, `gstreamer-audio-1.0`, `gstreamer-pbutils-1.0`), а также фреймворки macOS и префиксы Homebrew.

## Сборка, цели и проверка

Собирается как статическая библиотека `VeroScriptMediaGStreamer` (`VeroScript::MediaGStreamer`, линкуется с `VeroScript::Media`) при `VEROSCRIPT_BUILD_MEDIA_GSTREAMER=OFF` и чисто компилируется как в режиме с SDK (`VEROSCRIPT_GSTREAMER_HAS_SDK=1`), так и в режиме диагностической заглушки (`0`). Устанавливается в составе компонента `VeroScriptMediaGStreamer` вместе с `Resources/Licenses/NOTICE.txt` (`licenses/GStreamer`). Тесты находятся в [`Resources/Tests/MediaGStreamerTests.cpp`](../../../Tests/MediaGStreamerTests.cpp) (`VeroScriptMediaGStreamerTests`), причём в Windows переменные окружения тестов `PATH` и `GST_PLUGIN_PATH` настраиваются автоматически при обнаружении SDK.

Общие границы провайдеров, требования к пересборке, проверке и работе с юридическими ресурсами поддерживаются в разделе [Поддержка мультимедиа](../../../../../../../../Resources/Docs/Developer/ru-RU/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Руководство пользователя](../../User/ru-RU/index.md)
- [Стандарты](../../../../../../../../Resources/Docs/Standards/ru-RU/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/Developer/ru-RU/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
