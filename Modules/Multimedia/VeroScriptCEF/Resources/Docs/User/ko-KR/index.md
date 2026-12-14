# CEF

## 서비스 사용

`VeroScript::Cef`는 네이티브 자식 창 없이 동작하는 오프스크린 Chromium Embedded Framework(CEF) 브라우저 서비스(`cef` / `veroscript.cef` / `0.1.0`)를 제공합니다.

`FBrowserService::ProbeRuntime(Config)`로 헬퍼 실행 파일과 CEF 리소스를 확인한 뒤 `Initialize(Config, Error)`를 호출하고, `DoMessageLoopWork()`(유휴 깨우기용 `OnScheduleMessagePumpWork` 포함)를 구동하면서 `CreateSession(Options, Error)`으로 `IBrowserSession`을 생성합니다. 세션은 `DirtyRects`와 `DeviceScaleFactor`가 포함된 소유형 BGRA8 `FPaintFrame`을 전달하며, `Navigate`, `Resize`, `SetHidden`, `SetFocus`, `PostMessageToPage`, `ExecuteJavaScript`, 마우스/휠/키보드 입력 전달을 지원합니다.

## SDK 및 통합

```cmake
find_package(VeroScriptCEF 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::CEF)
```

패키지 이름: `vs-cef`. `-DVEROSCRIPT_BUILD_CEF=ON`(기본값 `OFF`, `VEROSCRIPT_BUILD_GUI_CEF=ON` 시 자동 활성화)과 `-DVEROSCRIPT_CEF_ROOT=<path>`를 지정해 격리된 CEF 바이너리 배포판에 링크합니다. `VeroScript::CEF`와 서브프로세스 실행 파일 `VeroScriptCefHelper`를 빌드하며 CEF 런타임과 `Resources/`를 함께 배치합니다. `VEROSCRIPT_CEF_ROOT`가 없으면 진단 폴백(`VEROSCRIPT_CEF_HAS_SDK=0`)으로 빌드됩니다.

- [GUI CEF](../../../../../VeroScriptGuiCEF/Resources/Docs/User/ko-KR/index.md) · [WebView](../../../../../VeroScriptWebView/Resources/Docs/User/ko-KR/index.md)
- [GUI](../../../../../VeroScriptGui/Resources/Docs/User/ko-KR/index.md)

## 플랫폼 지원 및 라이선스

데스크톱 Windows(`Release/libcef.lib`), macOS(`Release/Chromium Embedded Framework.framework`), Linux(`Release/libcef.so`)를 지원합니다. VeroScript 코드는 MIT 라이선스(`LICENSE`)입니다. CEF는 BSD 3-Clause 라이선스이며 Chromium 및 서드파티 컴포넌트를 포함하므로, CEF 런타임 바이너리를 배포할 때는 해당 CEF 배포판의 `LICENSE.txt`와 Chromium 크레딧/고지를 포함해야 합니다([`NOTICE.txt`](../../../../Resources/Licenses/NOTICE.txt) 참고).

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/ko-KR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
