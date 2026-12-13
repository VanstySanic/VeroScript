# Поддержка VeroScriptGuiMedia

## Владение исходным кодом и границы

Это расширение GUI отвечает за `FMediaPlayerWidget` ([`Public/VeroScriptGuiMedia.h`](../../../../Public/VeroScriptGuiMedia.h)), точку входа динамического модуля (`Private/VeroScriptGuiMediaModule.cpp`, `PackageName = "vs-gui-media"`), скриптовые объявления (`Resources/Scripts/GuiMedia/VeroScriptGuiMedia.vs`) и метаданные привязок (`Resources/Metadata/bindings.json`). Оно должно оставаться независимым по линковке от `VeroScriptMediaGStreamer` и любого другого конкретного медиа-провайдера.

## Сборка, цели и проверка

Управляется параметром `VEROSCRIPT_BUILD_GUI_MEDIA=OFF` (требует `VEROSCRIPT_BUILD_GUI=ON`), собирая `VeroScriptGuiMedia` (`VeroScript::GuiMedia`) и `VeroScriptGuiMediaModule` (`VeroScript::GuiMediaModule`). Устанавливает библиотеки, заголовки, скрипты, метаданные и файл конфигурации точной версии `VeroScriptGuiMediaConfig.cmake` в составе компонента `VeroScriptGuiMedia`. Тесты находятся в [`Resources/Tests/GuiMediaTests.cpp`](../../../Tests/GuiMediaTests.cpp) (`VeroScriptGuiMediaTests`) и опционально проверяют работу с GStreamer, когда также включён `VeroScript::MediaGStreamer`.

Общие границы провайдеров, требования к пересборке, проверке и работе с юридическими ресурсами поддерживаются в разделе [Поддержка мультимедиа](../../../../../../../Resources/Docs/Developer/ru-RU/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Руководство пользователя](../../User/ru-RU/index.md)
- [Стандарты](../../../../../../../Resources/Docs/Standards/ru-RU/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/ru-RU/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
