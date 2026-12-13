# コアのビルドとランタイム asset

[交換可能な VM バックエンド](vm-backends.md)

## ビルドターゲット

[交換可能な VM バックエンド](vm-backends.md#vm-provider-assembly) を参照してください。

## ランタイム asset

このターゲットは `VeroScriptRuntimeAssets` に依存します。共通の `Resources/Tools/CMake/VeroScriptLocalization.cmake` 配置プロファイルを使い、古い JSON カタログを削除し、変更されたカタログと標準ライブラリのファイルを実行時の出力ディレクトリにコピーします。個別のテストターゲットにもこの依存関係が適用され、現在のソースに対応するカタログを使います。

ローダーは `VERO_LOCALIZATION_DIR`、続いて配置先とソースリポジトリのルートを検索します。正確な順序は[診断のローカライズ](localization-and-resources.md)を参照してください。有効なツリーには `en-US` の基準、修飾された正規 BCP 47 カルチャディレクトリ、一意のメッセージ ID が必要です。翻訳ファイルとキーは英語の部分集合でもよく、不足分は英語を使います。モジュールと標準ライブラリは既存 ID を上書きせずに有効なカタログをマージできます。使用可能な言語は読み込み済みリソースから検索します。

## バイナリ互換性

bytecode と package の互換性は asmjit の有無から独立しています。optional backend は公開済み runtime asset、diagnostic、module format の契約を変えてはなりません。

## ビルド基盤とソースカタログの追加

独立リポジトリの補助ツールは `Resources/Tools/CMake` にあります。ルートからは `Script/` を付けずに参照します。 公開 locale API の `InitializeModuleFromEnvironment` は、検出したソースモジュールからの相対パスを受け取ります。例は `VeroScriptTooling` と `Extensions/Language/Cpp/VeroScriptCpp` です。コアがソースカタログを選んだ場合だけ、既存 ID を上書きせず追加します。明示的なカタログ置換でこの検索状態は消去されます。`VeroScriptLocaleSourceTests` はモジュール名変更後の検出と追加を確認します。

- [ローカライズ資源と配布](localization-and-resources.md)

<a id="source-core-sdk-selection"></a>

## アダプターをソースからビルドする際の Core SDK の選択

Json と Network 系モジュールはスクリプトバインディングに `vs_select_source_core` を使います。Image、Font、Stb、FontBackend、Gui、RmlUi の Core 連携でも同じヘルパーを使います。明示的な要件がない場合、`VeroScriptVersion.h` に記載されたネイティブバージョンが最低要件です。既存の Core ターゲットを先に確認し、なければ SDK に記録されたネイティブバージョンに基づいてインストール済み SDK を検索します。

Json、Network、Http、WebSocket、P2P、Boost、Curl、DataChannel のバインディングをソースからビルドする際、`VEROSCRIPT_<MODULE>_CORE_REQUIREMENT` が未設定または空の場合は `VeroScriptVersion.h` にあるネイティブ Core バージョン（このソースでは `0.7.1`）と完全に一致する必要があります。個別の開発ビルドでは、`VEROSCRIPT_JSON_CORE_REQUIREMENT` のようにモジュール名を大文字で指定し、完全一致（`0.7.1`）、下限（`>=0.7.1`）、範囲（`>=0.7.1 <0.8.0`）を選べます。上限のバージョンは含みません。キャッシュ値を削除するか空にすると既定の完全一致に戻ります。選んだ Core ターゲットはネイティブ契約と実装の識別情報を提供する必要があります。

インストール済み Bindings のエクスポートは、選んだ Core SDK の製品バージョンを固定します。Json と Network 系のエクスポートでは、Core 実装の識別情報も確認します。GUI スクリプトは、その Core でビルドした C++ Runtime SDK も使用し、その SDK 自体の製品バージョンを記録します。互換動的パッケージの実行時の再利用は、`requires.core`、対象 ABI、依存関係を別途照合します。公式のインストール可能モジュールは、`requires.core` にリリースの Core バージョンを完全一致で指定し、対応する Core ビルドを `target.coreBuild` に固定します。

<!-- docs-navigation -->

---

[開発者文書](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/ja-JP/index.md)

言語: [en-US](../en-US/build-and-assets.md) · [de-DE](../de-DE/build-and-assets.md) · [es-ES](../es-ES/build-and-assets.md) · [fr-FR](../fr-FR/build-and-assets.md) · [it-IT](../it-IT/build-and-assets.md) · [ja-JP](build-and-assets.md) · [ko-KR](../ko-KR/build-and-assets.md) · [pt-BR](../pt-BR/build-and-assets.md) · [ru-RU](../ru-RU/build-and-assets.md) · [zh-CN](../zh-CN/build-and-assets.md) · [zh-TW](../zh-TW/build-and-assets.md)
