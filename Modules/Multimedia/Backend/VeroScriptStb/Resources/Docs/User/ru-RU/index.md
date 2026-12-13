# Stb

Бинарные сэмплы PGM/PPM нормализуются в RGBA8 с использованием `Maxval` (1–65535). Некорректные максимумы или сэмплы вне диапазона 0–Maxval завершаются ошибкой без изменения выходных данных. Полнодиапазонное декодирование 255/65535 сохраняет прежнее поведение квантования и порядка байтов.

## Использование сервиса

`Stb::CreateImageService()` предоставляет сервис `image/stb`. PNG, JPEG, BMP, TGA и другие включённые форматы stb_image декодируются в sRGB RGBA8 с прямой альфой (straight-alpha); GIF возвращает первый кадр. Вывод HDR/float отключён. Строки BMP сверху вниз, порядок байтов 16-битных PGM/PPM и CgBI PNG нормализуются к этому контракту. При ошибке выходные данные сохраняются, и действуют явные ограничения декодирования.

Сервис поддерживает конкурентные вызовы с раздельными выходными данными и ошибками, а также неизменяемыми входными данными на время каждого вызова. Сборки без локального хранилища потока декодера сериализуют декодирование между экземплярами. Используйте скриптовые привязки Image для `VS::Image`; опциональный `VeroScriptStbModule` предоставляет провайдер, а не этот скриптовый API. Устанавливайте Image, Stb и их соответствующие компоненты Bindings вместе.

## SDK и интеграция

```cmake
find_package(VeroScriptStb 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Stb)
```

Нативный SDK можно использовать без Core. Скриптовые привязки и нативные провайдеры являются необязательными и должны соответствовать фактической сборке Core, публичному ABI и инструментарию; одного совпадения версии продукта недостаточно. Установите нативные зависимости, а также все запрошенные компоненты Bindings.

- [Image](../../../../../../VeroScriptImage/Resources/Docs/User/ru-RU/index.md) · [Font](../../../../../../VeroScriptFont/Resources/Docs/User/ru-RU/index.md)
- [GUI](../../../../../../VeroScriptGui/Resources/Docs/User/ru-RU/index.md)

## Ограниченное декодирование анимированных GIF (0.6.1)

`DecodeAnimated` декодирует многокадровые изображения GIF в `Image::FDecodedAnimatedImage` (кадры sRGB RGBA8 с прямой альфой, задержками в миллисекундах для каждого кадра и счётчиком циклов), соблюдая `FAnimatedDecodeOptions` (`MaxFrames`, `MaxTotalBytes` и `FrameOptions`). Однокадровый метод `Decode` по-прежнему возвращает первый кадр GIF.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/ru-RU/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
