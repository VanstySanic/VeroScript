# ライブラリとアプリを作る

前提はBuild/Application対応CLI、書込可能領域、配布hello例です。script内容だけを使い、nativeproviderやnetworkserviceは不要です。

`/absolute/hello` は環境の絶対パスに置き換え、Windows なら `C:/work/hello` などを使用します。

1. マニフェストへのリンクから `hello` サンプルを見つけます。選んだ書き込み可能な絶対パスにディレクトリ全体をコピーし、`src` と `package` を保持します。計画を確認してから、`release` プロファイルで `application` ターゲットをビルドします。依存ライブラリも自動でビルドされます。

   [veroscript-build.json](../../../../../VeroScriptBuild/Resources/Examples/hello/veroscript-build.json)

```sh
veroscript build --path /absolute/hello --profile release --target application --plan --json
veroscript build --path /absolute/hello --profile release --target application
veroscript /absolute/hello/dist/release/portable/application/sample.vsapp
```

2. planはcustomstepを実行せず依存graphを示します。成功時dist/release/portable/application/sample.vsappとlibraryを生成し、実行はresult: 42、終了0です。plan/build失敗は修正し、生成だけで実行成功としません。

3. libraryのanswerを43へ変え、新planで再buildしてresult: 43を確認します。生成containerは編集せずsourceと設定を入力に保ちます。

[Build](../../../../../VeroScriptBuild/Resources/Docs/User/ja-JP/index.md) · [Application](../../../../../VeroScriptApplication/Resources/Docs/User/ja-JP/index.md)

## 入力ファイル

- [veroscript-build.json](../../../../../VeroScriptBuild/Resources/Examples/hello/veroscript-build.json)
- [src/main.vs](../../../../../VeroScriptBuild/Resources/Examples/hello/src/main.vs)
- [src/library.vs](../../../../../VeroScriptBuild/Resources/Examples/hello/src/library.vs)
- [package/veroscript-package.json](../../../../../VeroScriptBuild/Resources/Examples/hello/package/veroscript-package.json)
- [package/scripts/library.vs](../../../../../VeroScriptBuild/Resources/Examples/hello/package/scripts/library.vs)

## ロック済み外部依存のチュートリアル

初回起動時にロック済みマニフェストから外部依存を導入するデスクトップアプリを構築するには、次の手順を実行します。

1. `veroscript-build.json` で非 portable の具体ターゲット（`"platform": "host"`）を指定し、プロジェクトルートに `veroscript-project.json` と `veroscript.lock` を配置して、`"environment": {"mode": "external", "provision": "locked"}` の bundle ターゲットを追加します。
2. バンドルをビルドします（`veroscript build --path /absolute/project`）。
3. 初回起動前の読み取り専用確認（`--check` / `--no-install` は `--application-data-root` を作成せず非 0 で終了）、初回起動、ウォーム起動、および純消費 Runtime 向け手動エクスポートを実行します。

```sh
veroscript-runtime --check --offline --application-data-root /absolute/data-root /absolute/ext-locked.vsapp
veroscript-runtime --offline --application-data-root /absolute/data-root /absolute/ext-locked.vsapp -- arg1
veroscript-runtime --offline --no-install --application-data-root /absolute/data-root /absolute/ext-locked.vsapp -- arg1
veroscript-runtime --check --offline --application-data-root /absolute/data-root /absolute/ext-locked.vsapp

# 純消費 Runtime 向けの手動エクスポート:
veroscript-runtime --export-dependencies /absolute/export-dir /absolute/ext-locked.vsapp
veroscript install --path /absolute/export-dir --locked --offline
veroscript-runtime --path /absolute/export-dir /absolute/ext-locked.vsapp -- arg1
```

期待される結果: 最初の `--check` は `/absolute/data-root` を作成せずに非 0 で終了し、初回起動でロック済み環境が導入され、ウォーム起動と 2 回目の `--check` は再導入なしで成功します。`--export-dependencies` は `veroscript-project.json` と `veroscript.lock` を書き出します。

<!-- docs-navigation -->

---

[チュートリアル](../index.md)

言語: [en-US](../../en-US/toolchain/23-application-build.md) · [de-DE](../../de-DE/toolchain/23-application-build.md) · [es-ES](../../es-ES/toolchain/23-application-build.md) · [fr-FR](../../fr-FR/toolchain/23-application-build.md) · [it-IT](../../it-IT/toolchain/23-application-build.md) · [ja-JP](23-application-build.md) · [ko-KR](../../ko-KR/toolchain/23-application-build.md) · [pt-BR](../../pt-BR/toolchain/23-application-build.md) · [ru-RU](../../ru-RU/toolchain/23-application-build.md) · [zh-CN](../../zh-CN/toolchain/23-application-build.md) · [zh-TW](../../zh-TW/toolchain/23-application-build.md)
