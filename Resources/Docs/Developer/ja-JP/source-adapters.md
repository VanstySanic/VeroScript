# ソース提供の言語アダプターの保守

以下は `Extensions/Language` のアダプターをソースからビルドするための入口です。[利用ガイド](../../User/ja-JP/toolchain/source-adapters.md)は実際のパッケージ公開インターフェイスと CLI に合わせます。リリース登録はソースプロジェクトと各エコシステムのパッケージバージョンとは独立しています。

<a id="javascript"></a>

## JavaScript

CMake 3.25 以上、C++17、対応する Interop SDK で [アドオン](../../../../Extensions/Language/JavaScript/VeroScriptJavaScript/CMakeLists.txt) を構成し、`VEROSCRIPT_NODE_INCLUDE_DIR` に Node.js のヘッダーを指定します。Windows では `VEROSCRIPT_NODE_LIBRARY` に対象 Node アーキテクチャのインポートライブラリも指定します。ロード時に Interop ABI とランタイムの最低バージョンを検査します。ホスト AOT コンパイラーは同階層の [VeroScriptJavaScriptAot](../../../../Extensions/Language/JavaScript/VeroScriptJavaScriptAot/CMakeLists.txt) を Core にリンクしてビルドします。`VEROSCRIPT_JAVASCRIPT_AOT_COMPILER` を指定するとアドオンに同梱できます。

<a id="typescript"></a>

## TypeScript

[パッケージマニフェスト](../../../../Extensions/Language/TypeScript/package.json)は、ホスト、フロントエンド、変換、バインディング生成、AOT のエクスポートを個別に定義します。TypeScript への依存関係はソースツールで使います。ホスト用インポートは JavaScript SDK のバージョンと機能を検査します。[AOT 生成器](../../../../Extensions/Language/TypeScript/VeroScriptTypeScriptAot/CMakeLists.txt)は CMake 3.25 以上、C++17、Core SDK 0.4.1 以上を使ってホスト上でビルドします。AOT の実装は生成器の `Private` ディレクトリにあります。

<a id="lua"></a>

## Lua

CMake 3.25 以上、C++17、PUC Lua 5.4 の開発用ファイル、`CMAKE_PREFIX_PATH` 上の対応する Interop SDK で [VeroScriptLua](../../../../Extensions/Language/Lua/VeroScriptLua/CMakeLists.txt) を構成します。Windows で `VEROSCRIPT_LUA_SOURCE_DIR` に PUC Lua 5.4 の `src` ディレクトリを指定すると、対応するインタープリターと Lua DLL をビルドし、`VeroScriptLua` コンポーネントで一緒にインストールできます。ツールと AOT 用 CMake ヘルパーをインストールするときは、公開された `vs-lua.lua` と `veroscript_tools` の配置を維持します。

コンポーネントは Lua のライセンス告知を `share/licenses/VeroScriptLua` にインストールします。

<a id="rust"></a>

## Rust

[Cargo ワークスペース](../../../../Extensions/Language/Rust/Cargo.toml)は edition 2024 と Rust 1.85 以上を使います。CMake の入口には CMake 3.26 以上と共有 Interop SDK が必要です。ソースツールのみをビルドするには `cargo build -p veroscript-rust-tools` を使います。ホストの [AOT プロジェクト](../../../../Extensions/Language/Rust/VeroScriptRustAot/CMakeLists.txt) では `VEROSCRIPT_RUST_BUILD_AOT_GENERATOR=ON` を指定します。単独構成では、対応するホストビルドから `VeroScript_DIR`、`VEROSCRIPT_RUST_CPP_AOT_LIBRARY`、`VEROSCRIPT_RUST_CPP_AOT_INCLUDE_DIR` を指定します。`VeroScriptRustAot` コンポーネントをインストールし、`veroscript_add_rust_aot_archive` で生成コードをコンパイルします。ターゲット、コンパイラー、C++ 標準、ランタイムライブラリ、ビルド ID を配布先の Interop SDK に合わせます。

`VEROSCRIPT_RUST_TEST_CLI`、`VEROSCRIPT_RUST_STDLIB`、`VEROSCRIPT_RUST_TEST_VM`、`VEROSCRIPT_RUST_TEST_JIT` で対応する任意の統合経路を検査します。

<a id="visual-basic"></a>

## Visual Basic

[ソリューション](../../../../Extensions/Language/VisualBasic/VeroScript.VisualBasic.slnx)と、必要なターゲットパックを備えた .NET SDK を使います。デスクトッププロジェクトは `net8.0` と `net9.0`、コマンドのプロジェクトは `net8.0` をターゲットにします。`VeroScriptSourceRoot` を設定すると同じツリーにある C# プロジェクトを参照できます。未設定の場合は `VeroScriptSdkVersion` の C# パッケージを復元します。`VeroScriptIncludeMobile=true` にするとホストプロジェクトに .NET 10 のモバイルターゲットを追加します。対応するワークロードと C# ネイティブ入力が必要です。ホストの依存関係や生成先フレームワークの選択を変更する際は、埋め込み例と `Tests/Aot/VerifyHostFrameworks.ps1` を確認します。

<!-- docs-navigation -->

---

[en-US](../en-US/source-adapters.md) · [fr-FR](../fr-FR/source-adapters.md) · [ja-JP](source-adapters.md) · [ko-KR](../ko-KR/source-adapters.md) · [zh-CN](../zh-CN/source-adapters.md) · [zh-TW](../zh-TW/source-adapters.md)
