# VeroScriptGuiWebView 유지보수

## 소스 소유권 및 모듈 경계

이 GUI 확장은 `FWebViewWidget`([`Public/VeroScriptGuiWebView.h`](../../../../Public/VeroScriptGuiWebView.h)), 동적 모듈(`Private/VeroScriptGuiWebViewModule.cpp`, `PackageName = "vs-gui-webview"`), 스크립트 선언(`Resources/Scripts/GuiWebView/VeroScriptGuiWebView.vs`), 바인딩 메타데이터(`Resources/Metadata/bindings.json`)를 소유합니다. `VeroScriptWebViewBackend` 및 플랫폼 WebView SDK와 링크 독립적이어야 합니다.

## 빌드, 대상 및 검증

`VEROSCRIPT_BUILD_GUI_WEBVIEW=OFF`(`VEROSCRIPT_BUILD_GUI=ON` 필수)로 제어되며 `VeroScriptGuiWebView`(`VeroScript::GuiWebView`)와 `VeroScriptGuiWebViewModule`(`VeroScript::GuiWebViewModule`)을 빌드합니다. `VeroScriptGuiWebView` 컴포넌트로 설치되며 테스트는 [`Resources/Tests/GuiWebViewTests.cpp`](../../../Tests/GuiWebViewTests.cpp)(`VeroScriptGuiWebViewTests`)와 [`Resources/Tests/GuiExtensionsCombinedTests.cpp`](../../../Tests/GuiExtensionsCombinedTests.cpp)(`VeroScriptGuiExtensionsCombinedTests`)에 있습니다.

공통 공급자 경계, 재빌드 요구 사항, 검증 및 법적 리소스 처리는 [멀티미디어 유지보수](../../../../../../../Resources/Docs/Developer/ko-KR/multimedia.md)에서 관리합니다.

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [사용자 안내](../../User/ko-KR/index.md)
- [표준](../../../../../../../Resources/Docs/Standards/ko-KR/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/ko-KR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
