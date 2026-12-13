# VeroScriptMedia 유지보수

## 소스 소유권 및 모듈 경계

이 모듈은 백엔드 독립적 미디어 재생 계약(`IService`, `ISession`, `FVideoFrame`, `IAudioOutputSink`, `FSessionDeliveryGuard`, `FProviderRegistry`)을 소유합니다. 공개 인터페이스는 [`Public/VeroScriptMedia.h`](../../../../Public/VeroScriptMedia.h)에 선언되며 공급자 및 GUI 확장과의 분리를 유지하기 위해 GStreamer, FFmpeg, GUI, Core 의존성을 포함하지 않아야 합니다.

## 빌드, 대상 및 검증

정적 라이브러리 `VeroScriptMedia`(`VeroScript::Media`)로 빌드되며 기본값은 `VEROSCRIPT_BUILD_MEDIA=OFF`입니다(`VEROSCRIPT_BUILD_MEDIA_GSTREAMER` 또는 `VEROSCRIPT_BUILD_GUI_MEDIA` 활성화 시 자동 포함). `VeroScriptMedia` 컴포넌트로 설치되며 정확 버전 `VeroScriptMediaConfig.cmake`를 제공합니다. 계약 테스트는 [`Resources/Tests/MediaContractTests.cpp`](../../../Tests/MediaContractTests.cpp)(`VeroScriptMediaContractTests`)에 있습니다.

공통 공급자 경계, 재빌드 요구 사항, 검증 및 법적 리소스 처리는 [멀티미디어 유지보수](../../../../../../../Resources/Docs/Developer/ko-KR/multimedia.md)에서 관리합니다.

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [사용자 안내](../../User/ko-KR/index.md)
- [표준](../../../../../../../Resources/Docs/Standards/ko-KR/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/ko-KR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
