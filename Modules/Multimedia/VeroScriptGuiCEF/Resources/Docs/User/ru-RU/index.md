# GUI CEF

## Использование сервиса

`VeroScript::Gui::CefExt` предоставляет `FCefViewWidget` (`CefView`), встраивающий внеэкранный браузер `VeroScript::Cef` в дерево виджетов GUI с загрузкой BGRA8 в RGBA8 через `FExternalTextureSurface` и обрезаемым вызовом `FPaintContext::DrawTexture`.

Создавайте экземпляры через `FCefViewWidget::Create(Host, Service, Options, Error)`, привязывайте графическое устройство через `BindGraphicsDevice`, вызывайте `SyncLayoutToSession` и `Synchronize` в потоке-владельце, а также управляйте навигацией и скриптами через `Navigate`, `Reload`, `StopLoad`, `GoBack`, `GoForward`, `Resize`, `SetHidden`, `SetFocus`, `PostMessageToPage` и `ExecuteJavaScript`. Закрытие одного `FCefViewWidget` аккуратно отбрасывает запоздавшие перерисовки и обратные вызовы, не прерывая работу соседних представлений CEF. В UI-скриптах VeroScript (`VeroScriptGuiCEF.vs`) используйте `VS::Gui::Cef::CefView`.

## SDK и интеграция

```cmake
find_package(VeroScriptGuiCEF 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::GuiCEF)
```

Имя пакета: `vs-gui-cef`. Включается параметрами `-DVEROSCRIPT_BUILD_GUI=ON -DVEROSCRIPT_BUILD_GUI_CEF=ON` (по умолчанию `OFF`; автоматически включает `VeroScriptCEF`). Линкуется с `VeroScript::Gui`, `VeroScript::CEF` и `VeroScript::Graphics`, а также собирает динамическое расширение GUI `VeroScriptGuiCEFModule` (`VeroScript::GuiCEFModule`), экспортирующее `veroscript_gui_extension_query` для `FGuiExtensionRegistry`.

- [CEF](../../../../../VeroScriptCEF/Resources/Docs/User/ru-RU/index.md) · [GUI WebView](../../../../../VeroScriptGuiWebView/Resources/Docs/User/ru-RU/index.md)
- [GUI](../../../../../VeroScriptGui/Resources/Docs/User/ru-RU/index.md)

## Поддержка платформ и лицензирование

Поддерживается на настольных Windows, macOS и Linux при сборке `VeroScriptGui` и `VeroScriptCEF`. Передайте `-DVEROSCRIPT_CEF_ROOT=<path>`, чтобы включить живой рендеринг Chromium; без этого параметра базовый сервис `VeroScriptCEF` работает в режиме диагностической заглушки. Код VeroScript распространяется под лицензией MIT (`LICENSE`); уведомления о распространении CEF/Chromium применяются через `VeroScriptCEF`.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/ru-RU/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
