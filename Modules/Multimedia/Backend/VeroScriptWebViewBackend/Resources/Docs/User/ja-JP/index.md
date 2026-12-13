# WebView Backend

## サービスの利用

`VeroScript::WebView::Backend` は、`VeroScript::WebView` 向けの OS ネイティブ WebView プロバイダーを提供します（Windows は `webview2`、macOS は `wkwebview`、Linux は `webkitgtk`）。

`ProbeNativeRuntime(BrowserExecutableFolder)` で `FNativeRuntimeInfo`（対応状況、ランタイム利用可否、プロバイダー ID、必要な親ハンドル種別、バージョン、診断メッセージ）を取得できます。`CreateNativeService(Error, BrowserExecutableFolder)` で直接生成するか、`RegisterNativeProvider()` で `WebView::GetGlobalProviderRegistry()` へ登録して利用します。

## SDK と統合

```cmake
find_package(VeroScriptWebViewBackend 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::WebViewBackend)
```

パッケージ名: `vs-webview-backend`。`-DVEROSCRIPT_BUILD_WEBVIEW_BACKEND=ON`（既定 `OFF`）で有効化します。Windows では展開済み `Microsoft.Web.WebView2` NuGet パッケージを指す `-DVEROSCRIPT_WEBVIEW2_ROOT=<path>` を指定し、macOS ではシステム `Cocoa` / `WebKit` フレームワークをリンクし、Linux では `pkg-config` で `webkit2gtk-4.1` と `gtk+-3.0` を検出します。Windows または Linux で SDK が見つからない場合は診断フォールバックとしてビルドされます。

- [WebView](../../../../../../VeroScriptWebView/Resources/Docs/User/ja-JP/index.md) · [GUI WebView](../../../../../../VeroScriptGuiWebView/Resources/Docs/User/ja-JP/index.md)
- [CEF](../../../../../../VeroScriptCEF/Resources/Docs/User/ja-JP/index.md) · [GUI](../../../../../../VeroScriptGui/Resources/Docs/User/ja-JP/index.md)

## 対応プラットフォームとライセンス

Windows は Win32 STA `HWND` と Edge WebView2 Runtime、macOS は Cocoa メインスレッドの `NSView`、Linux は `webkit2gtk-4.1` 対応の GTK3 `GtkWidget` コンテナーが必要です。VeroScript 側コードは MIT ライセンス（`LICENSE`）です。Microsoft Edge WebView2 SDK は Microsoft WebView2 SDK License Terms（[`NOTICE.WebView2.txt`](../../../../Resources/Licenses/NOTICE.WebView2.txt)）、WebKitGTK / GTK+ 3 は LGPL-2.1-or-later および BSD 系ライセンス（[`NOTICE.WebKitGTK.txt`](../../../../Resources/Licenses/NOTICE.WebKitGTK.txt)）に従います。

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/ja-JP/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
