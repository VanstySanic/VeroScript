# GUI WebView

## サービスの利用

`VeroScript::Gui::WebViewExt` は、レイアウト境界とビューポート DPI スケールに同期してネイティブ `VeroScript::WebView` 子ビューを配置する `FWebViewWidget`（`WebView`）を提供します。

`FWebViewWidget::Create(Host, Options, Error)` で生成し、`SyncBoundsFromLayout` または `ApplyBounds` で配置を同期しつつ、`Navigate`、`Reload`、`Stop`、`GoBack`、`GoForward`、`PostMessageToPage`、`ExecuteScript`、`SetVisible`、`Focus` で制御します。オーバーレイ合成非対応バックエンドでモーダルが重なる場合は `SetModalOccluded(true)` がネイティブビューを隠蔽し、`ReturnFocusToBaseGui` / `FocusFallbackTarget` が Tab フォーカスを基本 GUI へ安全に戻します。スクリプト（`VeroScriptGuiWebView.vs`）では `VS::Gui::WebView::WebView` を利用します。

## SDK と統合

```cmake
find_package(VeroScriptGuiWebView 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::GuiWebView)
```

パッケージ名: `vs-gui-webview`。`-DVEROSCRIPT_BUILD_GUI=ON -DVEROSCRIPT_BUILD_GUI_WEBVIEW=ON`（既定 `OFF`、`VeroScriptWebView` を自動有効化）で有効化します。`VeroScript::Gui` と `VeroScript::WebView` のみに依存し、WebView2・WKWebView・WebKitGTK とはリンク非依存です。`FGuiExtensionRegistry` 向けの動的拡張 `VeroScriptGuiWebViewModule`（`VeroScript::GuiWebViewModule`）も併せてビルドされます。

- [WebView](../../../../../VeroScriptWebView/Resources/Docs/User/ja-JP/index.md) · [WebView Backend](../../../../../Backend/VeroScriptWebViewBackend/Resources/Docs/User/ja-JP/index.md)
- [GUI CEF](../../../../../VeroScriptGuiCEF/Resources/Docs/User/ja-JP/index.md) · [GUI](../../../../../VeroScriptGui/Resources/Docs/User/ja-JP/index.md)

## 対応プラットフォームとライセンス

`VeroScriptGui` と `VeroScriptWebView` が有効な Windows、macOS、Linux に対応します。ネイティブ描画には登録済みの `WebView::IService` プロバイダー（`VeroScriptWebViewBackend` 等）と有効な `FNativeParentHost` が必要です。VeroScript コードは MIT ライセンス（`LICENSE`）で、各 OS WebView の通知は `VeroScriptWebViewBackend` に準じます。

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/ja-JP/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
