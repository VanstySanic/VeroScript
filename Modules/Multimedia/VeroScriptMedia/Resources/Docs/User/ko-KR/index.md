# Media

## 서비스 사용

`VeroScript::Media`는 백엔드 독립적인 미디어 재생 서비스 계약(`media` / `veroscript.media` / `0.1.0`)을 정의합니다. 애플리케이션은 `Media::GetGlobalProviderRegistry()`에서 공급자(예: `gstreamer`)를 선택하고 `FSessionOptions`로 `ISession` 인스턴스를 생성합니다.

세션은 `Load`, `Play`, `Pause`, `Seek`, `SetVolume`, `SetMuted`, `Close`를 관리하며 `MaxFrameWidth` / `MaxFrameHeight`(16,384)와 `MaxFrameBytes`(128 MiB) 이내의 소유형 스트레이트 알파 RGBA8 `FVideoFrame`을 전달합니다. 각 프레임은 `MediaPositionNanoseconds`와 `PresentationTimestampNanoseconds`를 분리하고, `FSessionDeliveryGuard`가 유한 큐(`MaxQueuedFrames` 1..32)와 `SegmentGeneration` 격리를 강제합니다. 호스트는 선택적으로 `IAudioOutputSink`(`bUseHostAudioSink = true`)과 `FAudioClockReading`을 연결해 외부 PCM 오디오 출력 및 A/V 클록 동기화를 수행할 수 있습니다.

## SDK 및 통합

```cmake
find_package(VeroScriptMedia 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Media)
```

패키지 이름: `vs-media`. 루트 빌드에서 `-DVEROSCRIPT_BUILD_MEDIA=ON`으로 활성화합니다(기본값 `OFF`, `VEROSCRIPT_BUILD_MEDIA_GSTREAMER=ON` 또는 `VEROSCRIPT_BUILD_GUI_MEDIA=ON` 시 자동 활성화). 네이티브 C++17 정적 SDK는 Core나 외부 미디어 백엔드 의존성 없이 독립적으로 사용할 수 있습니다.

- [Media GStreamer](../../../../../Backend/VeroScriptMediaGStreamer/Resources/Docs/User/ko-KR/index.md) · [GUI Media](../../../../../VeroScriptGuiMedia/Resources/Docs/User/ko-KR/index.md)
- [Audio](../../../../../VeroScriptAudio/Resources/Docs/User/ko-KR/index.md) · [GUI](../../../../../VeroScriptGui/Resources/Docs/User/ko-KR/index.md)

## 플랫폼 지원 및 라이선스

모든 데스크톱 C++17 플랫폼(Windows, macOS, Linux)에서 순수 계약 및 전달 가드 라이브러리로 지원됩니다. 실제 코덱 및 컨테이너 디코딩에는 `VeroScriptMediaGStreamer` 같은 등록된 공급자가 필요합니다. MIT 라이선스(`LICENSE`)로 배포되며 서드파티 코덱 및 파이프라인 라이선스 의무는 선택한 공급자를 따릅니다.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/ko-KR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
