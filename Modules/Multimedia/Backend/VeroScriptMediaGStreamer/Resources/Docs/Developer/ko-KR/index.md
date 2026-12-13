# VeroScriptMediaGStreamer 유지보수

## 소스 소유권 및 모듈 경계

이 백엔드 모듈은 `VeroScript::Media`의 `gstreamer` 구현을 소유합니다. 공개 인터페이스는 [`Public/VeroScriptMediaGStreamer.h`](../../../../Public/VeroScriptMediaGStreamer.h)에 선언되며 모든 GStreamer 헤더와 라이브러리는 `Private/VeroScriptMediaGStreamer.cpp` 내부로 격리됩니다. SDK 탐색은 `VEROSCRIPT_GSTREAMER_ROOT`, Windows `GSTREAMER_1_0_ROOT_MSVC_{X86_64,ARM64,X86}`, `pkg-config`, macOS 프레임워크/Homebrew 경로를 확인합니다.

## 빌드, 대상 및 검증

`VEROSCRIPT_BUILD_MEDIA_GSTREAMER=OFF` 옵션으로 제어되는 정적 라이브러리 `VeroScriptMediaGStreamer`(`VeroScript::MediaGStreamer`)로 빌드되며 SDK 포함(`VEROSCRIPT_GSTREAMER_HAS_SDK=1`)과 진단 폴백(`0`) 모드를 모두 지원합니다. `VeroScriptMediaGStreamer` 컴포넌트로 `Resources/Licenses/NOTICE.txt`(`licenses/GStreamer`)와 함께 설치됩니다. 테스트는 [`Resources/Tests/MediaGStreamerTests.cpp`](../../../Tests/MediaGStreamerTests.cpp)(`VeroScriptMediaGStreamerTests`)에 있습니다.

공통 공급자 경계, 재빌드 요구 사항, 검증 및 법적 리소스 처리는 [멀티미디어 유지보수](../../../../../../../../Resources/Docs/Developer/ko-KR/multimedia.md)에서 관리합니다.

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [사용자 안내](../../User/ko-KR/index.md)
- [표준](../../../../../../../../Resources/Docs/Standards/ko-KR/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/Developer/ko-KR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
