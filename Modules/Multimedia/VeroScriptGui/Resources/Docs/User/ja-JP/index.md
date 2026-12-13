# GUI

Gui はウィジェットツリー、ビルダー、属性、イベント、ML/CSS を提供します。RmlUi は個別に選択するレイアウトと描画の実装です。

- [フレームワークと RmlUi の統合](Reference/Framework.md)
- [マークアップとスタイル](Reference/Markup.md)

`vs-gui` / `vs-rmlui`. CMake: `VeroScriptGui` / `VeroScriptRmlUi`; VS: `VS::Gui`.

[VS Code](../../../../../../../Extensions/Editor/VSCode/VeroScriptGuiVSCode/Resources/Docs/User/ja-JP/index.md) · [JetBrains GUI](../../../../../../../Extensions/Editor/JetBrains/VeroScriptGuiJetBrains/Resources/Docs/User/ja-JP/index.md)

`gui-compile` は Application 対応を必要とし、標準 ZIP `.vsapp` アプリケーションコンテナーを生成します。起動記述、GUI のコンパイル済みイメージ、リソース情報、明示的に埋め込んだアセットを保持します。GUI の検査／プレビューと通常の CLI の検査／実行／inspect は同じコンテナーを読みます。スタンドアロン Runtime で GUI の `.vsapp` を実行するには、プロジェクト環境に `vs-gui` と必要な互換バックエンドパッケージをインストールし、有効にします。従来の生の GUI `.vsapp` は再コンパイルしてください。バックエンドはインストール環境のサービス選択規則に従い、ホスト、プロジェクト設定、コマンドで上書きできます。エディターは RmlUi を固定しません。 [パッケージマネージャー](../../../../../../../VeroScriptPackageManager/Resources/Docs/User/ja-JP/index.md)

[チュートリアル: コレクション、ナビゲーション、ダイアログ](../../../../../../../Resources/Docs/Tutorials/ja-JP/toolchain/24-gui-collections.md)

自動選択・明示選択・無効化の共通規則は次を参照してください： [サービスのバックエンド選択](../../../../../../../VeroScript/Resources/Docs/User/ja-JP/introduction.md#backend-selection).

## デスクトップ操作・コントロール・マルチウィンドウ・拡張性（0.6.1）

- **ファイルドロップ・非同期ファイルダイアログ・デスクトップサービス**: Platform / SDL3 / GUI で複数ファイル `DropFiles`（任意の論理座標、ウィンドウフォールバック、モーダル範囲制御、テキストドロップ分離）、プロバイダー世代・ウィンドウ・種別・`requestId` ルーティング付きの非同期ネイティブファイルダイアログ（`Context::ShowFileDialog`, `FileDialogOptions`, `FileDialogResult`）、および `Context` のデスクトップサービス連携（型付きクリップボード、ウィンドウ状態、表示スケール、システムテーマ、モーション軽減／ハイコントラスト、ファイルを開く／表示／印刷、トレイ、ネイティブメニューバー、通知、外部ファイルドラッグ）に対応しました。
- **コマンド・フォーカス・コントロール・検証済み複数選択**: ウィンドウ内コマンド／ショートカット（キー消費・IME・失効弱スコープ・モーダル範囲を尊重）、右クリック／キーボードコンテキストメニュー、`label-for`、局所 `tab-index`、モーダル `initial-focus`/`default-action`/`cancel-action`、`ListView`/`TableView`/`TreeView` で検証済みの仮想化複数選択（`SelectionMode`, `SelectedKeys`, `SelectedKeysChanged`、単一選択 `SelectedKey` 互換維持）、アニメーション `OnComplete`（`Completed`/`Cancelled`/`Replaced`）、3 状態 `CheckBox`、不確定 `ProgressBar`、検索可能 `ComboBox`、`FormField`、キーボードフォーカス `ToolTip`（`OpenOnFocus`）、`ResolveDescription`。
- **テーブル・仮想化・レスポンシブグリッド・ジェスチャー・ワークベンチ**: `TableView` の列リサイズ／並び替え／インライン編集／型付きソート・フィルター・グループ化および固定列、可変高仮想行、`TreeView` 仮想化（`SetVirtualTree`）、宣言的 ML `bind:items`/`item-template`/`row-height`/`overscan`、レスポンシブ `Grid`（`FGridTrack`, `FGridBreakpoint`, `ColumnSpan`/`RowSpan`）、2D `Transform` アニメーションと逆変換ヒットテスト、`ImagePreview` タッチピンチ／回転（`PinchGesture`）、宣言的 VSWCSS `transition`、`DatePicker`/`TimePicker`/`ColorPicker`/`RichText`、`ToolBar`/`StatusBar`/`DockPanel`/`DockWorkspace`（`SerializeLayout`/`RestoreLayout`）。
- **マルチウィンドウ・DnD・アクセシビリティ・ツール・外部 CSS・拡張**: マルチウィンドウ `Gui::FApplication`、ウィンドウ内ポインター／キーボード DnD（`FInWindowDragDropSession`）とウィンドウ間パネル移行（`FCrossWindowPanelMigrator`）、アクセシビリティ意味スナップショット（`CaptureAccessibilitySnapshot`）と Win64 UIA ブリッジ（`FWin32UiaBridge`）、`gui-preview --inspect` と JetBrains GUI 同期、決定論的記録／再生（`FGuiRecorder`/`FGuiReplayer`）、スクリプト再コンパイル不要の外部 `.vswcss` ホットリロードとアトミック切替（`SwitchResourceSnapshot` / `SwitchResourceSnapshotAtomic`）、動的 `vs-gui-*` 拡張ブリッジ（`VeroScriptGuiExtensionBridge.h`）、共有外部テクスチャ描画（`FExternalTextureSurface`, `FPaintContext::DrawTexture`）と `FContext::SetWakeupCallback`、および Unicode 17.0.0 UAX #29 O(1) 書記素編集。

- **オプションの GUI 拡張モジュール（`vs-gui-media`、`vs-gui-cef`、`vs-gui-webview`）**: 動的 `vs-gui-*` 拡張ブリッジ経由で独立導入でき（CMake 既定 `OFF`、基本 GUI ビルドへ影響しません）、`vs-gui-media`（`VeroScriptGuiMedia`、`VeroScriptMedia` + `VeroScriptMediaGStreamer` 連携）はメディア再生ウィジェットを、`vs-gui-cef`（`VeroScriptGuiCEF`、`VeroScriptCEF` 連携）は共有外部テクスチャ描画・JS ブリッジ付きオフスクリーン Chromium を、`vs-gui-webview`（`VeroScriptGuiWebView`、`VeroScriptWebView` + `VeroScriptWebViewBackend` 連携）はネイティブ OS WebView（Windows WebView2 / macOS WKWebView / Linux WebKitGTK）を提供します。

<!-- docs-navigation -->

---

[ユーザー文書](../../../../../../../Resources/Docs/User/ja-JP/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
