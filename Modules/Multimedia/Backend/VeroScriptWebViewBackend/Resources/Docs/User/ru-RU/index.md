# WebView Backend

## Использование сервиса

`VeroScript::WebView::Backend` предоставляет нативный платформенный провайдер WebView для `VeroScript::WebView`: `webview2` (Edge WebView2) в Windows, `wkwebview` (`WKWebView`) в macOS и `webkitgtk` (`WebKitGTK`) в Linux.

Вызовите `ProbeNativeRuntime(BrowserExecutableFolder)` для проверки `FNativeRuntimeInfo` (поддерживаемая платформа, доступность среды выполнения, идентификатор провайдера, требуемый тип дескриптора хоста, версия среды выполнения и диагностика). Используйте `CreateNativeService(Error, BrowserExecutableFolder)` для прямого создания экземпляра нативного сервиса или `RegisterNativeProvider()` для его регистрации в `WebView::GetGlobalProviderRegistry()`.

## SDK и интеграция

```cmake
find_package(VeroScriptWebViewBackend 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::WebViewBackend)
```

Имя пакета: `vs-webview-backend`. Включается параметром `-DVEROSCRIPT_BUILD_WEBVIEW_BACKEND=ON` (по умолчанию `OFF`). В Windows передайте `-DVEROSCRIPT_WEBVIEW2_ROOT=<path>`, указывающий на распакованный пакет NuGet `Microsoft.Web.WebView2` (`WebView2.h` и `WebView2LoaderStatic.lib`); в macOS линкуются системные фреймворки `Cocoa` и `WebKit`; в Linux выполняется поиск `webkit2gtk-4.1` и `gtk+-3.0` через `pkg-config`. При отсутствии платформенного SDK в Windows или Linux модуль собирает диагностическую заглушку (`VEROSCRIPT_WEBVIEW2_HAS_SDK=0` / `VEROSCRIPT_WEBKITGTK_HAS_SDK=0`).

- [WebView](../../../../../../VeroScriptWebView/Resources/Docs/User/ru-RU/index.md) · [GUI WebView](../../../../../../VeroScriptGuiWebView/Resources/Docs/User/ru-RU/index.md)
- [CEF](../../../../../../VeroScriptCEF/Resources/Docs/User/ru-RU/index.md) · [GUI](../../../../../../VeroScriptGui/Resources/Docs/User/ru-RU/index.md)

## Поддержка платформ и лицензирование

В Windows требуются родительский хост Win32 STA `HWND` и среда выполнения Microsoft Edge WebView2 Runtime; в macOS требуется `NSView` в главном потоке Cocoa; в Linux требуется контейнер GTK3 `GtkWidget` с `webkit2gtk-4.1`. Код VeroScript распространяется под лицензией MIT (`LICENSE`). Microsoft Edge WebView2 SDK регулируется условиями лицензии Microsoft WebView2 SDK License Terms ([`NOTICE.WebView2.txt`](../../../../Resources/Licenses/NOTICE.WebView2.txt)), а WebKitGTK / GTK+ 3 распространяются под лицензиями LGPL-2.1-or-later и лицензиями типа BSD ([`NOTICE.WebKitGTK.txt`](../../../../Resources/Licenses/NOTICE.WebKitGTK.txt)).

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/ru-RU/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
