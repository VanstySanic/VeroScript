# GUI WebView

## Использование сервиса

`VeroScript::Gui::WebViewExt` предоставляет `FWebViewWidget` (`WebView`) — виджет области GUI, размещающий нативное дочернее представление `VeroScript::WebView`, выровненное по границам компоновки и масштабу DPI области просмотра.

Создавайте экземпляры через `FWebViewWidget::Create(Host, Options, Error)`, поддерживайте синхронизацию геометрии через `SyncBoundsFromLayout` или `ApplyBounds`, а также управляйте навигацией и обменом сообщениями через `Navigate`, `Reload`, `Stop`, `GoBack`, `GoForward`, `PostMessageToPage`, `ExecuteScript`, `SetVisible` и `Focus`. Когда модальные диалоги перекрывают область на бэкендах без наложенной композиции, `SetModalOccluded(true)` скрывает нативное дочернее представление до снятия флага, а `ReturnFocusToBaseGui` / `FocusFallbackTarget` аккуратно возвращают фокус Tab базовым виджетам GUI. В UI-скриптах VeroScript (`VeroScriptGuiWebView.vs`) используйте `VS::Gui::WebView::WebView`.

## SDK и интеграция

```cmake
find_package(VeroScriptGuiWebView 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::GuiWebView)
```

Имя пакета: `vs-gui-webview`. Включается параметрами `-DVEROSCRIPT_BUILD_GUI=ON -DVEROSCRIPT_BUILD_GUI_WEBVIEW=ON` (по умолчанию `OFF`; автоматически включает `VeroScriptWebView`). Зависит только от `VeroScript::Gui` и `VeroScript::WebView`, оставаясь независимым по линковке от WebView2, WKWebView и WebKitGTK. Также собирает динамическое расширение GUI `VeroScriptGuiWebViewModule` (`VeroScript::GuiWebViewModule`), экспортирующее `veroscript_gui_extension_query` для `FGuiExtensionRegistry`.

- [WebView](../../../../../VeroScriptWebView/Resources/Docs/User/ru-RU/index.md) · [WebView Backend](../../../../../Backend/VeroScriptWebViewBackend/Resources/Docs/User/ru-RU/index.md)
- [GUI CEF](../../../../../VeroScriptGuiCEF/Resources/Docs/User/ru-RU/index.md) · [GUI](../../../../../VeroScriptGui/Resources/Docs/User/ru-RU/index.md)

## Поддержка платформ и лицензирование

Поддерживается на настольных Windows, macOS и Linux при включённых `VeroScriptGui` и `VeroScriptWebView`. Для нативного браузерного рендеринга требуются зарегистрированный провайдер `WebView::IService` (например, `VeroScriptWebViewBackend`) и корректный `FNativeParentHost`. Код VeroScript распространяется под лицензией MIT (`LICENSE`); уведомления о платформенном WebView применяются через `VeroScriptWebViewBackend`.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/ru-RU/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
