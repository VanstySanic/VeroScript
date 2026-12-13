# Maintaining VeroScriptCEF

## Source ownership and boundaries

This module owns the off-screen CEF service (`FBrowserService`, `IBrowserSession`, `FPaintFrame`) and the subprocess entry point (`Private/VeroScriptCefHelperMain.cpp`). Its public API is declared in [`Public/VeroScriptCef.h`](../../../../Public/VeroScriptCef.h), keeping all CEF headers and `libcef_dll_wrapper` (`VeroScriptCefWrapper`, compiled with C++20 and matching host CRT) private to the module.

## Build, targets, and verification

Controlled by `VEROSCRIPT_BUILD_CEF=OFF` (auto-enabled by `VEROSCRIPT_BUILD_GUI_CEF=ON`) and `-DVEROSCRIPT_CEF_ROOT=<path>`. Installs `VeroScriptCEF`, `VeroScriptCefHelper`, optional `VeroScriptCefWrapper`, staged CEF runtime/resources, and `Resources/Licenses/NOTICE.txt` (`licenses/CEF`) under component `VeroScriptCEF`. Tests live in [`Resources/Tests/CefTests.cpp`](../../../Tests/CefTests.cpp) (`VeroScriptCefTests`) and run in both SDK and diagnostic-fallback builds.

Shared provider boundaries, rebuild requirements, verification and legal-resource handling are maintained in [Multimedia maintenance](../../../../../../../Resources/Docs/Developer/en-US/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [User guide](../../User/en-US/index.md)
- [Standards](../../../../../../../Resources/Docs/Standards/en-US/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/en-US/index.md)

[en-US](index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
