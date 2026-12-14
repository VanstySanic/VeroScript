# WebView

## Использование сервиса

`VeroScript::WebView` определяет независимый от бэкенда контракт нативного сервиса WebView (`webview` / `veroscript.webview` / `0.1.0`). Хосты выбирают провайдер через `WebView::GetGlobalProviderRegistry()` и прикрепляют сессии к нативному родительскому дескриптору (`FNativeParentHost` с `EHostHandleKind::Win32Hwnd`, `CocoaNSView` или `GtkWidget`).

`ISession` охватывает `Navigate`, `Reload`, `Stop`, `GoBack`, `GoForward`, `PostMessageToPage`, `ExecuteScript`, `SetBounds` (с `FBounds::DisplayScale`), `SetVisible`, `Focus`, `NotifyParentClosing` и `Close`. `FCapabilities` отражает платформенные ограничения (включая `bRequiresMainUiThread` и `bSupportsOverlayComposition`), а `FSessionEventGuard` обеспечивает фильтрацию устаревшей навигации и подавление обратных вызовов после закрытия.

## SDK и интеграция

```cmake
find_package(VeroScriptWebView 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::WebView)
```

Имя пакета: `vs-webview`. Включается параметром `-DVEROSCRIPT_BUILD_WEBVIEW=ON` (по умолчанию `OFF`; автоматически включается при `VEROSCRIPT_BUILD_WEBVIEW_BACKEND=ON` или `VEROSCRIPT_BUILD_GUI_WEBVIEW=ON`). Нативная статическая библиотека C++17 не имеет зависимостей от Core, GUI или платформенных браузерных SDK и может использоваться автономно.

- [WebView Backend](../../../../../Backend/VeroScriptWebViewBackend/Resources/Docs/User/ru-RU/index.md) · [GUI WebView](../../../../../VeroScriptGuiWebView/Resources/Docs/User/ru-RU/index.md)
- [CEF](../../../../../VeroScriptCEF/Resources/Docs/User/ru-RU/index.md) · [GUI](../../../../../VeroScriptGui/Resources/Docs/User/ru-RU/index.md)

## Поддержка платформ и лицензирование

Поддерживается на всех настольных платформах C++17 (Windows, macOS, Linux) как чистая библиотека контрактов и защиты событий. Конкретное встраивание нативного браузера требует зарегистрированного провайдера, такого как `VeroScriptWebViewBackend`. Распространяется под лицензией MIT (`LICENSE`); условия среды выполнения платформенного браузера определяются активным бэкендом.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/ru-RU/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
