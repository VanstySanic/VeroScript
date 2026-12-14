# WebView

## サービスの利用

`VeroScript::WebView` はバックエンド非依存のネイティブ WebView サービス契約（`webview` / `veroscript.webview` / `0.1.0`）を定義します。ホストは `WebView::GetGlobalProviderRegistry()` からプロバイダーを選択し、ネイティブ親ハンドル（`EHostHandleKind::Win32Hwnd`、`CocoaNSView`、`GtkWidget` を持つ `FNativeParentHost`）へセッションを接続します。

`ISession` は `Navigate`、`Reload`、`Stop`、`GoBack`、`GoForward`、`PostMessageToPage`、`ExecuteScript`、`SetBounds`（`FBounds::DisplayScale` 含む）、`SetVisible`、`Focus`、`NotifyParentClosing`、`Close` を提供します。`FCapabilities` で `bRequiresMainUiThread` や `bSupportsOverlayComposition` などの機能を確認でき、`FSessionEventGuard` が古いナビゲーションの排除とクローズ後コールバック抑止を保証します。

## SDK と統合

```cmake
find_package(VeroScriptWebView 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::WebView)
```

パッケージ名: `vs-webview`。`-DVEROSCRIPT_BUILD_WEBVIEW=ON`（既定 `OFF`、`VEROSCRIPT_BUILD_WEBVIEW_BACKEND=ON` または `VEROSCRIPT_BUILD_GUI_WEBVIEW=ON` で自動有効化）で有効化します。Core・GUI・プラットフォーム WebView SDK に依存しないネイティブ C++17 静的ライブラリとして単体利用できます。

- [WebView Backend](../../../../../Backend/VeroScriptWebViewBackend/Resources/Docs/User/ja-JP/index.md) · [GUI WebView](../../../../../VeroScriptGuiWebView/Resources/Docs/User/ja-JP/index.md)
- [CEF](../../../../../VeroScriptCEF/Resources/Docs/User/ja-JP/index.md) · [GUI](../../../../../VeroScriptGui/Resources/Docs/User/ja-JP/index.md)

## 対応プラットフォームとライセンス

Windows、macOS、Linux の各 C++17 デスクトップ環境で純粋な契約・イベントガードライブラリとして動作します。実際のネイティブ WebView 埋め込みには `VeroScriptWebViewBackend` などの登録済みプロバイダーが必要です。MIT ライセンス（`LICENSE`）で提供され、各 OS ブラウザーランタイムの利用条件は選択したバックエンドに従います。

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/ja-JP/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
