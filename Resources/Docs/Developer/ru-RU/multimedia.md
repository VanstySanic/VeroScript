# Сопровождение мультимедиа

Это общее руководство сопровождающего определяет границы провайдеров и процедуру проверки, используемые во всех мультимедийных модулях. Публичное поведение и API остаются в руководстве User каждого модуля; детали реализации остаются в его руководстве Developer.

Сохраняйте публичные заголовки независимыми от типов сторонних библиотек. Обобщённые контракты принадлежат их модулю Media; конкретные библиотеки и оригинальные уведомления принадлежат выбранному бэкенду. Сохраняйте контракты ошибок/вывода и владения при обновлении провайдера. Пересобирайте провайдер и потребителя вместе после изменения сервисного контракта или идентификатора Core.

Используйте точку входа CMake модуля и тесты, зарегистрированные в его CMakeLists.txt, когда выполнение разрешено. Проверяйте установленных потребителей CMake, опциональных потребителей скриптовых/нативных провайдеров и каждую заявленную платформу отдельно. Статические проверки документов и ресурсов не сертифицируют рендеринг, шрифты, устройства, мобильные цели или интеграцию с IDE. Не включайте временные замеры в руководства User.

Сохраняйте оригинальные лицензии и перечни зафиксированных исходников каждой распространяемой зависимости. Юридические тексты сторонних компонентов сохраняют свой исходный язык.

Для сборок из исходного кода, включающих привязки Core, следуйте [выбору Core SDK](../../../../VeroScript/Resources/Docs/Developer/ru-RU/build-and-assets.md#source-core-sdk-selection).

## Руководства модулей

| Модуль | Использование | Сопровождение |
| --- | --- | --- |
| VeroScriptPlatform | [User](../../../../Modules/Multimedia/VeroScriptPlatform/Resources/Docs/User/ru-RU/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptPlatform/Resources/Docs/Developer/ru-RU/index.md) |
| VeroScriptGraphics | [User](../../../../Modules/Multimedia/VeroScriptGraphics/Resources/Docs/User/ru-RU/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptGraphics/Resources/Docs/Developer/ru-RU/index.md) |
| VeroScriptAudio | [User](../../../../Modules/Multimedia/VeroScriptAudio/Resources/Docs/User/ru-RU/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptAudio/Resources/Docs/Developer/ru-RU/index.md) |
| VeroScriptImage | [User](../../../../Modules/Multimedia/VeroScriptImage/Resources/Docs/User/ru-RU/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptImage/Resources/Docs/Developer/ru-RU/index.md) |
| VeroScriptFont | [User](../../../../Modules/Multimedia/VeroScriptFont/Resources/Docs/User/ru-RU/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptFont/Resources/Docs/Developer/ru-RU/index.md) |
| VeroScriptGui | [User](../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/User/ru-RU/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/Developer/ru-RU/index.md) |
| VeroScriptSdl3 | [User](../../../../Modules/Multimedia/Backend/VeroScriptSdl3/Resources/Docs/User/ru-RU/index.md) | [Developer](../../../../Modules/Multimedia/Backend/VeroScriptSdl3/Resources/Docs/Developer/ru-RU/index.md) |
| VeroScriptStb | [User](../../../../Modules/Multimedia/Backend/VeroScriptStb/Resources/Docs/User/ru-RU/index.md) | [Developer](../../../../Modules/Multimedia/Backend/VeroScriptStb/Resources/Docs/Developer/ru-RU/index.md) |
| VeroScriptFontBackend | [User](../../../../Modules/Multimedia/Backend/VeroScriptFontBackend/Resources/Docs/User/ru-RU/index.md) | [Developer](../../../../Modules/Multimedia/Backend/VeroScriptFontBackend/Resources/Docs/Developer/ru-RU/index.md) |
| VeroScriptRmlUi | [User](../../../../Modules/Multimedia/Backend/VeroScriptRmlUi/Resources/Docs/User/ru-RU/index.md) | [Developer](../../../../Modules/Multimedia/Backend/VeroScriptRmlUi/Resources/Docs/Developer/ru-RU/index.md) |
| VeroScriptMedia | [User](../../../../Modules/Multimedia/VeroScriptMedia/Resources/Docs/User/ru-RU/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptMedia/Resources/Docs/Developer/ru-RU/index.md) |
| VeroScriptMediaGStreamer | [User](../../../../Modules/Multimedia/Backend/VeroScriptMediaGStreamer/Resources/Docs/User/ru-RU/index.md) | [Developer](../../../../Modules/Multimedia/Backend/VeroScriptMediaGStreamer/Resources/Docs/Developer/ru-RU/index.md) |
| VeroScriptCEF | [User](../../../../Modules/Multimedia/VeroScriptCEF/Resources/Docs/User/ru-RU/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptCEF/Resources/Docs/Developer/ru-RU/index.md) |
| VeroScriptWebView | [User](../../../../Modules/Multimedia/VeroScriptWebView/Resources/Docs/User/ru-RU/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptWebView/Resources/Docs/Developer/ru-RU/index.md) |
| VeroScriptWebViewBackend | [User](../../../../Modules/Multimedia/Backend/VeroScriptWebViewBackend/Resources/Docs/User/ru-RU/index.md) | [Developer](../../../../Modules/Multimedia/Backend/VeroScriptWebViewBackend/Resources/Docs/Developer/ru-RU/index.md) |
| VeroScriptGuiMedia | [User](../../../../Modules/Multimedia/VeroScriptGuiMedia/Resources/Docs/User/ru-RU/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptGuiMedia/Resources/Docs/Developer/ru-RU/index.md) |
| VeroScriptGuiCEF | [User](../../../../Modules/Multimedia/VeroScriptGuiCEF/Resources/Docs/User/ru-RU/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptGuiCEF/Resources/Docs/Developer/ru-RU/index.md) |
| VeroScriptGuiWebView | [User](../../../../Modules/Multimedia/VeroScriptGuiWebView/Resources/Docs/User/ru-RU/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptGuiWebView/Resources/Docs/Developer/ru-RU/index.md) |

Агрегатная установка компонентов GUI и базовых модулей использует области видимости `block(SCOPE_FOR VARIABLES ...)` CMake 3.25+. Восстанавливайте выбор каждого вложенного компонента с передачей `CMAKE_INSTALL_MANIFEST_FILES` и `CMAKE_ABSOLUTE_DESTINATION_FILES`. Это сохраняет установку зависимостей и перечень их файлов во вложенных компонентах Gui/RmlUi/ресурсов; установленные потребители SDK и финальная фильтрация выпуска остаются отдельными проверками.

<!-- docs-navigation -->

---

[Сопровождение документации](index.md)

[en-US](../en-US/multimedia.md) · [de-DE](../de-DE/multimedia.md) · [es-ES](../es-ES/multimedia.md) · [fr-FR](../fr-FR/multimedia.md) · [it-IT](../it-IT/multimedia.md) · [ja-JP](../ja-JP/multimedia.md) · [ko-KR](../ko-KR/multimedia.md) · [pt-BR](../pt-BR/multimedia.md) · [ru-RU](multimedia.md) · [zh-CN](../zh-CN/multimedia.md) · [zh-TW](../zh-TW/multimedia.md)
