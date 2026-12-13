# CEF

## Use the service

`VeroScript::Cef` provides an off-screen Chromium Embedded Framework (CEF) browser service (`cef` / `veroscript.cef` / `0.1.0`) without requiring a native child window.

Use `FBrowserService::ProbeRuntime(Config)` to verify helper executable and CEF resource availability, then call `Initialize(Config, Error)`, drive `DoMessageLoopWork()` (with `OnScheduleMessagePumpWork` for idle wakeups), and create `IBrowserSession` instances with `CreateSession(Options, Error)`. Sessions deliver owned BGRA8 `FPaintFrame` buffers with `DirtyRects` and `DeviceScaleFactor`, support `Navigate`, `Reload`, `StopLoad`, `GoBack`, `GoForward`, `Resize`, `SetHidden`, `SetFocus`, `PostMessageToPage`, `ExecuteJavaScript`, and mouse/wheel/keyboard input forwarding.

## SDK and integration

```cmake
find_package(VeroScriptCEF 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::CEF)
```

Package name: `vs-cef`. Enable with `-DVEROSCRIPT_BUILD_CEF=ON` (default `OFF`; auto-enabled when `VEROSCRIPT_BUILD_GUI_CEF=ON`) and point `-DVEROSCRIPT_CEF_ROOT=<path>` to an isolated CEF binary distribution. Builds `VeroScript::CEF` and the `VeroScriptCefHelper` subprocess executable (staging CEF runtime binaries and `Resources/` next to the helper). Without `VEROSCRIPT_CEF_ROOT`, the module builds a diagnostic fallback (`VEROSCRIPT_CEF_HAS_SDK=0`).

- [GUI CEF](../../../../../VeroScriptGuiCEF/Resources/Docs/User/en-US/index.md) · [WebView](../../../../../VeroScriptWebView/Resources/Docs/User/en-US/index.md)
- [GUI](../../../../../VeroScriptGui/Resources/Docs/User/en-US/index.md)

## Platform support and licensing

Supports desktop Windows (`Release/libcef.lib`), macOS (`Release/Chromium Embedded Framework.framework`), and Linux (`Release/libcef.so`). VeroScript code is MIT-licensed (`LICENSE`). CEF is licensed under the BSD 3-Clause License and bundles Chromium and third-party components; applications distributing CEF runtime binaries must include the CEF `LICENSE.txt` and Chromium credits/notices from their chosen CEF distribution (see [`NOTICE.txt`](../../../../Resources/Licenses/NOTICE.txt)).

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/en-US/index.md)

[en-US](index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
