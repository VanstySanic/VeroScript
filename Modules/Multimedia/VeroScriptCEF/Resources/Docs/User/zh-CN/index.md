# CEF

## 使用服务

`VeroScript::Cef` 提供无需原生子窗口的离屏 Chromium Embedded Framework（CEF）浏览器服务（`cef` / `veroscript.cef` / `0.1.0`）。

先通过 `FBrowserService::ProbeRuntime(Config)` 校验辅助进程可执行文件与 CEF 资源完整性，再调用 `Initialize(Config, Error)`、驱动 `DoMessageLoopWork()`（配合 `OnScheduleMessagePumpWork` 处理空闲调度），并通过 `CreateSession(Options, Error)` 创建 `IBrowserSession`。会话交付含 `DirtyRects` 与 `DeviceScaleFactor` 的自持有 BGRA8 `FPaintFrame`，支持 `Navigate`、`Reload`、`StopLoad`、`GoBack`、`GoForward`、`Resize`、`SetHidden`、`SetFocus`、`PostMessageToPage`、`ExecuteJavaScript` 以及鼠标、滚轮与键盘输入转发。

## SDK 与集成

```cmake
find_package(VeroScriptCEF 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::CEF)
```

包名：`vs-cef`。通过 `-DVEROSCRIPT_BUILD_CEF=ON`（默认 `OFF`；启用 `VEROSCRIPT_BUILD_GUI_CEF=ON` 时自动开启）并指定 `-DVEROSCRIPT_CEF_ROOT=<path>` 链接隔离的 CEF 二进制发行版。构建产物包含 `VeroScript::CEF` 与子进程可执行文件 `VeroScriptCefHelper`（构建后会自动将 CEF 运行时与 `Resources/` 拷贝至辅助进程旁）。未提供 `VEROSCRIPT_CEF_ROOT` 时会构建为诊断回退模式（`VEROSCRIPT_CEF_HAS_SDK=0`）。

- [GUI CEF](../../../../../VeroScriptGuiCEF/Resources/Docs/User/zh-CN/index.md) · [WebView](../../../../../VeroScriptWebView/Resources/Docs/User/zh-CN/index.md)
- [GUI](../../../../../VeroScriptGui/Resources/Docs/User/zh-CN/index.md)

## 平台支持与许可

支持桌面端 Windows（`Release/libcef.lib`）、macOS（`Release/Chromium Embedded Framework.framework`）与 Linux（`Release/libcef.so`）。VeroScript 封装代码采用 MIT 许可（`LICENSE`）。CEF 采用 BSD 3-Clause 许可并包含 Chromium 及第三方组件；随应用分发 CEF 运行时二进制时必须附带所选 CEF 发行版的 `LICENSE.txt` 与 Chromium 致谢/声明（详见 [`NOTICE.txt`](../../../../Resources/Licenses/NOTICE.txt)）。

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/zh-CN/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](index.md) · [zh-TW](../zh-TW/index.md)
