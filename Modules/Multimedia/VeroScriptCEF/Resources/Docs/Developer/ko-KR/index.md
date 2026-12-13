# VeroScriptCEF 유지보수

## 소스 소유권 및 모듈 경계

이 모듈은 오프스크린 CEF 서비스(`FBrowserService`, `IBrowserSession`, `FPaintFrame`)와 서브프로세스 진입점(`Private/VeroScriptCefHelperMain.cpp`)을 소유합니다. 공개 인터페이스는 [`Public/VeroScriptCef.h`](../../../../Public/VeroScriptCef.h)에 선언되며 모든 CEF 헤더와 `VeroScriptCefWrapper`(C++20, 호스트 동일 CRT)는 내부에 격리됩니다.

## 빌드, 대상 및 검증

`VEROSCRIPT_BUILD_CEF=OFF`(`VEROSCRIPT_BUILD_GUI_CEF=ON` 시 자동 활성화) 및 `-DVEROSCRIPT_CEF_ROOT=<path>`로 제어됩니다. `VeroScriptCEF` 컴포넌트로 `VeroScriptCEF`, `VeroScriptCefHelper`, `VeroScriptCefWrapper`, CEF 런타임/리소스, `Resources/Licenses/NOTICE.txt`(`licenses/CEF`)를 설치합니다. 테스트는 [`Resources/Tests/CefTests.cpp`](../../../Tests/CefTests.cpp)(`VeroScriptCefTests`)에 있습니다.

공통 공급자 경계, 재빌드 요구 사항, 검증 및 법적 리소스 처리는 [멀티미디어 유지보수](../../../../../../../Resources/Docs/Developer/ko-KR/multimedia.md)에서 관리합니다.

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [사용자 안내](../../User/ko-KR/index.md)
- [표준](../../../../../../../Resources/Docs/Standards/ko-KR/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/ko-KR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
