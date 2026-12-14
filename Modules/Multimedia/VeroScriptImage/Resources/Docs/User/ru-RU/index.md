# Image

## Использование сервиса

`Image::IService::Decode` формирует плотно упакованный sRGB RGBA8 с прямой альфой (straight-alpha); при ошибке декодирования сохраняется предыдущий результат. `Image::Validate` проверяет размеры и объём буфера. `FDecodeOptions` по умолчанию ограничивает каждую сторону 16 384 пикселями, общий размер 16 777 216 пикселями и исходные данные 64 МиБ. Вызывающая сторона отвечает за поиск ресурсов, кэширование и загрузку на GPU. Контракт: `image` / `veroscript.image` / `0.1.0`.

Декодер предоставляет провайдер, например `stb`. При зарегистрированных привязках Image используйте `VS::Image::Service::Create("stb").Load("image.png")` или `Decode(bytes)`. Размеры и индексы в скриптах имеют тип `int64`; скриптовый адаптер применяет ограничения по умолчанию, в том числе до копирования слишком большой исходной строки. Внедрённый загрузчик разрешает ресурсы; без него файловые пути разрешаются относительно рабочего каталога процесса.

## SDK и интеграция

```cmake
find_package(VeroScriptImage 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Image)
```

Нативный SDK можно использовать без Core. Скриптовые привязки и нативные провайдеры являются необязательными и должны соответствовать фактической сборке Core, публичному ABI и инструментарию; одного совпадения версии продукта недостаточно. Установите нативные зависимости, а также все запрошенные компоненты Bindings.

- [Image](index.md) · [Font](../../../../../VeroScriptFont/Resources/Docs/User/ru-RU/index.md)
- [GUI](../../../../../VeroScriptGui/Resources/Docs/User/ru-RU/index.md)

## Декодирование статических SVG хостом и ограниченные анимированные изображения (0.6.1)

- **Декодирование статических SVG в RGBA8 хостом (`IMG-01`)**: хосты могут передавать пользовательский обратный вызов `FImageDecoder` (используемый путями `DecodeImage` в GUI/RmlUi) для растеризации статических SVG-ресурсов в sRGB RGBA8 с прямой альфой в пределах ограничений `FDecodeOptions`; возврат `false` с пустой ошибкой делегирует нераспознанные форматы декодеру `IService` по умолчанию.
- **Ограниченное многокадровое декодирование анимаций (`IMG-02`)**: `IService::DecodeAnimated` декодирует анимированные изображения в `FDecodedAnimatedImage` (`Width`, `Height`, `LoopCount`, `bAnimated`, `Frames` с RGBA8 и `DelayMilliseconds`), проверяемые через `Image::ValidateAnimated` по `FAnimatedDecodeOptions` (`FrameOptions`, `MaxFrames = 1024`, `MaxTotalBytes = 128 MiB`). При ошибке выходной параметр сохраняется; GUI воспроизводит декодированные кадры через `Gui::FAnimatedImagePlayer`.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/ru-RU/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
