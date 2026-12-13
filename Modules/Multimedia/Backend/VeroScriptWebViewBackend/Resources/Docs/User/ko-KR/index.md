# WebView Backend

## 서비스 사용

`VeroScript::WebView::Backend`는 `VeroScript::WebView`용 네이티브 플랫폼 WebView 공급자를 제공합니다(Windows `webview2`, macOS `wkwebview`, Linux `webkitgtk`).

`ProbeNativeRuntime(BrowserExecutableFolder)`로 `FNativeRuntimeInfo`(지원 플랫폼 여부, 런타임 가용성, 공급자 ID, 필요한 부모 핸들 종류, 런타임 버전, 진단 메시지)를 확인할 수 있습니다. `CreateNativeService(Error, BrowserExecutableFolder)`로 직접 생성하거나 `RegisterNativeProvider()`로 `WebView::GetGlobalProviderRegistry()`에 등록합니다.

## SDK 및 통합

```cmake
find_package(VeroScriptWebViewBackend 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::WebViewBackend)
```

패키지 이름: `vs-webview-backend`. `-DVEROSCRIPT_BUILD_WEBVIEW_BACKEND=ON`(기본값 `OFF`)으로 활성화합니다. Windows에서는 압축 해제된 `Microsoft.Web.WebView2` NuGet 경로를 `-DVEROSCRIPT_WEBVIEW2_ROOT=<path>`로 지정하고, macOS에서는 시스템 `Cocoa` 및 `WebKit` 프레임워크를 링크하며, Linux에서는 `pkg-config`로 `webkit2gtk-4.1`과 `gtk+-3.0`을 탐색합니다. Windows 또는 Linux에 플랫폼 SDK가 없으면 진단 폴백 모드로 빌드됩니다.

- [WebView](../../../../../../VeroScriptWebView/Resources/Docs/User/ko-KR/index.md) · [GUI WebView](../../../../../../VeroScriptGuiWebView/Resources/Docs/User/ko-KR/index.md)
- [CEF](../../../../../../VeroScriptCEF/Resources/Docs/User/ko-KR/index.md) · [GUI](../../../../../../VeroScriptGui/Resources/Docs/User/ko-KR/index.md)

## 플랫폼 지원 및 라이선스

Windows는 Win32 STA `HWND` 부모와 Edge WebView2 런타임, macOS는 Cocoa 메인 스레드 `NSView`, Linux는 `webkit2gtk-4.1` 기반 GTK3 `GtkWidget` 컨테이너가 필요합니다. VeroScript 코드는 MIT 라이선스(`LICENSE`)입니다. Microsoft Edge WebView2 SDK는 Microsoft WebView2 SDK License Terms([`NOTICE.WebView2.txt`](../../../../Resources/Licenses/NOTICE.WebView2.txt)), WebKitGTK / GTK+ 3는 LGPL-2.1-or-later 및 BSD 계열 라이선스([`NOTICE.WebKitGTK.txt`](../../../../Resources/Licenses/NOTICE.WebKitGTK.txt))를 따릅니다.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/ko-KR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
