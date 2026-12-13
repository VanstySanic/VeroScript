# GUI CEF

## 서비스 사용

`VeroScript::Gui::CefExt`는 오프스크린 `VeroScript::Cef` 브라우저를 GUI 위젯 트리에 통합하는 `FCefViewWidget`(`CefView`)을 제공하며, `FExternalTextureSurface`와 클리핑된 `FPaintContext::DrawTexture`로 BGRA8 프레임을 렌더링합니다.

`FCefViewWidget::Create(Host, Service, Options, Error)`로 생성하고 `BindGraphicsDevice`로 그래픽 장치를 바인딩한 뒤 소유 스레드에서 `SyncLayoutToSession` 및 `Synchronize`를 호출합니다. `Navigate`, `Reload`, `StopLoad`, `GoBack`, `GoForward`, `Resize`, `SetHidden`, `SetFocus`, `PostMessageToPage`, `ExecuteJavaScript`를 지원합니다. 한 인스턴스를 닫아도 지연 프레임과 콜백이 안전하게 폐기되어 다른 CEF 뷰에 영향을 주지 않습니다. 스크립트(`VeroScriptGuiCEF.vs`)에서는 `VS::Gui::Cef::CefView`를 사용합니다.

## SDK 및 통합

```cmake
find_package(VeroScriptGuiCEF 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::GuiCEF)
```

패키지 이름: `vs-gui-cef`. `-DVEROSCRIPT_BUILD_GUI=ON -DVEROSCRIPT_BUILD_GUI_CEF=ON`(기본값 `OFF`, `VeroScriptCEF` 자동 활성화)으로 빌드합니다. `VeroScript::Gui`, `VeroScript::CEF`, `VeroScript::Graphics`에 의존하며 `FGuiExtensionRegistry`용 동적 확장 `VeroScriptGuiCEFModule`(`VeroScript::GuiCEFModule`)도 함께 생성합니다.

- [CEF](../../../../../VeroScriptCEF/Resources/Docs/User/ko-KR/index.md) · [GUI WebView](../../../../../VeroScriptGuiWebView/Resources/Docs/User/ko-KR/index.md)
- [GUI](../../../../../VeroScriptGui/Resources/Docs/User/ko-KR/index.md)

## 플랫폼 지원 및 라이선스

`VeroScriptGui`와 `VeroScriptCEF`를 지원하는 데스크톱 Windows, macOS, Linux에서 동작합니다. 실제 Chromium 렌더링에는 `-DVEROSCRIPT_CEF_ROOT=<path>`가 필요하며, 미지정 시 `VeroScriptCEF` 진단 폴백으로 동작합니다. VeroScript 코드는 MIT 라이선스(`LICENSE`)이며 CEF/Chromium 재배포 고지 의무는 `VeroScriptCEF`를 따릅니다.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/ko-KR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
