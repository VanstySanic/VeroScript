# Поддержка VeroScriptWebViewBackend

## Владение исходным кодом и границы

Этот модуль бэкенда отвечает за платформенные реализации WebView: `Private/VeroScriptWebViewWin32.cpp` (WebView2), `Private/VeroScriptWebViewMacOS.mm` (WKWebView, Objective-C++17 с ARC) и `Private/VeroScriptWebViewLinux.cpp` (WebKitGTK). Его публичный интерфейс объявлен в [`Public/VeroScriptWebViewBackend.h`](../../../../Public/VeroScriptWebViewBackend.h), при этом все платформенные заголовки остаются приватными.

## Сборка, цели и проверка

Управляется параметром `VEROSCRIPT_BUILD_WEBVIEW_BACKEND=OFF`, собирая статическую библиотеку `VeroScriptWebViewBackend` (`VeroScript::WebViewBackend`, линкуется с `VeroScript::WebView`). В Windows ищет `VEROSCRIPT_WEBVIEW2_ROOT` (выбирая `WebView2LoaderStatic.lib` для `x64`/`arm64`/`x86`), а в Linux использует `pkg-config` (`webkit2gtk-4.1`, `gtk+-3.0`), предоставляя корректные диагностические заглушки при отсутствии SDK. Устанавливается в составе компонента `VeroScriptWebViewBackend` вместе с `NOTICE.WebView2.txt` и `NOTICE.WebKitGTK.txt`. Тесты находятся в [`Resources/Tests/WebViewBackendTests.cpp`](../../../Tests/WebViewBackendTests.cpp) (`VeroScriptWebViewBackendTests`).

Общие границы провайдеров, требования к пересборке, проверке и работе с юридическими ресурсами поддерживаются в разделе [Поддержка мультимедиа](../../../../../../../../Resources/Docs/Developer/ru-RU/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Руководство пользователя](../../User/ru-RU/index.md)
- [Стандарты](../../../../../../../../Resources/Docs/Standards/ru-RU/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/Developer/ru-RU/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
