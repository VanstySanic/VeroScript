# Java SDK

`VeroScriptJava` は、安定した VeroScript Interop C ABI（`0x00000102`、ABI 0.1.2）向けの公式デスクトップ Java アダプターです。JDK 17 以降（`--release 17`）を対象とし、JNI 経由でセッション、型付き値、ホストコールバック、パッケージ、リフレクション、および Core ネイティブ AOT 実行を Java ホストに提供します。

## 要件と対応ターゲット

- **Java**: JDK 17 以降（バイトコードターゲット `--release 17`）。
- **ネイティブ Interop**: 同一リリース・同一アーキテクチャの `VeroScriptInterop` と実行バックエンド（`VeroScriptBytecodeVm` および任意の `VeroScriptAsmJit`）を配置します。JNI ブリッジはセッション作成前に ABI バージョン（`0x00000102`）の完全一致を検証します。
- **対応デスクトップターゲット**: `win-x64`、`win-x86`、`win-arm64`、`linux-x64`、`linux-arm64`、`macos-x64`、`macos-arm64`。
- **モバイル境界**: デスクトップ Java SDK はモバイル配布には含まれません。Android では専用の [Android SDK](../../../../../../../Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Docs/User/ja-JP/index.md)（JNI AAR / Prefab）を使用してください。iOS には JVM ランタイムがありません。

## パッケージングとネイティブ読み込み

共通 JAR（`veroscript-java-<version>.jar`）と対象プラットフォームのネイティブ分類子 JAR をクラスパスに追加します。初回ロード時に `NativeLoader` は共通／ネイティブ間のメタデータ契約（`schemaVersion`、`version`、`sourceIdentity`、`interopAbi`、`bridgeAbi`、`jniContract`、`target`）と SHA-256 インベントリを検証し、ネイティブライブラリを `<java.io.tmpdir>/veroscript-java/native/<target>/<hash>` の永続キャッシュへ展開し、同梱の `stdlib` および `localization` アセットを `PATH` の変更なしで自動配置します。

カスタム配置やローカルビルドでは、JVM システムプロパティで自動展開を上書きできます。

- `-Dveroscript.native.directory=<dir>` — `<dir>` から `VeroScriptInterop` と `VeroScriptJava` を直接読み込みます。
- `-Dveroscript.stdlib.directory=<dir>` — 標準ライブラリの検索ディレクトリを明示指定します。

`org.veroscript.VeroScriptRuntime` はプロセス全体の識別・機能・ローカライズ API を提供します。

- **識別と ABI**: `ABI_VERSION`（`0x00000102`）、`abiVersion()`、`version()`、`sdkVersion()`、`platform()`、`standardLibraryDirectory()`。
- **機能照会**: `capabilities()`、`compileCapabilities()`、`supports(long mask)`。
- **ローカライズ**: `language()`、`language(String tag)`、`availableLanguagesJson()`、`translate(String message)`、`loadCatalogs(Path directory)`、`mergeCatalogs(Path directory, boolean overrideExisting)`。

## クイックスタート

```java
import org.veroscript.Bindings;
import org.veroscript.Configuration;
import org.veroscript.NativeType;
import org.veroscript.Session;
import org.veroscript.Value;
import org.veroscript.VeroScriptRuntime;

public final class QuickStart {
	public static void main(String[] args) {
		try (Session session = new Session(new Session.Options(System.out::println, System.err::println))) {
			session.configure(Configuration.builder()
				.backend(Configuration.Backend.VM)
				.build());
			session.register(new Bindings.Function("javaAnswer", NativeType.INT32,
				(context, output) -> output.setInt32(42)));
			session.loadSource("""
				import "core.vs";
				int main() {
					string text = "Hello from Java";
					print(text);
					return javaAnswer();
				}
				""", "main.vs").orThrow();

			int exitCode = session.run().orThrow().exitCode();
			System.out.println("Exit code: " + exitCode + " on " + VeroScriptRuntime.platform());

			try (Value payload = new Value(); Value variant = new Value()) {
				payload.setInt64(1L << 40);
				session.variant(variant, "int64", payload);
				try (Value result = variant.variantValue()) {
					System.out.println("Variant int64: " + result.getInt64());
				}
			}
		}
	}
}
```

## セッションのライフサイクル、スレッドモデル、パッケージ

- **明示的な解放**: `Session`、`Value`、`ScriptPackage`、`ApplicationServices`、`Callable`、`NativeService` は `AutoCloseable` を実装しています。必ず `try-with-resources` などで明示的に閉じてください。操作実行中に `Session` を閉じると `VeroScriptException`（`Status.BUSY`）を送出します。
- **プラットフォームスレッド固定**: `Session` は `Checks.platformThread()` によりプラットフォームスレッドを要求し、仮想スレッドでは `UnsupportedOperationException` を送出します。各 `Session` は生成元スレッドに専属し、別スレッドからの通常呼び出しは `VeroScriptException`（`Status.WRONG_THREAD`）になります。
- **スレッド安全なキャンセル**: 所有スレッドの実行中に別スレッドから安全に呼び出せるのは `session.requestCancellation()` のみです。
- **ホットリロード**: `session.hotReloadEnabled(true)` で有効化し、`session.reload()` で更新、`session.reloadStatus()` でトランザクション状態（`Session.ReloadState`: `NONE`、`REJECTED`、`PENDING`、`ROLLED_BACK`、`APPLIED`、`APPLIED_WITH_ERRORS`、`RESET_REQUIRED`）を参照します。
- **パッケージとアプリケーション**: `.vsapp` / `.vslib` には `ScriptPackage`（`session.loadPackage`、`session.reloadPackage`、`session.buildPackage`）を使用し、アプリケーション起動には `session.loadApplication(Path, ApplicationServices)` を使用します（`ApplicationServices` のオプション JSON に指定するパスは絶対パスにしてください）。

## ソースおよび AOT ツール（`VeroScriptJavaTools`）

ホスト向け `VeroScriptJavaTools` アーカイブ（`veroscript-java-tools-<version>.jar`、メインクラス `org.veroscript.tools.JavaTools`、外部 Java 依存なし）は次の 3 つの単独サブコマンド（および `--help` / `--version`）を提供します。1 回の実行につき 1 サブコマンドを指定し、`--classpath` で複数パスを渡す場合は Windows では `;`、Linux/macOS では `:` で区切ります。

```sh
# 1. frontend: Java 17 宣言を JSON 意味モデルへ解析
java -jar veroscript-java-tools-0.7.1.jar frontend --out build/model.json src/Example.java

# 2. bindgen: bindings.json と <name>.java を出力（--out <dir> は必須）
java -jar veroscript-java-tools-0.7.1.jar bindgen --out build/bindings --package com.example --name VeroScriptBindings src/Example.java

# 3. transpile: VeroScript ソースと <out>.map.json を出力
java -jar veroscript-java-tools-0.7.1.jar transpile --out build/example.vs --entry Example src/Example.java
```

- **`frontend`**（`--out path`、`--classpath paths`）: 対応する Java 17 宣言を解析し JSON 意味モデルを出力します。
- **`bindgen`**（`--out dir` 必須、`--classpath paths`、`--package name`、`--name name`）: `--out` ディレクトリに `bindings.json` と `<name>.java`（既定 `VeroScriptBindings`）の JNI 登録補助コードを出力します。
- **`transpile`**（`--out path`、`--classpath paths`、`--entry class`、`--host-types qualified,names`）: 対応する Java サブセットを VeroScript ソースへ変換します（`--out` 指定時は `<out>.map.json` も出力）。`String` 型コンテキストでの未対応 `null` 値（フィールド／ローカル初期化、配列要素、代入、三項演算子、引数、戻り値）は Java ソース位置付きの診断 `VSJT1001` でトランスパイル時に失敗し、スクリプトとソースマップ出力を抑止します（`new String[n]` も拒否、通常の `String` や null 許容クラス型は維持）。

### 3 ステップ Core ネイティブ Java AOT フロー

Core ネイティブ AOT は「ホスト生成」「ターゲットネイティブビルド」「Java ホスト読み込み」の 3 段階で構成されます。デスクトップ配布は共通 JAR（`veroscript-java-<version>.jar`）、ターゲット別ネイティブ classifier JAR（`veroscript-java-<version>-<target>.jar`）、およびホストネイティブ AOT ツールアーカイブ（`VeroScriptJavaAotGenerate`）を個別の検証済み成果物として提供します（`REL-06`）。

1. **ホストで AOT ソースを生成する**（出力ディレクトリは未作成であること）:

```sh
VeroScriptJavaAotGenerate main.vs --out build/aot-src
```

   `generated.cpp`、`bootstrap.cpp`、`program.vsbc`、`program.vsapp`、`aot.json`、`VeroScriptAotApplication.java`、`CMakeLists.txt` が生成されます。

2. **ターゲットツールチェーンと CMake でネイティブライブラリをビルドする**（一致する Core と Interop ABI `0x00000102` の SDK を使用）:

```sh
cmake -S build/aot-src -B build/aot-build -DCMAKE_PREFIX_PATH=/path/to/veroscript-sdk
cmake --build build/aot-build --config Release
```

   Windows では `VeroScriptJavaAotProgram.dll`、Linux では `libVeroScriptJavaAotProgram.so`、macOS では `libVeroScriptJavaAotProgram.dylib` が生成されます。

3. **Java ホストからネイティブライブラリと `program.vsapp` を読み込む**:

```java
import java.nio.file.Path;
import org.veroscript.AotProgram;
import org.veroscript.Session;
import org.veroscript.VeroScriptException;

public final class AotHost {
	public static void main(String[] args) {
		try (Session session = new Session()) {
			AotProgram.loadApplication(
				session,
				Path.of("build/aot-build/libVeroScriptJavaAotProgram.so"),
				Path.of("build/aot-src/program.vsapp")
			).orThrow();
			session.run().orThrow();
		} catch (VeroScriptException error) {
			System.err.println("AOT execution failed: " + error.getMessage());
		}
	}
}
```

## 関連ドキュメント

- [Interop SDK](../../../../../../../VeroScriptInterop/Resources/Docs/User/ja-JP/index.md)
- [言語アダプター](../../../../../../../Resources/Docs/User/ja-JP/toolchain/source-adapters.md#java)

---

<!-- locale-navigation -->

[English](../en-US/index.md) · [Deutsch](../de-DE/index.md) · [Español](../es-ES/index.md) · [Français](../fr-FR/index.md) · [Italiano](../it-IT/index.md) · **日本語** · [한국어](../ko-KR/index.md) · [Português](../pt-BR/index.md) · [Русский](../ru-RU/index.md) · [简体中文](../zh-CN/index.md) · [繁體中文](../zh-TW/index.md)
