# 维护 VeroScriptCEF

## 源码归属与模块边界

本模块维护离屏 CEF 服务（`FBrowserService`、`IBrowserSession`、`FPaintFrame`）及子进程入口（`Private/VeroScriptCefHelperMain.cpp`）。公开接口声明于 [`Public/VeroScriptCef.h`](../../../../Public/VeroScriptCef.h)，所有 CEF 头文件与 `VeroScriptCefWrapper`（以 C++20 及与宿主一致的 CRT 编译）均保持私有。

## 构建、目标与验证

由 `VEROSCRIPT_BUILD_CEF=OFF`（`VEROSCRIPT_BUILD_GUI_CEF=ON` 时自动启用）与 `-DVEROSCRIPT_CEF_ROOT=<path>` 控制。安装组件 `VeroScriptCEF` 包含 `VeroScriptCEF`、`VeroScriptCefHelper`、可选的 `VeroScriptCefWrapper`、CEF 运行时/资源与 `Resources/Licenses/NOTICE.txt`（至 `licenses/CEF`）。测试位于 [`Resources/Tests/CefTests.cpp`](../../../Tests/CefTests.cpp)（`VeroScriptCefTests`），同时覆盖 SDK 与诊断回退构建。

共享的提供方边界、重编要求、验证流程和法务资源处理均在 [多媒体维护指南](../../../../../../../Resources/Docs/Developer/zh-CN/multimedia.md) 中维护。

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [用户文档](../../User/zh-CN/index.md)
- [开发规范](../../../../../../../Resources/Docs/Standards/zh-CN/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/zh-CN/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](index.md) · [zh-TW](../zh-TW/index.md)
