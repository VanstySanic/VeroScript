# Поддержка VeroScriptCEF

## Владение исходным кодом и границы

Этот модуль отвечает за внеэкранный сервис CEF (`FBrowserService`, `IBrowserSession`, `FPaintFrame`) и точку входа дочернего процесса (`Private/VeroScriptCefHelperMain.cpp`). Его публичный API объявлен в [`Public/VeroScriptCef.h`](../../../../Public/VeroScriptCef.h), при этом все заголовки CEF и `libcef_dll_wrapper` (`VeroScriptCefWrapper`, скомпилированный с C++20 и соответствующей CRT хоста) остаются приватными внутри модуля.

## Сборка, цели и проверка

Управляется параметрами `VEROSCRIPT_BUILD_CEF=OFF` (автоматически включается при `VEROSCRIPT_BUILD_GUI_CEF=ON`) и `-DVEROSCRIPT_CEF_ROOT=<path>`. Устанавливает `VeroScriptCEF`, `VeroScriptCefHelper`, опциональный `VeroScriptCefWrapper`, подготовленную среду выполнения и ресурсы CEF, а также `Resources/Licenses/NOTICE.txt` (`licenses/CEF`) в составе компонента `VeroScriptCEF`. Тесты находятся в [`Resources/Tests/CefTests.cpp`](../../../Tests/CefTests.cpp) (`VeroScriptCefTests`) и запускаются как в сборках с SDK, так и в сборках с диагностической заглушкой.

Общие границы провайдеров, требования к пересборке, проверке и работе с юридическими ресурсами поддерживаются в разделе [Поддержка мультимедиа](../../../../../../../Resources/Docs/Developer/ru-RU/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Руководство пользователя](../../User/ru-RU/index.md)
- [Стандарты](../../../../../../../Resources/Docs/Standards/ru-RU/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/ru-RU/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
