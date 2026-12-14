# バージョンと契約レジストリ

このページは VeroScript が維持する 6 層のバージョン・互換性契約、現行 0.8.1 の値、正規定義箇所、および更新条件を集約します。自動整合性チェックは `Resources/Tools/Packaging/tests/test_veroscript_version_contracts.py` にあります。

## 6 層契約一覧

| 層 | 契約識別子 | 現行 0.8.1 の値 | 正規定義箇所 | 更新トリガー |
| --- | --- | --- | --- | --- |
| 1. 製品バージョン | `VEROSCRIPT_VERSION`、`nativeVersion`、登録済み 48 製品および各マニフェスト | `0.8.1`（`{0, 8, 1}`、`Java`・`Media`・`CEF`・`WebView`・`GuiMedia`・`GuiCEF`・`GuiWebView` を含む 48 製品） | `VeroScript/Public/VeroScriptVersion.h`、`Resources/Tools/Packaging/ReleaseVersions.json`、`Modules/Multimedia/VeroScriptGui/Public/VeroScriptGuiVersion.h` | ユーザー向けリリースごと。製品バージョンのみで形式や ABI 検査を代替してはなりません。 |
| 2. バイトコードマジックと独立バージョン | `VEROSCRIPT_BC_MAGIC`、`VEROSCRIPT_BC_VERSION`、`VEROSCRIPT_BYTECODE_LAYOUT` | 恒久固定マジック：`"VSBC"`（`0x43425356`）、バージョン：`0.7.1`（`{0, 7, 1}`）（0.8.1 でも変更なし）、レイアウト：`0x71C4B8E29A530F61ull` | `VeroScript/Public/VeroScriptBytecode.h`、`VeroScript/Public/VeroScriptVersion.h`、`VeroScript/Public/VeroScriptBytecodeIO.h` | `VEROSCRIPT_BC_MAGIC` は `"VSBC"` に恒久固定。命令・直列化形式・コンパイル済み意味論の変更時は `VEROSCRIPT_BC_VERSION` のみを上げ、バイナリ配置変更時は `VEROSCRIPT_BYTECODE_LAYOUT` を更新します。旧 `.vsbc` キャッシュは自動無効化・再構築されます。 |
| 3. バイナリパッケージイメージ（`VSPK`） | `VEROSCRIPT_PACKAGE_MAGIC`、`VEROSCRIPT_PACKAGE_FORMAT_MAJOR`、`VEROSCRIPT_PACKAGE_FORMAT_MINOR` | 恒久固定マジック：`"VSPK"`（`0x4B505356`）、形式：`1.1` | `VeroScript/Public/VeroScriptPackage.h` | `VSPK` マジックは恒久固定。`.vslib` およびコンパイル済み `.vsapp` 内の `program/entry.bin` イメージを規定します（層 6 の外側 `.vsapp` ZIP 記述子や層 2 の `.vsbc` 起動キャッシュとは別契約）。非互換イメージは読み込み前に拒否され、ソースから再ビルドが必要です。 |
| 4. C Interop ABI | `VS_INTEROP_ABI_VERSION`、`veroscript/interop-identity.json`（`REL-05`） | `0x00000102`（ABI `0.1.2`）、Python wheel サイドカー `veroscript/interop-identity.json` | `VeroScriptInterop/Public/VeroScriptInterop.h`（`VeroScriptInterop.def` および `VeroScriptInteropCHeaderTest.c` と 3 方向一致） | 公開 C ABI シンボル・呼出規約・構造体配置・列挙値変更時のみ更新。0.8.1 では据え置き、言語配布物は `verify_bound_interop` で同一ビルド結合を検証し、Python wheel は `veroscript/interop-identity.json`（`REL-05`）で同梱ネイティブ Interop の同一性を保証します。 |
| 5. Core 自動ハッシュ契約 | `VEROSCRIPT_JIT_PUBLIC_ABI`、`VEROSCRIPT_CORE_IMPLEMENTATION_ID`、`VEROSCRIPT_NATIVE_EXTENSION_CONTRACT` | ビルド時自動計算 SHA-256 ハッシュ | `VeroScript/CMakeLists.txt` -> `Generated/VeroScriptJitBuild.h` | 自動計算（手動編集禁止）。対象ヘッダー・実装の変更時に自動再計算され、Core・VM・AsmJit・ネイティブ拡張の同一ビルド整合性を保証します。 |
| 6. Application ZIP 記述子・Runtime・Build・パッケージマニフェスト | `veroscript-app.json`、`veroscript-app.files.json`、`veroscript-runtime.json`、`veroscript-build.json`、`veroscript-lock.json`、`PackageManagerCapabilityVersion`、`CompileInputProofVersion`、Build `cacheRevision`、メモリ内再利用キー、C++ `.vsbc` キャッシュキーおよび証明サイドカー | App/AppFiles/Runtime/Build：`"0.1.1"`、Package/Lock/InstallState/Deployment：`"0.2.1"`、Project/Component/Registry：`"0.1.1"`、機能バージョン：`"0.8.1"`、`CompileInputProofVersion = 3`、Build `cacheRevision = 7`、メモリキー：`vs-prep-v2`、`vs-pqs-v3`、`proof:v3`、C++ ファイルキャッシュキー：`"vs-env-vsbc-v2"`、証明サイドカー：`"vs-env-proof-v1"`（`ver=3`） | `VeroScriptApplication/Resources/Schemas/*.schema.json`、`VeroScriptBuild/Resources/Schemas/veroscript-build.schema.json`、`VeroScriptPackageManager/Public/VeroScriptPackageContracts.h`、`VeroScriptPackageManager/Resources/Schemas/*.schema.json`、`VeroScript/Public/VeroScriptCompileInputs.h`、`VeroScriptBuild/Private/VeroScriptBuild.cpp`、`Extensions/Language/Cpp/VeroScriptCpp/Private/VeroScriptEngineInternal.cpp` | 外側 `.vsapp` ZIP コンテナは記述子スキーマ、`requirements.coreVersion` の対象 Core 一致、依存ロック識別子を検証します（`source` エントリは対象 Core でコンパイル、`compiled-image` は層 3 `VSPK` も検証）。非互換なスキーマ・ロック・キャッシュ／証明規則変更時は `formatVersion` または対応タグ（`vs-env-vsbc-v2`、`vs-env-proof-v1`、`CompileInputProofVersion`、`cacheRevision`）を更新します。 |

## ディスクインクリメンタルキャッシュ（`CORE-11`、`VSIC v3`）

`CORE-11` および `INC-01..06` は `.vsbc` 起動キャッシュ、`.vslib`/`.vsapp`（`VSPK`）イメージ、外側 `.vsapp` ZIP コンテナとは独立したローカルディスクインクリメンタルコンパイルキャッシュを維持します。

- **シャード構成とヘッダー**: モジュール単位の `mod_<sha256_24>.vsic` に `Magic = "VSIC"`、`FormatVersion = 3`、ビルド時契約文字列 `VEROSCRIPT_CORE_IMPLEMENTATION_ID`、SHA-256 ペイロードダイジェスト、さらに `ProofFormatVersion`・`ProgramSurfaceDigest`・`ParameterScopeDigest`・完全なローカル静的定数メタデータ・推移的コンパイル時依存証明を含む生ポインタなしの `FRelocatableFunctionRecord` を格納します。従来の `VSIC v1` および `VSIC v2` シャードは自動的に無効化され、クリーンにアップグレードされます。
- **永続化・上限退避・セッション予算**: 一時ファイル書き込み後の原子的リネームで永続化し、`FCompileOptions::IncrementalCacheMaxBytes`（既定 `64 MiB`）上限に従って更新時刻（mtime）順に退避します。また、`FCompileReuseSession` は `FCompileReuseSessionOptions`（PIMPL コンストラクタオーバーロード）による構成可能なメモリ内再利用予算に対応します。
- **無音メモリフォールバック**: 契約／バージョン不一致、破損、`Cacheable = false` コンパイルプロセッサ、警告発生、書き込み不可ディレクトリの場合は自動的に無効化または無音でメモリ内コンパイルへフォールバックします。
- **凍結済み ABI／形式との境界**: `VSIC v3` はローカルキャッシュ専用の独立契約であり、凍結済み `VSBC` バイトコード形式、`.vsapp`/`.vslib`（`VSPK`）構造、C Interop ABI `0x102` は一切変更しません。

## 動的 GUI 拡張ブリッジ ABI（`GUI-28`）

動的ロードされる `vs-gui-*` 拡張パッケージ（`VeroScriptGuiMedia`、`VeroScriptGuiCEF`、`VeroScriptGuiWebView`）は、`Modules/Multimedia/VeroScriptGui/Public/VeroScriptGuiExtensionBridge.h` に定義されたブリッジを介して `VeroScriptGui` に結合します。

- **エントリポイントとバージョン**: 拡張は `veroscript_gui_extension_query`（`GuiExtensionQuerySymbol`）をエクスポートし、`FGuiExtensionHostBridge` と `FGuiExtensionDescriptor` の双方で `GuiExtensionBridgeAbiVersion = 1` を検証します。
- **バイナリ互換性フィンガープリント**: `FGuiExtensionDescriptor` は `PointerSize`（`sizeof(void*)`）および `GetGuiExtensionAbiFingerprint()` から得られる `BuildAbiFingerprint`（コンパイラ、CRT／標準ライブラリ、ポインタ幅）を保持し、非互換な拡張バイナリを初期化前に確実に拒否します。

## 検証規則

1. `VEROSCRIPT_BC_MAGIC` は `"VSBC"`（`0x43425356`）に恒久固定し、別マジックを導入しないこと。
2. 非互換な形式境界は旧・新リーダー双方の双方向拒否と `.vsbc` 起動キャッシュの自動再構築で検証すること。
3. 契約変更時は `python -m unittest discover -s Resources/Tools/Packaging/tests -p "test_veroscript_version_contracts.py"` を実行すること。

<!-- docs-navigation -->

---

[開発者文書](index.md)

言語: [en-US](../en-US/version-contracts.md) · [de-DE](../de-DE/version-contracts.md) · [es-ES](../es-ES/version-contracts.md) · [fr-FR](../fr-FR/version-contracts.md) · [it-IT](../it-IT/version-contracts.md) · [ja-JP](version-contracts.md) · [ko-KR](../ko-KR/version-contracts.md) · [pt-BR](../pt-BR/version-contracts.md) · [ru-RU](../ru-RU/version-contracts.md) · [zh-CN](../zh-CN/version-contracts.md) · [zh-TW](../zh-TW/version-contracts.md)
