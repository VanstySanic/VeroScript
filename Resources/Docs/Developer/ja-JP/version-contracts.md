# バージョンと契約レジストリ

このページは VeroScript が維持する 6 層のバージョン・互換性契約、現行 0.5.1 の値、正規定義箇所、および更新条件を集約します。自動整合性チェックは `Resources/Tools/Packaging/tests/test_veroscript_version_contracts.py` にあります。

## 6 層契約一覧

| 層 | 契約識別子 | 現行 0.5.1 の値 | 正規定義箇所 | 更新トリガー |
| --- | --- | --- | --- | --- |
| 1. 製品バージョン | `VEROSCRIPT_VERSION`、`nativeVersion`、登録済み 40 製品および各マニフェスト | `0.5.1`（`{0, 5, 1}`、`Java` を含む 40 製品） | `VeroScript/Public/VeroScriptVersion.h`、`Resources/Tools/Packaging/ReleaseVersions.json`、`Modules/Multimedia/VeroScriptGui/Public/VeroScriptGuiVersion.h` | ユーザー向けリリースごと。製品バージョンのみで形式や ABI 検査を代替してはなりません。 |
| 2. バイトコードマジックと独立バージョン | `VEROSCRIPT_BC_MAGIC`、`VEROSCRIPT_BC_VERSION`、`VEROSCRIPT_BYTECODE_LAYOUT` | 恒久固定マジック：`"VSBC"`（`0x43425356`）、バージョン：`0.5.1`（`{0, 5, 1}`）、レイアウト：`0xD5F91E6A8B704C32ull` | `VeroScript/Public/VeroScriptBytecode.h`、`VeroScript/Public/VeroScriptVersion.h`、`VeroScript/Public/VeroScriptBytecodeIO.h` | `VEROSCRIPT_BC_MAGIC` は `"VSBC"` に恒久固定。命令・直列化形式・コンパイル済み意味論の変更時は `VEROSCRIPT_BC_VERSION` のみを上げ、バイナリ配置変更時は `VEROSCRIPT_BYTECODE_LAYOUT` を更新します。旧 `.vsbc` キャッシュは自動無効化・再構築されます。 |
| 3. バイナリパッケージ形式 | `VEROSCRIPT_PACKAGE_MAGIC`、`VEROSCRIPT_PACKAGE_FORMAT_MAJOR`、`VEROSCRIPT_PACKAGE_FORMAT_MINOR` | 恒久固定マジック：`"VSPK"`（`0x4B505356`）、形式：`1.1` | `VeroScript/Public/VeroScriptPackage.h` | `VSPK` マジックは恒久固定。`.vslib`/`.vsapp` のコンテナ・メタデータ・意味論境界変更時にバージョンを更新（0.5.1 で `1.0` から `1.1` へ更新）。非互換パッケージは読み込み前に拒否されます。 |
| 4. C Interop ABI | `VS_INTEROP_ABI_VERSION` | `0x00000102`（ABI `0.1.2`） | `VeroScriptInterop/Public/VeroScriptInterop.h`（`VeroScriptInterop.def` および `VeroScriptInteropCHeaderTest.c` と 3 方向一致） | 公開 C ABI シンボル・呼出規約・構造体配置・列挙値変更時のみ更新。0.5.1 では据え置き、言語配布物は `verify_bound_interop` で同一ビルド結合を検証します。 |
| 5. Core 自動ハッシュ契約 | `VEROSCRIPT_JIT_PUBLIC_ABI`、`VEROSCRIPT_CORE_IMPLEMENTATION_ID`、`VEROSCRIPT_NATIVE_EXTENSION_CONTRACT` | ビルド時自動計算 SHA-256 ハッシュ | `VeroScript/CMakeLists.txt` -> `Generated/VeroScriptJitBuild.h` | 自動計算（手動編集禁止）。対象ヘッダー・実装の変更時に自動再計算され、Core・VM・AsmJit・ネイティブ拡張の同一ビルド整合性を保証します。 |
| 6. Application / Runtime / Build / パッケージロックマニフェスト | `veroscript-app.json`、`veroscript-app.files.json`、`veroscript-runtime.json`、`veroscript-build.json`、`veroscript-lock.json`、`PackageManagerCapabilityVersion`、`.vsbc.proof` | App/AppFiles/Runtime/Build：`"0.1.1"`、Package/Lock/InstallState/Deployment：`"0.2.1"`、Project/Component/Registry：`"0.1.1"`、機能バージョン：`"0.5.1"`、キャッシュ証明：`"vs-env-proof-v1"` | `VeroScriptApplication/Resources/Schemas/*.schema.json`、`VeroScriptBuild/Resources/Schemas/veroscript-build.schema.json`、`VeroScriptPackageManager/Public/VeroScriptPackageContracts.h`、`VeroScriptPackageManager/Resources/Schemas/*.schema.json`、`Extensions/Language/Cpp/VeroScriptCpp/Private/VeroScriptEngineInternal.cpp` | スキーマ・ロック・プロビジョニング規則の非互換変更時に `formatVersion` または証明タグを更新。後方互換な任意フィールドは現行形式を維持し機能を明示宣言します。 |

## 検証規則

1. `VEROSCRIPT_BC_MAGIC` は `"VSBC"`（`0x43425356`）に恒久固定し、別マジックを導入しないこと。
2. 非互換な形式境界は旧・新リーダー双方の双方向拒否と `.vsbc` 起動キャッシュの自動再構築で検証すること。
3. 契約変更時は `python -m unittest discover -s Resources/Tools/Packaging/tests -p "test_veroscript_version_contracts.py"` を実行すること。

<!-- docs-navigation -->

---

[開発者文書](index.md)

言語: [en-US](../en-US/version-contracts.md) · [fr-FR](../fr-FR/version-contracts.md) · [ja-JP](version-contracts.md) · [ko-KR](../ko-KR/version-contracts.md) · [zh-CN](../zh-CN/version-contracts.md) · [zh-TW](../zh-TW/version-contracts.md)
