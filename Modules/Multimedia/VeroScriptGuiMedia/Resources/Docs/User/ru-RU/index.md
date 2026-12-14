# GUI Media

## Использование сервиса

`VeroScript::Gui::MediaExt` предоставляет `FMediaPlayerWidget` (`MediaPlayer`) — медиаплеер GUI, объединяющий видеоповерхность (`FExternalTextureSurface` + `FPaintContext::DrawTexture` с пробуждением через `RequestFrame()`), кнопку воспроизведения/паузы, полосу перемотки/прогресса, отображение времени и диагностику отсутствующего провайдера.

Создавайте экземпляры через `FMediaPlayerWidget::Create(Host, Options, Error)`, привязывайте графическое устройство через `BindGraphicsDevice`, вызывайте `Synchronize` в потоке-владельце и управляйте воспроизведением через `Load`, `Play`, `Pause`, `TogglePlayPause`, `Seek`, `SeekNormalized` и `SetAspectRatioMode` (`Contain`, `Cover`, `Stretch`). Экземпляры `Media::ISession`, принадлежащие приложению и подключённые через `AttachExternalSession`, продолжают воспроизведение при отвязке или размонтировании виджета. В UI-скриптах VeroScript (`VeroScriptGuiMedia.vs`) импортируйте `VS::Gui::Media::MediaPlayer` и `VS::Gui::Media::AspectRatioMode`.

## SDK и интеграция

```cmake
find_package(VeroScriptGuiMedia 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::GuiMedia)
```

Имя пакета: `vs-gui-media`. Включается параметрами `-DVEROSCRIPT_BUILD_GUI=ON -DVEROSCRIPT_BUILD_GUI_MEDIA=ON` (по умолчанию `OFF`). Линкуется с `VeroScript::Gui`, `VeroScript::Media` и `VeroScript::Graphics`, оставаясь независимым по линковке от конкретных провайдеров, таких как `VeroScriptMediaGStreamer`. Также собирает динамическое расширение GUI `VeroScriptGuiMediaModule` (`VeroScript::GuiMediaModule`), экспортирующее `veroscript_gui_extension_query` для `FGuiExtensionRegistry`.

- [Media](../../../../../VeroScriptMedia/Resources/Docs/User/ru-RU/index.md) · [Media GStreamer](../../../../../Backend/VeroScriptMediaGStreamer/Resources/Docs/User/ru-RU/index.md)
- [GUI](../../../../../VeroScriptGui/Resources/Docs/User/ru-RU/index.md)

## Поддержка платформ и лицензирование

Поддерживается на настольных платформах, где включены `VeroScriptGui` и `VeroScriptMedia` (Windows, macOS, Linux). Для воспроизведения требуется зарегистрированный провайдер `Media::IService` (например, `VeroScriptMediaGStreamer`) либо внедрённый сервис/сессия; в противном случае виджет отображает диагностическую заглушку. Распространяется под лицензией MIT (`LICENSE`).

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/ru-RU/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
