# Media GStreamer

## Использование сервиса

`VeroScript::Media::GStreamer` предоставляет провайдер `gstreamer` для `VeroScript::Media` на основе конвейера `playbin3` с цепочкой `videoconvert ! video/x-raw,format=RGBA ! appsink` и обработкой событий шины сообщений.

Вызовите `ProbeRuntime()`, чтобы проверить `FRuntimeDiagnostics` (доступность SDK, версию инициализированного GStreamer и отсутствующие плагины), `CreateService(Options, Error)` для прямого создания экземпляра сервиса или `RegisterProvider()` для регистрации `gstreamer` в `Media::GetGlobalProviderRegistry()`. Структура `FProviderOptions` настраивает `AudioSinkElementName`, `AppSinkMaxBuffers` (по умолчанию 3) и `bSyncVideoToClock` (по умолчанию `true`). Когда сессия передаёт `IAudioOutputSink`, декодированный PCM направляется в приёмник хоста вместо аудиоприёмника GStreamer по умолчанию.

## SDK и интеграция

```cmake
find_package(VeroScriptMediaGStreamer 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::MediaGStreamer)
```

Имя пакета: `vs-media-gstreamer`. Включается параметром `-DVEROSCRIPT_BUILD_MEDIA_GSTREAMER=ON` (по умолчанию `OFF`); укажите `-DVEROSCRIPT_GSTREAMER_ROOT=<path>` для линковки с изолированным SDK GStreamer (или позвольте `pkg-config` / фреймворкам macOS найти системную установку). Если во время конфигурации SDK GStreamer отсутствует, модуль собирает диагностическую заглушку времени выполнения (`VEROSCRIPT_GSTREAMER_HAS_SDK=0`), которая сообщает понятные ошибки об отсутствии SDK без поломки сборки.

- [Media](../../../../../../VeroScriptMedia/Resources/Docs/User/ru-RU/index.md) · [GUI Media](../../../../../../VeroScriptGuiMedia/Resources/Docs/User/ru-RU/index.md)
- [Audio](../../../../../../VeroScriptAudio/Resources/Docs/User/ru-RU/index.md) · [GUI](../../../../../../VeroScriptGui/Resources/Docs/User/ru-RU/index.md)

## Поддержка платформ и лицензирование

Поддерживаются Windows (MSVC `x86_64` / `arm64` / `x86` через `VEROSCRIPT_GSTREAMER_ROOT` или `GSTREAMER_1_0_ROOT_MSVC_*`), Linux (`pkg-config`) и macOS (`pkg-config`, `/Library/Frameworks/GStreamer.framework`, Homebrew или `VEROSCRIPT_GSTREAMER_ROOT`). Код обёртки VeroScript распространяется под лицензией MIT (`LICENSE`). Ядро и плагины GStreamer в основном лицензированы под LGPL-2.1-or-later (а опциональные наборы плагинов — под другими открытыми лицензиями); приложения, включающие бинарные файлы GStreamer, должны соблюдать условия лицензий выбранного дистрибутива GStreamer (см. [`NOTICE.txt`](../../../../Resources/Licenses/NOTICE.txt)).

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/ru-RU/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
