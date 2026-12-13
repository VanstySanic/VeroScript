# Maintaining VeroScriptGuiWebView

## Source ownership and boundaries

This GUI extension owns `FWebViewWidget` ([`Public/VeroScriptGuiWebView.h`](../../../../Public/VeroScriptGuiWebView.h)), the dynamic module entry point (`Private/VeroScriptGuiWebViewModule.cpp`, `PackageName = "vs-gui-webview"`), script declarations (`Resources/Scripts/GuiWebView/VeroScriptGuiWebView.vs`), and binding metadata (`Resources/Metadata/bindings.json`). It must remain link-independent of `VeroScriptWebViewBackend` and all platform WebView SDKs.

## Build, targets, and verification

Controlled by `VEROSCRIPT_BUILD_GUI_WEBVIEW=OFF` (requires `VEROSCRIPT_BUILD_GUI=ON`), building `VeroScriptGuiWebView` (`VeroScript::GuiWebView`) and `VeroScriptGuiWebViewModule` (`VeroScript::GuiWebViewModule`). Installs libraries, headers, scripts, metadata, and exact-version `VeroScriptGuiWebViewConfig.cmake` under component `VeroScriptGuiWebView`. Tests live in [`Resources/Tests/GuiWebViewTests.cpp`](../../../Tests/GuiWebViewTests.cpp) (`VeroScriptGuiWebViewTests`) and [`Resources/Tests/GuiExtensionsCombinedTests.cpp`](../../../Tests/GuiExtensionsCombinedTests.cpp) (`VeroScriptGuiExtensionsCombinedTests` when all three GUI extensions are enabled).

Shared provider boundaries, rebuild requirements, verification and legal-resource handling are maintained in [Multimedia maintenance](../../../../../../../Resources/Docs/Developer/en-US/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [User guide](../../User/en-US/index.md)
- [Standards](../../../../../../../Resources/Docs/Standards/en-US/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/en-US/index.md)

[en-US](index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
