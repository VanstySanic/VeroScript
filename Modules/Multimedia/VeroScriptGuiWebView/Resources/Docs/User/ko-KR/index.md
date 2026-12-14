# GUI WebView

## 서비스 사용

`VeroScript::Gui::WebViewExt`는 레이아웃 경계 및 뷰포트 DPI 배율에 맞춰 네이티브 `VeroScript::WebView` 자식 뷰를 배치하는 `FWebViewWidget`(`WebView`)을 제공합니다.

`FWebViewWidget::Create(Host, Options, Error)`로 생성하고 `SyncBoundsFromLayout` 또는 `ApplyBounds`로 경계를 동기화하며 `Navigate`, `Reload`, `Stop`, `GoBack`, `GoForward`, `PostMessageToPage`, `ExecuteScript`, `SetVisible`, `Focus`로 제어합니다. 오버레이 합성을 지원하지 않는 백엔드에서 모달이 겹칠 때 `SetModalOccluded(true)`가 네이티브 뷰를 숨기고, `ReturnFocusToBaseGui` / `FocusFallbackTarget`이 Tab 포커스를 기본 GUI로 깔끔하게 되돌립니다. 스크립트(`VeroScriptGuiWebView.vs`)에서는 `VS::Gui::WebView::WebView`를 사용합니다.

## SDK 및 통합

```cmake
find_package(VeroScriptGuiWebView 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::GuiWebView)
```

패키지 이름: `vs-gui-webview`. `-DVEROSCRIPT_BUILD_GUI=ON -DVEROSCRIPT_BUILD_GUI_WEBVIEW=ON`(기본값 `OFF`, `VeroScriptWebView` 자동 활성화)으로 빌드합니다. `VeroScript::Gui`와 `VeroScript::WebView`에만 의존하며 WebView2, WKWebView, WebKitGTK와는 링크 독립적입니다. `FGuiExtensionRegistry`용 동적 확장 `VeroScriptGuiWebViewModule`(`VeroScript::GuiWebViewModule`)도 함께 빌드됩니다.

- [WebView](../../../../../VeroScriptWebView/Resources/Docs/User/ko-KR/index.md) · [WebView Backend](../../../../../Backend/VeroScriptWebViewBackend/Resources/Docs/User/ko-KR/index.md)
- [GUI CEF](../../../../../VeroScriptGuiCEF/Resources/Docs/User/ko-KR/index.md) · [GUI](../../../../../VeroScriptGui/Resources/Docs/User/ko-KR/index.md)

## 플랫폼 지원 및 라이선스

`VeroScriptGui`와 `VeroScriptWebView`가 활성화된 데스크톱 Windows, macOS, Linux를 지원합니다. 네이티브 브라우저 렌더링에는 등록된 `WebView::IService` 공급자(예: `VeroScriptWebViewBackend`)와 유효한 `FNativeParentHost`가 필요합니다. VeroScript 코드는 MIT 라이선스(`LICENSE`)이며 플랫폼 WebView 고지 사항은 `VeroScriptWebViewBackend`를 따릅니다.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/ko-KR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
