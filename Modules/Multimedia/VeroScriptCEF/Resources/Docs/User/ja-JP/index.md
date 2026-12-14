# CEF

## サービスの利用

`VeroScript::Cef` は、ネイティブ子ウィンドウを必要としないオフスクリーン Chromium Embedded Framework（CEF）ブラウザーサービス（`cef` / `veroscript.cef` / `0.1.0`）を提供します。

`FBrowserService::ProbeRuntime(Config)` でヘルパー実行ファイルと CEF リソースを確認し、`Initialize(Config, Error)` 後に `DoMessageLoopWork()`（アイドル起床用の `OnScheduleMessagePumpWork` 併用）を駆動して `CreateSession(Options, Error)` で `IBrowserSession` を作成します。セッションは `DirtyRects` と `DeviceScaleFactor` を持つ所有型 BGRA8 `FPaintFrame` を配信し、`Navigate`、`Resize`、`SetHidden`、`SetFocus`、`PostMessageToPage`、`ExecuteJavaScript`、およびマウス・ホイール・キーボード入力転送に対応します。

## SDK と統合

```cmake
find_package(VeroScriptCEF 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::CEF)
```

パッケージ名: `vs-cef`。`-DVEROSCRIPT_BUILD_CEF=ON`（既定 `OFF`、`VEROSCRIPT_BUILD_GUI_CEF=ON` で自動有効化）と `-DVEROSCRIPT_CEF_ROOT=<path>` を指定して分離された CEF バイナリ配布物へリンクします。`VeroScript::CEF` とサブプロセス実行ファイル `VeroScriptCefHelper` をビルドし、CEF ランタイムと `Resources/` を隣接配置します。`VEROSCRIPT_CEF_ROOT` 未指定時は診断フォールバック（`VEROSCRIPT_CEF_HAS_SDK=0`）としてビルドされます。

- [GUI CEF](../../../../../VeroScriptGuiCEF/Resources/Docs/User/ja-JP/index.md) · [WebView](../../../../../VeroScriptWebView/Resources/Docs/User/ja-JP/index.md)
- [GUI](../../../../../VeroScriptGui/Resources/Docs/User/ja-JP/index.md)

## 対応プラットフォームとライセンス

デスクトップ Windows（`Release/libcef.lib`）、macOS（`Release/Chromium Embedded Framework.framework`）、Linux（`Release/libcef.so`）に対応します。VeroScript 側コードは MIT ライセンス（`LICENSE`）です。CEF は BSD 3-Clause ライセンスであり Chromium およびサードパーティコンポーネントを含むため、CEF ランタイムを配布する場合は CEF の `LICENSE.txt` と Chromium のクレジット/通知を同梱してください（[`NOTICE.txt`](../../../../Resources/Licenses/NOTICE.txt) 参照）。

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/ja-JP/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
