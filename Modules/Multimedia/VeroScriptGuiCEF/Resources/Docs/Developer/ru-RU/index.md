# Поддержка VeroScriptGuiCEF

## Владение исходным кодом и границы

Это расширение GUI отвечает за `FCefViewWidget` ([`Public/VeroScriptGuiCef.h`](../../../../Public/VeroScriptGuiCef.h)), точку входа динамического модуля (`Private/VeroScriptGuiCefModule.cpp`, `PackageName = "vs-gui-cef"`), скриптовые объявления (`Resources/Scripts/GuiCEF/VeroScriptGuiCEF.vs`) и метаданные привязок (`Resources/Metadata/bindings.json`). Оно использует `VeroScript::CEF` строго через его публичный контракт сервиса, не подключая сырые заголовки CEF.

## Сборка, цели и проверка

Управляется параметром `VEROSCRIPT_BUILD_GUI_CEF=OFF` (требует `VEROSCRIPT_BUILD_GUI=ON`), собирая `VeroScriptGuiCEF` (`VeroScript::GuiCEF`) и `VeroScriptGuiCEFModule` (`VeroScript::GuiCEFModule`). Устанавливает библиотеки, заголовки, скрипты, метаданные и файл конфигурации точной версии `VeroScriptGuiCEFConfig.cmake` в составе компонента `VeroScriptGuiCEF`. Тесты находятся в [`Resources/Tests/GuiCefTests.cpp`](../../../Tests/GuiCefTests.cpp) (`VeroScriptGuiCefTests`) и проверяют как путь с SDK, так и режим заглушки.

Общие границы провайдеров, требования к пересборке, проверке и работе с юридическими ресурсами поддерживаются в разделе [Поддержка мультимедиа](../../../../../../../Resources/Docs/Developer/ru-RU/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Руководство пользователя](../../User/ru-RU/index.md)
- [Стандарты](../../../../../../../Resources/Docs/Standards/ru-RU/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/ru-RU/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
