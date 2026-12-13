# VeroScript

<!-- locale-navigation -->

[English](../../../README.md) · [Deutsch](README.de-DE.md) · [Español](README.es-ES.md) · [Français](README.fr-FR.md) · [Italiano](README.it-IT.md) · **日本語** · [한국어](README.ko-KR.md) · [Português](README.pt-BR.md) · [Русский](README.ru-RU.md) · [简体中文](README.zh-CN.md) · [繁體中文](README.zh-TW.md)

VeroScript は、アプリケーションに組み込めるクロスプラットフォームのスクリプト言語です。コンパイラー、標準ライブラリ、独立したバイトコード VM、オプションのネイティブ JIT、コマンドラインツールを備えています。C++ 組み込み API、C11 プロセス ABI、Python・C#・デスクトップ Java SDK、デスクトップおよびモバイル向けの多言語連携、WebAssembly SDK を利用できます。

[公式サイト](https://veroscript.org/) · [ソースコード](https://github.com/VanstySanic/VeroScript)

<a id="releases"></a>

## はじめに

VeroScript は開発の初期段階にあり、新しいバージョンには後方互換性を損なう変更が含まれることがあります。アップグレードする前に、[リリースノート](../Releases/ja-JP/index.md)で互換性の変更点と必要な移行手順を確認してください。

1. [Runtime のダウンロード](https://github.com/VanstySanic/VeroScript/releases)で、OS と CPU アーキテクチャに合うパッケージを探します。該当するパッケージがない場合は、[ソースからのビルド手順](../../../VeroScriptInstaller/Resources/Docs/Developer/ja-JP/build-and-bundle.md)を参照してください。
2. [Runtime をインストールまたは展開](../../../VeroScriptInstaller/Resources/Docs/User/ja-JP/index.md)し、`PATH` から `veroscript` を実行できるようにします。
3. [最初のスクリプトを実行](../Tutorials/ja-JP/getting-started/01-first-script.md)し、端末に `Hello, World!` と表示されることを確認します。

## プラットフォーム

| 配布先 | 対象構成 |
| --- | --- |
| デスクトップ向け Runtime とコア SDK | Windows（x86、x64、ARM64）、Linux（x64、ARM64）、macOS（x64、ARM64） |
| ホスト言語 SDK とアダプター | C++、C（Interop）、Python、C#、Java（デスクトップ JVM）、および [JavaScript、TypeScript、Lua、Rust、Visual Basic](../User/ja-JP/toolchain/source-adapters.md) |
| モバイル組み込み | Android・iOS ネイティブアダプターおよび C#、Visual Basic、Python、JavaScript/TypeScript（React Native）、Lua、Rust のモバイル組み込み（実験的） |
| ブラウザーと WebAssembly ホスト | WebAssembly SDK |

利用できるパッケージと検証状況は製品やバージョンによって異なります。各環境のガイド、依存関係、バックエンドの機能は、[クロスプラットフォーム展開の概要](../Overview/ja-JP/index.md#クロスプラットフォーム展開)を参照してください。

## 文書

[総合概要](../Overview/ja-JP/index.md) · [ユーザーガイド](../User/ja-JP/index.md) · [チュートリアル](../Tutorials/ja-JP/index.md) · [サンプル](../../../VeroScript/Resources/Scripts/examples/README.md) · [開発者ガイド](../Developer/ja-JP/index.md) · [文書一覧](../README.md) · [リリースノート](../Releases/ja-JP/index.md) · [VeroScript 0.7.1](../Releases/ja-JP/0.7.1.md)

## リポジトリ

ランタイム、ツール、オプションのサービス、言語・プラットフォーム・エディターとの連携機能を同じリポジトリで管理しています。単独で利用するモジュールにはソース側の README があり、詳細ガイドは担当モジュールの `Resources/Docs` で管理します。

[ソース構成](../source-layout.md) · [貢献規約](../Standards/ja-JP/README.md) · [リリースの準備](../../../VeroScriptInstaller/Resources/Docs/Developer/ja-JP/release-validation.md#release-source-preparation)

## 開発方針

このプロジェクトのコードの大部分は、AI の支援を受けて開発されました。プロジェクトの保守、問題への対応、リリースの判断はメンテナーが担います。

VeroScript は、AI を使ったスクリプト作成と素早い反復開発に適した言語を目指しています。バイブコーディング（vibe coding）での試行も歓迎します。

## ライセンス

VeroScript 自体のコードは MIT ライセンスで提供され、商用利用、改変、再配布が可能です。バイナリ配布を含め、ソフトウェアの複製または実質的な部分には、著作権表示とライセンス表示を保持してください。ソースを変更したことを示す個別の表示は不要です。[MIT ライセンス](../../../LICENSE)

配布パッケージには全文の通知を `LICENSE` として含めます。単一ファイルのアプリケーションは通知を組み込んで、ライセンス画面またはコマンドで表示できます。SPDX 識別子やウェブリンクを記載する場合も、通知の全文を保持してください。

サードパーティーのコンポーネントにはそれぞれのライセンスが適用されます。[サードパーティーのライセンス通知](../../Licenses/README.md)
