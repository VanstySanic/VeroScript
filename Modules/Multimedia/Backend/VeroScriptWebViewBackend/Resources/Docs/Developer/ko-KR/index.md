# VeroScriptWebViewBackend 유지보수

## 소스 소유권 및 모듈 경계

이 백엔드 모듈은 `Private/VeroScriptWebViewWin32.cpp`(WebView2), `Private/VeroScriptWebViewMacOS.mm`(WKWebView, Objective-C++17 ARC), `Private/VeroScriptWebViewLinux.cpp`(WebKitGTK)를 소유합니다. 공개 인터페이스는 [`Public/VeroScriptWebViewBackend.h`](../../../../Public/VeroScriptWebViewBackend.h)에 선언되며 모든 플랫폼 헤더는 내부로 격리됩니다.

## 빌드, 대상 및 검증

`VEROSCRIPT_BUILD_WEBVIEW_BACKEND=OFF` 옵션으로 제어되는 정적 라이브러리 `VeroScriptWebViewBackend`(`VeroScript::WebViewBackend`)를 빌드합니다. Windows에서는 `VEROSCRIPT_WEBVIEW2_ROOT`, Linux에서는 `pkg-config`(`webkit2gtk-4.1`, `gtk+-3.0`)를 탐색하며 미설치 시 진단 폴백을 제공합니다. `VeroScriptWebViewBackend` 컴포넌트로 `NOTICE.WebView2.txt`, `NOTICE.WebKitGTK.txt`와 함께 설치되며 테스트는 [`Resources/Tests/WebViewBackendTests.cpp`](../../../Tests/WebViewBackendTests.cpp)(`VeroScriptWebViewBackendTests`)에 있습니다.

공통 공급자 경계, 재빌드 요구 사항, 검증 및 법적 리소스 처리는 [멀티미디어 유지보수](../../../../../../../../Resources/Docs/Developer/ko-KR/multimedia.md)에서 관리합니다.

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [사용자 안내](../../User/ko-KR/index.md)
- [표준](../../../../../../../../Resources/Docs/Standards/ko-KR/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/Developer/ko-KR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
