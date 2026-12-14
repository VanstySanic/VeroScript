# GUI CEF

## サービスの利用

`VeroScript::Gui::CefExt` は、オフスクリーン `VeroScript::Cef` ブラウザーを GUI ウィジェットツリーへ統合する `FCefViewWidget`（`CefView`）を提供し、`FExternalTextureSurface` とクリップ付き `FPaintContext::DrawTexture` で BGRA8 フレームを描画します。

`FCefViewWidget::Create(Host, Service, Options, Error)` で生成し、`BindGraphicsDevice` でデバイスを関連付け、所有スレッドで `SyncLayoutToSession` と `Synchronize` を呼び出します。`Navigate`、`Reload`、`StopLoad`、`GoBack`、`GoForward`、`Resize`、`SetHidden`、`SetFocus`、`PostMessageToPage`、`ExecuteJavaScript` を備えます。1 つのインスタンスを閉じても遅延フレームやコールバックは安全に破棄され、他の CEF ビューへ影響しません。スクリプト（`VeroScriptGuiCEF.vs`）では `VS::Gui::Cef::CefView` を使用します。

## SDK と統合

```cmake
find_package(VeroScriptGuiCEF 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::GuiCEF)
```

パッケージ名: `vs-gui-cef`。`-DVEROSCRIPT_BUILD_GUI=ON -DVEROSCRIPT_BUILD_GUI_CEF=ON`（既定 `OFF`、`VeroScriptCEF` を自動有効化）でビルドします。`VeroScript::Gui`、`VeroScript::CEF`、`VeroScript::Graphics` に依存し、`FGuiExtensionRegistry` 向けの動的拡張 `VeroScriptGuiCEFModule`（`VeroScript::GuiCEFModule`）も生成します。

- [CEF](../../../../../VeroScriptCEF/Resources/Docs/User/ja-JP/index.md) · [GUI WebView](../../../../../VeroScriptGuiWebView/Resources/Docs/User/ja-JP/index.md)
- [GUI](../../../../../VeroScriptGui/Resources/Docs/User/ja-JP/index.md)

## 対応プラットフォームとライセンス

`VeroScriptGui` と `VeroScriptCEF` が有効な Windows、macOS、Linux に対応します。実 Chromium 描画には `-DVEROSCRIPT_CEF_ROOT=<path>` が必要で、未指定時は `VeroScriptCEF` の診断フォールバックで動作します。VeroScript コードは MIT ライセンス（`LICENSE`）であり、CEF/Chromium 再配布時の通知義務は `VeroScriptCEF` に準じます。

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/ja-JP/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
