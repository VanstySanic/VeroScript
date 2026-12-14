# バージョン管理と互換性


バージョン情報は、ソース ファイル、バイトコード キャッシュ、アプリケーション パッケージ、ライブラリ パッケージ、およびホスト バインディングに影響します。導入では、これらすべてのコンポーネントに対して相互互換性のある言語とランタイム バージョンを使用する必要があります。

次のコマンドを使用して、インストールされているバージョンを検査します。

```powershell
veroscript --version
```

## ファイル形式の互換性

Core のバイトコード形式には独立したバージョンがあり、`veroscript --version` にネイティブバージョンとともに表示されます。Interop の C ABI は `0.1.2`（`0x102`）です。WebAssembly は独立した ABI `0.1.1` を使います。バイトコードの読み込みには形式バージョンとマジック値の完全一致が必要です。古い開発ビルドの `.vsbc`、`.vsapp`、`.vslib` はソースから再ビルドしてください。これらの古いバイナリとの互換性は提供しません。

- `.vs` はソースであり、通常は一致するコンパイラによって再チェックされる必要があります。
- `.vsbc` はバイトコード キャッシュであり、クロスバージョン配布形式として扱うべきではありません。
- `.vsapp` は実行可能なアプリケーション パッケージであり、そのランタイムとパッケージのバージョンが一致する必要があります。
- `.vslib` は、パブリック宣言、パッケージ バージョン、およびランタイムの互換性を維持する必要があるライブラリ パッケージです。

バージョンのアップグレード後、AOT またはホスト バインディングを使用する場合は、`--check` を再度実行し、パッケージを再構築し、ネイティブ アーティファクトを再生成または検証します。

現在の長さと線形インデックスの API は `int64` を使います。`--version` が同じ製品バージョンを示す場合も、この変更前のバイナリパッケージとバイトコードキャッシュは再ビルドしてください。更新時には対応する標準ライブラリを使用し、AOT 出力も再生成します。

## 言語の境界

現在の実装では、スクリプト ポインターのセマンティクスは提供されていません。後置 `requires (...)` 節、`concept` 宣言、`template<Concept T>` 略記（ドキュメント化された v1 スコープ内）、可変個引数マクロの `__VA_OPT__`、ラムダ参照キャプチャ、参照の戻り、およびランタイム リフレクションはパブリック機能です。グラフィカル ユーザー インターフェイスはコア ランタイムの外部にあります。 C++ 構文が自動的に利用可能であると仮定するのではなく、実装された機能リストとバージョン ノートを信頼できるものとして扱います。

## ホストバインディングの互換性

`find_package(VeroScript ...)` にはインストール済み SDK パッケージのバージョンを指定します。コンパイル済みのバインディングでは、ビルド時の SDK バージョンとビルドの完全一致が必要な場合があります。インストール可能なネイティブパッケージの `requires.core` は Runtime のネイティブバージョンを検査します。再利用には記録された ABI、対象、依存関係の条件も満たす必要があります。 [ネイティブパッケージの対象要件](../../../../../../VeroScriptPackageManager/Resources/Docs/User/ja-JP/authoring.md#native-package-targets)

ホスト バインディングは、関数名だけでなく、パラメーターの型、戻り値の型、コンテナー要素の型、キー/値の型、およびホスト オブジェクトの有効期間にも依存します。これらの境界が変更された場合は、バインディング カタログ、ホスト コード、およびスクリプト呼び出し元をまとめて更新し、チェックと実行時検証を繰り返します。

## アーティファクト・イメージ・キャッシュ形式の境界

アップグレードや配布時は次の 4 層を区別してください。

- **外側 `.vsapp` ZIP コンテナ**: `veroscript-app.json` と `veroscript-app.files.json` で検証され、`requirements.coreVersion` の対象 Core 完全一致と依存ロック識別子を確認します。`source` エントリは対象 Core でコンパイルされ、`compiled-image`（`program/entry.bin`）は埋め込み `VSPK` イメージも検証します。
- **埋め込み `VSPK` バイナリパッケージイメージ**: `.vslib` とコンパイル済み `.vsapp` エントリに用いる恒久固定マジック `VSPK`（`1.1`）。非互換な旧アーティファクトは読み込み前に拒否されるためソースから再ビルドしてください。
- **管理対象 `.vsbc` 起動キャッシュ**: 恒久固定マジック `VSBC` と独立バイトコードバージョン（`0.7.1`）。古い `.vsbc` 起動キャッシュは自動的に無効化され再構築されます。
- **ローカル `VSIC v3` ディスクインクリメンタルキャッシュ**: 任意のモジュール単位コンパイラキャッシュ（`mod_<sha256_24>.vsic`、`FormatVersion = 3`、`VEROSCRIPT_CORE_IMPLEMENTATION_ID` と SHA-256 ダイジェストで検証；コンパイル入力証明バージョン `CompileInputProofVersion = 3` とは別管理）。従来の `VSIC v1`/`v2` シャードや不一致・破損・警告・書き込み不可時は無音でメモリ内コンパイルへフォールバックし、`VSBC`・`VSPK`・C Interop ABI `0x102` は変更しません。

<!-- docs-navigation -->

---

[ユーザー文書](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/ja-JP/index.md)

言語: [en-US](../../en-US/language-reference/versioning.md) · [de-DE](../../de-DE/language-reference/versioning.md) · [es-ES](../../es-ES/language-reference/versioning.md) · [fr-FR](../../fr-FR/language-reference/versioning.md) · [it-IT](../../it-IT/language-reference/versioning.md) · [ja-JP](versioning.md) · [ko-KR](../../ko-KR/language-reference/versioning.md) · [pt-BR](../../pt-BR/language-reference/versioning.md) · [ru-RU](../../ru-RU/language-reference/versioning.md) · [zh-CN](../../zh-CN/language-reference/versioning.md) · [zh-TW](../../zh-TW/language-reference/versioning.md)
