# Поддержка VeroScriptGuiWebView

## Владение исходным кодом и границы

Это расширение GUI отвечает за `FWebViewWidget` ([`Public/VeroScriptGuiWebView.h`](../../../../Public/VeroScriptGuiWebView.h)), точку входа динамического модуля (`Private/VeroScriptGuiWebViewModule.cpp`, `PackageName = "vs-gui-webview"`), скриптовые объявления (`Resources/Scripts/GuiWebView/VeroScriptGuiWebView.vs`) и метаданные привязок (`Resources/Metadata/bindings.json`). Оно должно оставаться независимым по линковке от `VeroScriptWebViewBackend` и всех платформенных SDK WebView.

## Сборка, цели и проверка

Управляется параметром `VEROSCRIPT_BUILD_GUI_WEBVIEW=OFF` (требует `VEROSCRIPT_BUILD_GUI=ON`), собирая `VeroScriptGuiWebView` (`VeroScript::GuiWebView`) и `VeroScriptGuiWebViewModule` (`VeroScript::GuiWebViewModule`). Устанавливает библиотеки, заголовки, скрипты, метаданные и файл конфигурации точной версии `VeroScriptGuiWebViewConfig.cmake` в составе компонента `VeroScriptGuiWebView`. Тесты находятся в [`Resources/Tests/GuiWebViewTests.cpp`](../../../Tests/GuiWebViewTests.cpp) (`VeroScriptGuiWebViewTests`) и [`Resources/Tests/GuiExtensionsCombinedTests.cpp`](../../../Tests/GuiExtensionsCombinedTests.cpp) (`VeroScriptGuiExtensionsCombinedTests`, когда включены все три расширения GUI).

Общие границы провайдеров, требования к пересборке, проверке и работе с юридическими ресурсами поддерживаются в разделе [Поддержка мультимедиа](../../../../../../../Resources/Docs/Developer/ru-RU/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Руководство пользователя](../../User/ru-RU/index.md)
- [Стандарты](../../../../../../../Resources/Docs/Standards/ru-RU/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/ru-RU/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
