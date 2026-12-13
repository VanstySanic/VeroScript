# CEF

## Использование сервиса

`VeroScript::Cef` предоставляет внеэкранный браузерный сервис Chromium Embedded Framework (CEF) (`cef` / `veroscript.cef` / `0.1.0`) без необходимости в нативном дочернем окне.

Используйте `FBrowserService::ProbeRuntime(Config)` для проверки доступности вспомогательного исполняемого файла и ресурсов CEF, затем вызовите `Initialize(Config, Error)`, управляйте циклом через `DoMessageLoopWork()` (с `OnScheduleMessagePumpWork` для пробуждений в простое) и создавайте экземпляры `IBrowserSession` с помощью `CreateSession(Options, Error)`. Сессии передают собственные буферы BGRA8 `FPaintFrame` с `DirtyRects` и `DeviceScaleFactor`, поддерживают `Navigate`, `Reload`, `StopLoad`, `GoBack`, `GoForward`, `Resize`, `SetHidden`, `SetFocus`, `PostMessageToPage`, `ExecuteJavaScript`, а также пересылку ввода мыши, колеса прокрутки и клавиатуры.

## SDK и интеграция

```cmake
find_package(VeroScriptCEF 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::CEF)
```

Имя пакета: `vs-cef`. Включается параметром `-DVEROSCRIPT_BUILD_CEF=ON` (по умолчанию `OFF`; автоматически включается при `VEROSCRIPT_BUILD_GUI_CEF=ON`) и указанием `-DVEROSCRIPT_CEF_ROOT=<path>` на изолированный бинарный дистрибутив CEF. Собирает `VeroScript::CEF` и исполняемый файл дочернего процесса `VeroScriptCefHelper` (размещая бинарные файлы среды выполнения CEF и `Resources/` рядом со вспомогательным файлом). Без `VEROSCRIPT_CEF_ROOT` модуль собирает диагностическую заглушку (`VEROSCRIPT_CEF_HAS_SDK=0`).

- [GUI CEF](../../../../../VeroScriptGuiCEF/Resources/Docs/User/ru-RU/index.md) · [WebView](../../../../../VeroScriptWebView/Resources/Docs/User/ru-RU/index.md)
- [GUI](../../../../../VeroScriptGui/Resources/Docs/User/ru-RU/index.md)

## Поддержка платформ и лицензирование

Поддерживаются настольные Windows (`Release/libcef.lib`), macOS (`Release/Chromium Embedded Framework.framework`) и Linux (`Release/libcef.so`). Код VeroScript распространяется под лицензией MIT (`LICENSE`). CEF распространяется под лицензией BSD 3-Clause License и включает Chromium и сторонние компоненты; приложения, распространяющие бинарные файлы среды выполнения CEF, должны включать `LICENSE.txt` от CEF и уведомления/списки авторов Chromium из выбранного дистрибутива CEF (см. [`NOTICE.txt`](../../../../Resources/Licenses/NOTICE.txt)).

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/ru-RU/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
