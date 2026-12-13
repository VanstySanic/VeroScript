# VeroScriptWebView 유지보수

## 소스 소유권 및 모듈 경계

이 모듈은 백엔드 독립적 WebView 계약(`FNativeParentHost`, `FBounds`, `FCapabilities`, `FSessionEventGuard`, `ISession`, `IService`, `FProviderRegistry`)을 소유합니다. 공개 인터페이스는 [`Public/VeroScriptWebView.h`](../../../../Public/VeroScriptWebView.h)에 선언되며 WebView2, WebKit, GTK, GUI, Core와 링크되지 않아야 합니다.

## 빌드, 대상 및 검증

`VEROSCRIPT_BUILD_WEBVIEW=OFF`(`VEROSCRIPT_BUILD_WEBVIEW_BACKEND` 또는 `VEROSCRIPT_BUILD_GUI_WEBVIEW` 활성화 시 자동 포함) 정적 라이브러리 `VeroScriptWebView`(`VeroScript::WebView`)로 빌드됩니다. `VeroScriptWebView` 컴포넌트와 `VeroScriptWebViewConfig.cmake`를 설치하며 계약 테스트는 [`Resources/Tests/WebViewContractTests.cpp`](../../../Tests/WebViewContractTests.cpp)(`VeroScriptWebViewContractTests`)에 있습니다.

공통 공급자 경계, 재빌드 요구 사항, 검증 및 법적 리소스 처리는 [멀티미디어 유지보수](../../../../../../../Resources/Docs/Developer/ko-KR/multimedia.md)에서 관리합니다.

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [사용자 안내](../../User/ko-KR/index.md)
- [표준](../../../../../../../Resources/Docs/Standards/ko-KR/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/ko-KR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
