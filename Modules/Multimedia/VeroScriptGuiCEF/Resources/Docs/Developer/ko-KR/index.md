# VeroScriptGuiCEF 유지보수

## 소스 소유권 및 모듈 경계

이 GUI 확장은 `FCefViewWidget`([`Public/VeroScriptGuiCef.h`](../../../../Public/VeroScriptGuiCef.h)), 동적 모듈(`Private/VeroScriptGuiCefModule.cpp`, `PackageName = "vs-gui-cef"`), 스크립트 선언(`Resources/Scripts/GuiCEF/VeroScriptGuiCEF.vs`), 바인딩 메타데이터(`Resources/Metadata/bindings.json`)를 소유합니다. 원시 CEF 헤더를 포함하지 않고 `VeroScript::CEF` 공개 계약만 사용합니다.

## 빌드, 대상 및 검증

`VEROSCRIPT_BUILD_GUI_CEF=OFF`(`VEROSCRIPT_BUILD_GUI=ON` 필수)로 제어되며 `VeroScriptGuiCEF`(`VeroScript::GuiCEF`)와 `VeroScriptGuiCEFModule`(`VeroScript::GuiCEFModule`)을 빌드합니다. `VeroScriptGuiCEF` 컴포넌트로 설치되며 테스트는 [`Resources/Tests/GuiCefTests.cpp`](../../../Tests/GuiCefTests.cpp)(`VeroScriptGuiCefTests`)에 있습니다.

공통 공급자 경계, 재빌드 요구 사항, 검증 및 법적 리소스 처리는 [멀티미디어 유지보수](../../../../../../../Resources/Docs/Developer/ko-KR/multimedia.md)에서 관리합니다.

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [사용자 안내](../../User/ko-KR/index.md)
- [표준](../../../../../../../Resources/Docs/Standards/ko-KR/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/ko-KR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
