# Поддержка VeroScriptWebView

## Владение исходным кодом и границы

Этот модуль отвечает за независимый от бэкенда контракт WebView (`FNativeParentHost`, `FBounds`, `FCapabilities`, `FSessionEventGuard`, `ISession`, `IService` и `FProviderRegistry`). Его публичный API объявлен в [`Public/VeroScriptWebView.h`](../../../../Public/VeroScriptWebView.h) и никогда не должен линковаться с WebView2, WebKit, GTK, GUI или Core.

## Сборка, цели и проверка

Собирается как статическая библиотека `VeroScriptWebView` (`VeroScript::WebView`) при `VEROSCRIPT_BUILD_WEBVIEW=OFF` (автоматически включается при `VEROSCRIPT_BUILD_WEBVIEW_BACKEND` или `VEROSCRIPT_BUILD_GUI_WEBVIEW`). Устанавливается в составе компонента `VeroScriptWebView` с файлом конфигурации точной версии `VeroScriptWebViewConfig.cmake`. Контрактные тесты находятся в [`Resources/Tests/WebViewContractTests.cpp`](../../../Tests/WebViewContractTests.cpp) (`VeroScriptWebViewContractTests`).

Общие границы провайдеров, требования к пересборке, проверке и работе с юридическими ресурсами поддерживаются в разделе [Поддержка мультимедиа](../../../../../../../Resources/Docs/Developer/ru-RU/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Руководство пользователя](../../User/ru-RU/index.md)
- [Стандарты](../../../../../../../Resources/Docs/Standards/ru-RU/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/ru-RU/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
