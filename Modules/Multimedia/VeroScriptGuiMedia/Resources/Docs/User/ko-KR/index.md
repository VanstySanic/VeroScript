# GUI Media

## 서비스 사용

`VeroScript::Gui::MediaExt`는 비디오 서피스(`FExternalTextureSurface` + `FPaintContext::DrawTexture`, `RequestFrame()` 깨우기), 재생/일시정지 버튼, 탐색 바, 시간 표시, 공급자 누락 진단 표시를 결합한 `FMediaPlayerWidget`(`MediaPlayer`)을 제공합니다.

`FMediaPlayerWidget::Create(Host, Options, Error)`로 생성하고 `BindGraphicsDevice`로 그래픽 장치를 바인딩한 뒤 소유 스레드에서 `Synchronize`를 호출합니다. `Load`, `Play`, `Pause`, `TogglePlayPause`, `Seek`, `SeekNormalized`, `SetAspectRatioMode`(`Contain`, `Cover`, `Stretch`)를 지원합니다. `AttachExternalSession`으로 연결한 앱 소유 `Media::ISession`은 위젯이 언바인드되어도 계속 재생됩니다. 스크립트(`VeroScriptGuiMedia.vs`)에서는 `VS::Gui::Media::MediaPlayer`와 `VS::Gui::Media::AspectRatioMode`를 사용합니다.

## SDK 및 통합

```cmake
find_package(VeroScriptGuiMedia 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::GuiMedia)
```

패키지 이름: `vs-gui-media`. `-DVEROSCRIPT_BUILD_GUI=ON -DVEROSCRIPT_BUILD_GUI_MEDIA=ON`(기본값 `OFF`)으로 활성화합니다. `VeroScript::Gui`, `VeroScript::Media`, `VeroScript::Graphics`에 의존하며 `VeroScriptMediaGStreamer` 같은 구체 공급자와는 링크 독립적입니다. `FGuiExtensionRegistry`용 `veroscript_gui_extension_query`를 내보내는 동적 확장 `VeroScriptGuiMediaModule`(`VeroScript::GuiMediaModule`)도 함께 빌드됩니다.

- [Media](../../../../../VeroScriptMedia/Resources/Docs/User/ko-KR/index.md) · [Media GStreamer](../../../../../Backend/VeroScriptMediaGStreamer/Resources/Docs/User/ko-KR/index.md)
- [GUI](../../../../../VeroScriptGui/Resources/Docs/User/ko-KR/index.md)

## 플랫폼 지원 및 라이선스

`VeroScriptGui`와 `VeroScriptMedia`가 활성화된 데스크톱 플랫폼(Windows, macOS, Linux)을 지원합니다. 재생에는 등록되거나 주입된 `Media::IService` 공급자가 필요하며, 없을 경우 진단 플레이스홀더를 표시합니다. MIT 라이선스(`LICENSE`)로 배포됩니다.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/ko-KR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
