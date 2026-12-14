# Media GStreamer

## 서비스 사용

`VeroScript::Media::GStreamer`는 `playbin3` 파이프라인, `videoconvert ! video/x-raw,format=RGBA ! appsink` 및 메시지 버스를 통해 `VeroScript::Media`용 `gstreamer` 공급자를 제공합니다.

`ProbeRuntime()`으로 `FRuntimeDiagnostics`(SDK 컴파일 여부, 초기화된 GStreamer 버전, 누락된 플러그인)를 점검하고, `CreateService(Options, Error)`로 직접 생성하거나 `RegisterProvider()`로 `Media::GetGlobalProviderRegistry()`에 등록할 수 있습니다. `FProviderOptions`로 `AudioSinkElementName`, `AppSinkMaxBuffers`(기본값 3), `bSyncVideoToClock`(기본값 `true`)을 조정합니다. 세션에 `IAudioOutputSink`가 제공되면 디코딩된 PCM이 호스트 오디오 싱크로 전달됩니다.

## SDK 및 통합

```cmake
find_package(VeroScriptMediaGStreamer 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::MediaGStreamer)
```

패키지 이름: `vs-media-gstreamer`. `-DVEROSCRIPT_BUILD_MEDIA_GSTREAMER=ON`(기본값 `OFF`)으로 활성화하며 격리된 GStreamer SDK를 사용할 경우 `-DVEROSCRIPT_GSTREAMER_ROOT=<path>`를 지정합니다(Linux/macOS에서는 `pkg-config` 또는 프레임워크 탐색 지원). 구성 시 SDK가 없으면 런타임 진단 폴백(`VEROSCRIPT_GSTREAMER_HAS_SDK=0`)으로 빌드되어 명확한 오류를 보고합니다.

- [Media](../../../../../../VeroScriptMedia/Resources/Docs/User/ko-KR/index.md) · [GUI Media](../../../../../../VeroScriptGuiMedia/Resources/Docs/User/ko-KR/index.md)
- [Audio](../../../../../../VeroScriptAudio/Resources/Docs/User/ko-KR/index.md) · [GUI](../../../../../../VeroScriptGui/Resources/Docs/User/ko-KR/index.md)

## 플랫폼 지원 및 라이선스

Windows(`VEROSCRIPT_GSTREAMER_ROOT` 또는 `GSTREAMER_1_0_ROOT_MSVC_*`를 통한 MSVC `x86_64` / `arm64` / `x86`), Linux(`pkg-config`), macOS(`pkg-config`, `/Library/Frameworks/GStreamer.framework`, Homebrew, `VEROSCRIPT_GSTREAMER_ROOT`)를 지원합니다. VeroScript 래퍼 코드는 MIT 라이선스(`LICENSE`)입니다. GStreamer 코어와 플러그인은 주로 LGPL-2.1-or-later(일부 플러그인 세트는 별도 오픈소스 라이선스)이므로 GStreamer 바이너리를 함께 배포할 때는 해당 배포판의 라이선스 조건을 준수해야 합니다([`NOTICE.txt`](../../../../Resources/Licenses/NOTICE.txt) 참고).

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/ko-KR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
