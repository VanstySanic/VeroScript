# WebView

## 서비스 사용

`VeroScript::WebView`는 백엔드 독립적인 네이티브 WebView 서비스 계약(`webview` / `veroscript.webview` / `0.1.0`)을 정의합니다. 호스트는 `WebView::GetGlobalProviderRegistry()`에서 공급자를 선택하고 네이티브 부모 핸들(`EHostHandleKind::Win32Hwnd`, `CocoaNSView`, `GtkWidget`을 담은 `FNativeParentHost`)에 세션을 연결합니다.

`ISession`은 `Navigate`, `Reload`, `Stop`, `GoBack`, `GoForward`, `PostMessageToPage`, `ExecuteScript`, `SetBounds`(`FBounds::DisplayScale` 포함), `SetVisible`, `Focus`, `NotifyParentClosing`, `Close`를 제공합니다. `FCapabilities`는 `bRequiresMainUiThread`와 `bSupportsOverlayComposition` 같은 플랫폼 제약을 노출하며, `FSessionEventGuard`는 오래된 탐색 결과 차단 및 종료 후 콜백 억제를 보장합니다.

## SDK 및 통합

```cmake
find_package(VeroScriptWebView 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::WebView)
```

패키지 이름: `vs-webview`. `-DVEROSCRIPT_BUILD_WEBVIEW=ON`(기본값 `OFF`, `VEROSCRIPT_BUILD_WEBVIEW_BACKEND=ON` 또는 `VEROSCRIPT_BUILD_GUI_WEBVIEW=ON` 시 자동 활성화)으로 활성화합니다. Core, GUI, 플랫폼 WebView SDK 의존성이 없는 네이티브 C++17 정적 라이브러리입니다.

- [WebView Backend](../../../../../Backend/VeroScriptWebViewBackend/Resources/Docs/User/ko-KR/index.md) · [GUI WebView](../../../../../VeroScriptGuiWebView/Resources/Docs/User/ko-KR/index.md)
- [CEF](../../../../../VeroScriptCEF/Resources/Docs/User/ko-KR/index.md) · [GUI](../../../../../VeroScriptGui/Resources/Docs/User/ko-KR/index.md)

## 플랫폼 지원 및 라이선스

Windows, macOS, Linux 데스크톱 C++17 플랫폼에서 순수 계약 및 이벤트 가드 라이브러리로 지원됩니다. 실제 네이티브 브라우저 임베딩에는 `VeroScriptWebViewBackend` 같은 등록된 공급자가 필요합니다. MIT 라이선스(`LICENSE`)로 배포되며 플랫폼 브라우저 런타임 조건은 활성 백엔드를 따릅니다.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/ko-KR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
