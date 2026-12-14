# Media

## Использование сервиса

`VeroScript::Media` определяет независимый от бэкенда контракт сервиса воспроизведения мультимедиа (`media` / `veroscript.media` / `0.1.0`). Приложения получают сервис из `Media::GetGlobalProviderRegistry()` (например, `gstreamer`) и создают экземпляры `ISession` с параметрами `FSessionOptions`.

Сессии управляют `Load`, `Play`, `Pause`, `Seek`, `SetVolume`, `SetMuted` и `Close`, доставляя собственные кадры `FVideoFrame` в формате RGBA8 с прямой альфой, ограниченные `MaxFrameWidth` / `MaxFrameHeight` (16 384) и `MaxFrameBytes` (128 МиБ). Каждый кадр разделяет `MediaPositionNanoseconds` и `PresentationTimestampNanoseconds` и несёт `SegmentGeneration`, контролируемый `FSessionDeliveryGuard` поверх ограниченной очереди кадров (`MaxQueuedFrames` в диапазоне 1..32). Хосты могут опционально подключить `IAudioOutputSink` (`bUseHostAudioSink = true`) с `FAudioClockReading` для внешнего воспроизведения звука и синхронизации часов аудио и видео.

## SDK и интеграция

```cmake
find_package(VeroScriptMedia 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Media)
```

Имя пакета: `vs-media`. Включается в корневой сборке VeroScript параметром `-DVEROSCRIPT_BUILD_MEDIA=ON` (по умолчанию `OFF`; включается автоматически при `VEROSCRIPT_BUILD_MEDIA_GSTREAMER=ON` или `VEROSCRIPT_BUILD_GUI_MEDIA=ON`). Нативный статический SDK на C++17 не имеет зависимостей от Core или сторонних мультимедийных бэкендов и может использоваться автономно.

- [Media GStreamer](../../../../../Backend/VeroScriptMediaGStreamer/Resources/Docs/User/ru-RU/index.md) · [GUI Media](../../../../../VeroScriptGuiMedia/Resources/Docs/User/ru-RU/index.md)
- [Audio](../../../../../VeroScriptAudio/Resources/Docs/User/ru-RU/index.md) · [GUI](../../../../../VeroScriptGui/Resources/Docs/User/ru-RU/index.md)

## Поддержка платформ и лицензирование

Поддерживается на всех настольных платформах C++17 (Windows, macOS, Linux) как чистая библиотека контрактов и защиты доставки. Фактическое декодирование кодеков и контейнеров требует зарегистрированного провайдера, такого как `VeroScriptMediaGStreamer`. Распространяется под лицензией MIT (`LICENSE`); обязательства по сторонним кодекам и конвейерам определяются выбранным провайдером.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/ru-RU/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
