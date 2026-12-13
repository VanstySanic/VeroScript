# 言語アダプター

使用する VeroScript バージョンのリリースコレクションから、ホストの OS とアーキテクチャに合う配布ファイルを選びます。ネイティブの組み込みに必要な場合は、同じリリースの [Interop SDK](../../../../../VeroScriptInterop/Resources/Docs/User/ja-JP/index.md) と [Bytecode VM](../../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/User/ja-JP/index.md) を用意します。[WebAssembly SDK](../../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/ja-JP/index.md) は別途入手できます。

<a id="javascript"></a>

## JavaScript

Node.js 18 以上を使用します。Node.js プロセスに合う `veroscript` の npm アーカイブを選択し、ダウンロードしたファイルを `npm install` でインストールします。パッケージには Node-API 8 アドオンと対応するネイティブ Interop ライブラリが含まれます。`veroscript` をインポートすると、`loadSource`、`run`、`close` を持つ `Session` を利用できます。

分析、変換、バインディング生成には `veroscript/tools` または `veroscript-js` を使います。これら 3 つの処理は TypeScript 5.9.x で構文解析します。AOT ではホストの `veroscript-js-aot` を使用するか、`veroscript-js aot` の `--compiler` でパスを渡します。

`veroscript-js transpile` は既定で生成結果をネイティブ SDK で検証します。ソースの変換だけを行う場合は `--no-check` を使います。`bindgen --catalog` にもネイティブ SDK が必要です。

Android（API 26+、`arm64-v8a` / `x86_64`、16 KiB ページアライメント）および iOS（15.1+、`arm64` 実機および `arm64` / `x86_64` シミュレーター）でのモバイル組み込みには、Bytecode VM バックエンドを用いる共有 React Native 0.76+ Turbo Native Module（JSI）パッケージ `veroscript-react-native`（`VeroScriptJavaScriptMobile`）を使用します。同梱の `dist/index.cjs`、`dist/index.mjs`、`dist/index.d.ts` を備え、`bytes`（`Uint8Array`）と `string` の往復区別（NUL・上位バイト・Base64 風文字列を含む）および React Native インスタンス破棄／再読み込み時のセッション解放を保証します（`SDK-01`）。Android では Gradle プロパティ `veroscriptInteropSdkDir` または環境変数 `VEROSCRIPT_MOBILE_SDK_DIR` をモバイル Interop SDK へ設定し、iOS では `VeroScriptReactNative.podspec` を通じて登録・リンクしてください。モバイルターゲットは実験的扱いです。

<a id="typescript"></a>

## TypeScript

Node.js 18.3 以上を使用します。ポータブルな `veroscript-typescript` の npm アーカイブをインストールします。デスクトップ組み込みには、同じリリースでホストに合うネイティブ版 `veroscript` のアーカイブもインストールします。Android／iOS モバイル組み込みでは `veroscript-react-native` 同梱の型宣言（`dist/index.d.ts`）を直接使用し、デスクトップの `veroscript-typescript` Node ツールは任意の別ツールとして扱います。フロントエンド、トランスパイラー、バインディング生成器はネイティブランタイムなしで使用できます。Node.js プロジェクトのモジュール解決には `NodeNext` を使います。

`vs-typescript aot` には `.vs` 入力を渡し、`--generator` でホストの `VeroScriptTypeScriptAot` を指定します。該当するホストの TypeScript Tools アーカイブが配布されている場合は、それを使用します。

ホスト宣言は TypeScript 5.0 の構文を使用します。

<a id="lua"></a>

## Lua

ホスト向け Lua SDK のアーカイブを展開し、符号付き 64 ビット整数と倍精度浮動小数点数を使う PUC Lua 5.4 を使用します。`share/lua/5.4/?.lua` を `LUA_PATH` に、`lib/lua/5.4/?.dll` や `lib/lua/5.4/?.so` などのモジュールパターンを `LUA_CPATH` に追加し、`require("veroscript")` でロードします。Windows では SDK の `bin/VeroScriptLuaInterpreter.exe` を使うと、インタープリターとモジュールで同じ Lua DLL を使用できます。

Android（API 26+、`arm64-v8a` / `x86_64`、16 KiB ELF ページアライメント `-Wl,-z,max-page-size=16384`）および iOS（15.0+、`arm64` 実機および `arm64` / `x86_64` シミュレーター）でのモバイル組み込みでは、登録済み `VeroScriptLuaMobileSDK` アーカイブを `find_package(VeroScriptLua CONFIG REQUIRED)` で取り込み（同梱 Lua 5.4 および再配置可能な外部 PUC Lua 5.4 の両モード対応、`SDK-03`）、`VeroScript::VeroScriptLua` をリンクして各 `lua_State*` に `luaL_requiref(L, "veroscript", luaopen_veroscript, 0)` または `veroscript_lua_register_module(L, stdlib_dir, localization_dir)` で登録します。ソースからの静的ビルド（`-DVEROSCRIPT_LUA_STATIC=ON`）は開発者ガイドを参照してください。

Lua ソースの処理には `lua "<sdk>/share/lua/5.4/vs-lua.lua"` を `check`、`transpile`、または `bindgen` 付きで実行します。これらのツールは Lua 5.4 を使います。CMake の AOT ヘルパーには対応する VeroScript CLI も必要で、生成されたネイティブ出力には C++ コンパイラーを使います。

<a id="rust"></a>

## Rust

Rust 1.85 以上を使用します。ポータブルな Cargo SDK を展開し、`VeroScriptRust` をパス依存関係として指定します。対応するネイティブ Interop SDK を用意し、`VEROSCRIPT_INTEROP_LIB_DIR` でライブラリのディレクトリを指定します。特定の静的アーカイブを使う場合は `VEROSCRIPT_INTEROP_STATIC_ARCHIVE` を指定します。個別の `.crate` ファイルは Cargo のレジストリアーカイブ形式です。

Bytecode VM バックエンドによる Android（`aarch64-linux-android` / `arm64-v8a`、`x86_64-linux-android` / `x86_64`、API 26+）および iOS（`aarch64-apple-ios`、`aarch64-apple-ios-sim`、`x86_64-apple-ios`、iOS 15.0+）のモバイル組み込みでは、展開したモバイル Interop SDK ディレクトリを `VEROSCRIPT_MOBILE_SDK_DIR` に設定します。`veroscript-sys` が対応するスライスを選択し、静的リンク閉包（`VeroScriptInterop`、`VeroScriptCpp`、`VeroScriptBytecodeVm`、`VeroScript`）とターゲット C++ ランタイム（Android は `c++_shared`、iOS は `c++`）をリンクします。Android では対応する `libc++_shared.so` を同梱し、`-Wl,-z,max-page-size=16384` を渡して 16 KiB の ELF/ZIP アライメントを維持してください。`MobileEmbedding` サンプルクレートはポータブル `.crate` 配布物ではなくソースツリーの `Extensions/Language/Rust/Resources/Examples/MobileEmbedding/Cargo.toml` にあります。

展開した Cargo ワークスペースで `cargo --config .cargo/config.toml install --offline --locked --path VeroScriptRustTools` を実行すると、`veroscript-rust` をインストールできます。Rust ソースの検査、バインディング生成、対応する Rust ソースの変換ができます。`aot` コマンドにはホストの `--generator` と配布先の `--target` も必要です。

<a id="visual-basic"></a>

## Visual Basic

リリースの NuGet パッケージから `VeroScript.VisualBasic` と対応する 4-TFM 統合 `VeroScript.CSharp` パッケージ（`net8.0`、`net9.0`、`net10.0-android`、`net10.0-ios`）をフィードに追加します。Interop ABI `0x00000102` でデスクトップ（`.NET 8` / `.NET 9`）とモバイル（`net10.0-android`：Android API 26+ `arm64-v8a`/`x86_64`、`net10.0-ios`：iOS 15.0+ `arm64` 実機・シミュレーター）に対応し、モバイルサンプルは `Extensions/Language/VisualBasic/Resources/Examples/MobileLibrary/MobileLibrary.vbproj` にあります。デスクトップでは対応するネイティブ Interop SDK を使用し、必要に応じて `VEROSCRIPT_INTEROP_LIBRARY` にライブラリの絶対パスを設定します。組み込みのサンプルは最初の引数に互換 VM ライブラリを受け取ります。

`VeroScript.VisualBasicTools` を .NET ツールとしてインストールすると、`analyze`、`bind`、`transpile`、`aot` を備えた `vs-vb` を利用できます。AOT では `--runtime` で対応する Runtime 実行ファイルを指定します。生成プロジェクトの既定は `net8.0` です。別の互換フレームワークが必要な場合は `--target-framework` を設定します。

<a id="java"></a>

## Java

JDK 17 以降（`--release 17`）を使用してください。ホスト向けのデスクトップ Java SDK アーカイブ（`win-x64`、`win-x86`、`win-arm64`、`linux-x64`、`linux-arm64`、`macos-x64`、`macos-arm64`）を展開し、共通 JAR と対応するネイティブ分類子 JAR（または明示的な Interop `0x00000102` および Bytecode VM ライブラリ）を配備します。ホスト向け `VeroScriptJavaTools` アーカイブにはフロントエンド、BindGen、トランスパイラー、AOT エミッターが含まれます。デスクトップ Java SDK はモバイル配布物ではないため、Android では専用の [Android SDK](../../../../../Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Docs/User/ja-JP/index.md) を使用し、iOS には JVM ランタイムがありません。詳細は [Java SDK ガイド](../../../../../Extensions/Language/Java/Resources/Docs/User/ja-JP/index.md) を参照してください。

<!-- docs-navigation -->

---

[en-US](../../en-US/toolchain/source-adapters.md) · [de-DE](../../de-DE/toolchain/source-adapters.md) · [es-ES](../../es-ES/toolchain/source-adapters.md) · [fr-FR](../../fr-FR/toolchain/source-adapters.md) · [it-IT](../../it-IT/toolchain/source-adapters.md) · [ja-JP](source-adapters.md) · [ko-KR](../../ko-KR/toolchain/source-adapters.md) · [pt-BR](../../pt-BR/toolchain/source-adapters.md) · [ru-RU](../../ru-RU/toolchain/source-adapters.md) · [zh-CN](../../zh-CN/toolchain/source-adapters.md) · [zh-TW](../../zh-TW/toolchain/source-adapters.md)
