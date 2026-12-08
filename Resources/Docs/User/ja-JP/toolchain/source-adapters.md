# 言語アダプター

使用する VeroScript バージョンのリリースコレクションから、ホストの OS とアーキテクチャに合う配布ファイルを選びます。ネイティブの組み込みに必要な場合は、同じリリースの [Interop SDK](../../../../../VeroScriptInterop/Resources/Docs/User/ja-JP/index.md) と [Bytecode VM](../../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/User/ja-JP/index.md) を用意します。[WebAssembly SDK](../../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/ja-JP/index.md) は別途入手できます。

<a id="javascript"></a>

## JavaScript

Node.js 18 以上を使用します。Node.js プロセスに合う `veroscript` の npm アーカイブを選択し、ダウンロードしたファイルを `npm install` でインストールします。パッケージには Node-API 8 アドオンと対応するネイティブ Interop ライブラリが含まれます。`veroscript` をインポートすると、`loadSource`、`run`、`close` を持つ `Session` を利用できます。

分析、変換、バインディング生成には `veroscript/tools` または `veroscript-js` を使います。これら 3 つの処理は TypeScript 5.9.x で構文解析します。AOT ではホストの `veroscript-js-aot` を使用するか、`veroscript-js aot` の `--compiler` でパスを渡します。

`veroscript-js transpile` は既定で生成結果をネイティブ SDK で検証します。ソースの変換だけを行う場合は `--no-check` を使います。`bindgen --catalog` にもネイティブ SDK が必要です。

<a id="typescript"></a>

## TypeScript

Node.js 18.3 以上を使用します。ポータブルな `veroscript-typescript` の npm アーカイブをインストールします。組み込みには、同じリリースでホストに合うネイティブ版 `veroscript` のアーカイブもインストールします。フロントエンド、トランスパイラー、バインディング生成器はアドオンなしで使用できます。Node.js プロジェクトのモジュール解決には `NodeNext` を使います。

`vs-typescript aot` には `.vs` 入力を渡し、`--generator` でホストの `VeroScriptTypeScriptAot` を指定します。該当するホストの TypeScript Tools アーカイブが配布されている場合は、それを使用します。

ホスト宣言は TypeScript 5.0 の構文を使用します。

<a id="lua"></a>

## Lua

ホスト向け Lua SDK のアーカイブを展開し、符号付き 64 ビット整数と倍精度浮動小数点数を使う PUC Lua 5.4 を使用します。`share/lua/5.4/?.lua` を `LUA_PATH` に、`lib/lua/5.4/?.dll` や `lib/lua/5.4/?.so` などのモジュールパターンを `LUA_CPATH` に追加し、`require("veroscript")` でロードします。Windows では SDK の `bin/VeroScriptLuaInterpreter.exe` を使うと、インタープリターとモジュールで同じ Lua DLL を使用できます。

Lua ソースの処理には `lua "<sdk>/share/lua/5.4/vs-lua.lua"` を `check`、`transpile`、または `bindgen` 付きで実行します。これらのツールは Lua 5.4 を使います。CMake の AOT ヘルパーには対応する VeroScript CLI も必要で、生成されたネイティブ出力には C++ コンパイラーを使います。

<a id="rust"></a>

## Rust

Rust 1.85 以上を使用します。ポータブルな Cargo SDK を展開し、`VeroScriptRust` をパス依存関係として指定します。対応するネイティブ Interop SDK を用意し、`VEROSCRIPT_INTEROP_LIB_DIR` でライブラリのディレクトリを指定します。特定の静的アーカイブを使う場合は `VEROSCRIPT_INTEROP_STATIC_ARCHIVE` を指定します。個別の `.crate` ファイルは Cargo のレジストリアーカイブ形式です。

展開した Cargo ワークスペースで `cargo --config .cargo/config.toml install --offline --locked --path VeroScriptRustTools` を実行すると、`veroscript-rust` をインストールできます。Rust ソースの検査、バインディング生成、対応する Rust ソースの変換ができます。`aot` コマンドにはホストの `--generator` と配布先の `--target` も必要です。

<a id="visual-basic"></a>

## Visual Basic

リリースの NuGet パッケージから `VeroScript.VisualBasic` を追加し、フィードに対応する `VeroScript.CSharp` を用意します。デスクトップライブラリは .NET 8 と 9 を対象とします。対応するネイティブ Interop SDK を使用し、必要に応じて `VEROSCRIPT_INTEROP_LIBRARY` にライブラリの絶対パスを設定します。組み込みのサンプルは最初の引数に互換 VM ライブラリを受け取ります。

`VeroScript.VisualBasicTools` を .NET ツールとしてインストールすると、`analyze`、`bind`、`transpile`、`aot` を備えた `vs-vb` を利用できます。AOT では `--runtime` で対応する Runtime 実行ファイルを指定します。生成プロジェクトの既定は `net8.0` です。別の互換フレームワークが必要な場合は `--target-framework` を設定します。

<!-- docs-navigation -->

---

[en-US](../../en-US/toolchain/source-adapters.md) · [fr-FR](../../fr-FR/toolchain/source-adapters.md) · [ja-JP](source-adapters.md) · [ko-KR](../../ko-KR/toolchain/source-adapters.md) · [zh-CN](../../zh-CN/toolchain/source-adapters.md) · [zh-TW](../../zh-TW/toolchain/source-adapters.md)
