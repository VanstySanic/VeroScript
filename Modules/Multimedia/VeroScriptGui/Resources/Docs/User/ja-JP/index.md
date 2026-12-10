# GUI

Gui はウィジェットツリー、ビルダー、属性、イベント、ML/CSS を提供します。RmlUi は個別に選択するレイアウトと描画の実装です。

- [フレームワークと RmlUi の統合](Reference/Framework.md)
- [マークアップとスタイル](Reference/Markup.md)

`vs-gui` / `vs-rmlui`. CMake: `VeroScriptGui` / `VeroScriptRmlUi`; VS: `VS::Gui`.

[VS Code](../../../../../../../Extensions/Editor/VSCode/VeroScriptGuiVSCode/Resources/Docs/User/ja-JP/index.md) · [JetBrains GUI](../../../../../../../Extensions/Editor/JetBrains/VeroScriptGuiJetBrains/Resources/Docs/User/ja-JP/index.md)

`gui-compile` は Application 対応を必要とし、標準 ZIP `.vsapp` アプリケーションコンテナーを生成します。起動記述、GUI のコンパイル済みイメージ、リソース情報、明示的に埋め込んだアセットを保持します。GUI の検査／プレビューと通常の CLI の検査／実行／inspect は同じコンテナーを読みます。スタンドアロン Runtime で GUI の `.vsapp` を実行するには、プロジェクト環境に `vs-gui` と必要な互換バックエンドパッケージをインストールし、有効にします。従来の生の GUI `.vsapp` は再コンパイルしてください。バックエンドはインストール環境のサービス選択規則に従い、ホスト、プロジェクト設定、コマンドで上書きできます。エディターは RmlUi を固定しません。 [パッケージマネージャー](../../../../../../../VeroScriptPackageManager/Resources/Docs/User/ja-JP/index.md)

[チュートリアル: コレクション、ナビゲーション、ダイアログ](../../../../../../../Resources/Docs/Tutorials/ja-JP/toolchain/24-gui-collections.md)

自動選択・明示選択・無効化の共通規則は次を参照してください： [サービスのバックエンド選択](../../../../../../../VeroScript/Resources/Docs/User/ja-JP/introduction.md#backend-selection).

## デスクトップ操作・基本コントロール・Unicode 17.0.0 テキスト編集（0.5.1）

- **ファイルドロップとネイティブファイルダイアログ**: Platform / SDL3 / GUI で複数ファイルドロップ（任意の論理座標、モーダル範囲制御）と非同期ネイティブファイル選択／保存／フォルダー選択ダイアログに対応しました。
- **基本キーボード操作と複数選択**: ウィンドウ内コマンド／ショートカット、コンテキストメニュー、フォームラベルと局所 `TabIndex`、モーダル `Dialog` の初期フォーカスと既定／キャンセルアクション、`ListView`/`TableView`/`TreeView` の仮想化複数選択モデルを追加しました。
- **Unicode 17.0.0 UAX #29 拡張書記素クラスター編集**: `TextBox`/`TextArea` の編集とカーソル移動を SheenBidi 3.0.0 と整合する Unicode 17.0.0 拡張書記素クラスター境界に対応させました。
- **リソーススナップショットのアトミック切替**: `FContext::SwitchResourceSnapshot` により検証付きのアトミック切替と失敗時ロールバックをサポートします。

<!-- docs-navigation -->

---

[ユーザー文書](../../../../../../../Resources/Docs/User/ja-JP/index.md)

[en-US](../en-US/index.md) · [fr-FR](../fr-FR/index.md) · [ja-JP](index.md) · [ko-KR](../ko-KR/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
