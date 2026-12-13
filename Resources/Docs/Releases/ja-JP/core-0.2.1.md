# Core 0.2.1 リリースガイド

Core 0.2.1 のソースと関連製品の変更点をまとめています。バージョンと配布時期は製品ごとに決まります。更新前に、利用する製品と対象環境の [ダウンロード一覧](https://github.com/VanstySanic/VeroScript/releases)および配布マニフェストを確認してください。表には、Core 0.2.1 に対応して登録された製品バージョンを示します。

## スクリプト作成者向けの変更

- マップと集合は、順序付きの型やキーの重複を許す型も含め、スクリプトクラスのインスタンスをキーにできます。同じインスタンスの別名は同じキーになり、フィールドが等しくても別のインスタンスは別のキーになります。null とインターフェース型のキーは拒否されます。[コンテナーのキー規則](../../../../VeroScript/Resources/Docs/User/ja-JP/language-basics/containers.md)を参照してください。
- C++ の Session で有効にし、選択した VM が対応していれば、`yield;`、`yield value;`、`await expression` でホスト主導の中断ができます。通常の CLI および Interop の実行呼び出しは同期のままで、`task.await()` も引き続きブロックする呼び出しです。[言語仕様](../../../../VeroScript/Resources/Docs/User/ja-JP/standard-library/concurrent.md#host-driven-coroutines)と [C++ ホスト向けチュートリアル](../../Tutorials/ja-JP/standard-library/09-concurrency-and-events.md#host-driven-coroutine-example)を参照してください。
- コンパイル時プロセッサーでは、`context.declarations(target, module, owner)` で宣言を絞り込み、`context.has_top_level_function(name)` で現在のモジュールのトップレベル関数の有無を確認できます。[コンパイル拡張ガイド](../../../../VeroScript/Resources/Docs/User/ja-JP/standard-library/compiler.md)を参照してください。

## 更新前の確認

1. 対象環境に合うツール、SDK、ネイティブプロバイダーをそろえてください。同じビルドのヘッダーとライブラリを用い、アーキテクチャーと C++ ランタイムの設定も合わせます。
2. 対応するツールチェーンで `.vs` を再検査し、`.vsbc` キャッシュ、`.vsapp` アプリケーション、`.vslib` ライブラリを再構築してください。配布する AOT 出力も再生成します。このリリースの Core とバイトコードは `0.2.1` で、Interop の C ABI と WebAssembly の ABI はそれぞれ `0.1.1` のままです。[バージョンと互換性](../../../../VeroScript/Resources/Docs/User/ja-JP/language-reference/versioning.md)を参照してください。

## 製品とツール

| 製品 | 登録バージョン | 参照先 |
| --- | --- | --- |
| Runtime | 0.2.1 | [CLI、デバッグ、アプリケーション配布の変更](runtime-0.2.1.md) |
| Core SDK | 0.2.1 | [宣言の検査とビルド連携](../../../../VeroScript/Resources/Docs/Releases/ja-JP/0.2.1.md) |
| C++ SDK | 0.2.1 | [Session のコルーチン、再読み込み、ホスト値](../../../../Extensions/Language/Cpp/Resources/Docs/Releases/ja-JP/0.2.1.md) |
| Interop SDK | 0.2.1 | [C ABI、オブジェクトキー、Session への所属](../../../../VeroScriptInterop/Resources/Docs/Releases/ja-JP/0.2.1.md) |
| バイトコード VM | 0.2.1 | [中断機能とバックエンドの選択](../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/Releases/ja-JP/0.2.1.md) |
| AsmJit | 0.2.1 | [ネイティブ実行と診断](../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/Releases/ja-JP/0.2.1.md) |
| C# SDK | 0.2.1 | [マネージド値のライフタイム、NuGet、AOT 出力](../../../../Extensions/Language/CSharp/Resources/Docs/Releases/ja-JP/0.2.1.md) |
| GUI | 0.2.1 | [マークアップのインポート、フレームの再利用、アニメーション](../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/Releases/ja-JP/0.2.1.md) |
| RmlUi | 0.2.1 | [テキスト編集と入力処理](../../../../Modules/Multimedia/Backend/VeroScriptRmlUi/Resources/Docs/Releases/ja-JP/0.2.1.md) |
| Python SDK | 0.2.1 | [SDK ガイド](../../../../Extensions/Language/Python/Resources/Docs/User/ja-JP/index.md)。ソースではネイティブ呼び出し中に保持値を保護し、[Python AOT](../../../../Extensions/Language/Python/Resources/Docs/User/ja-JP/aot.md) のオブジェクトキーの扱いを統一しました。 |
| WebAssembly SDK | 0.2.1 | [SDK ガイド](../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/ja-JP/index.md)。結果 JSON の不正な UTF-8 は `U+FFFD` に置き換わります。ローダー、Wasm、バインディング、宣言は同じビルドのものを配布してください。 |
| VS Code 拡張機能 | 各 0.2.1 | [VeroScript](../../../../Extensions/Editor/VSCode/VeroScriptVSCode/CHANGELOG.md#021) で準備済みプログラムをデバッグできます。VeroScript と [VeroScript GUI](../../../../Extensions/Editor/VSCode/VeroScriptGuiVSCode/CHANGELOG.md#021) はどちらも、アクティブなワークスペースなしで絶対パスを指定したタスクに対応します。 |
| JetBrains プラグイン | 各 0.2.1 | [VeroScript](../../../../Extensions/Editor/JetBrains/VeroScriptJetBrains/Resources/Docs/User/ja-JP/index.md) は対応ホストで準備済みプログラムのデバッグをサポートします。[VeroScript GUI](../../../../Extensions/Editor/JetBrains/VeroScriptGuiJetBrains/Resources/Docs/User/ja-JP/index.md) はアプリケーション名の検証と診断箇所への移動を改善しました。 |
| Resources | 0.2.1 | [ユーザーガイドとチュートリアル](../../User/ja-JP/index.md)、スクリプト例は、オフラインで使える Resources として個別に配布されます。 |

対象環境のリリース一覧で利用可能な製品を確認してください。各パッケージに記録された依存関係のバージョン、ABI、ビルド識別子も確認してください。

必要な製品については[インストールガイド](../../../../VeroScriptInstaller/Resources/Docs/User/ja-JP/index.md)を参照してください。任意のモジュールには個別の配布項目と対象環境の要件があります。Android と iOS のアダプターの登録バージョンは `0.2.1` です。

---

[リリースノート](index.md)

<!-- locale-navigation -->

[English](../en-US/core-0.2.1.md) · [Deutsch](../de-DE/core-0.2.1.md) · [Español](../es-ES/core-0.2.1.md) · [Français](../fr-FR/core-0.2.1.md) · [Italiano](../it-IT/core-0.2.1.md) · **日本語** · [한국어](../ko-KR/core-0.2.1.md) · [Português](../pt-BR/core-0.2.1.md) · [Русский](../ru-RU/core-0.2.1.md) · [简体中文](../zh-CN/core-0.2.1.md) · [繁體中文](../zh-TW/core-0.2.1.md)
