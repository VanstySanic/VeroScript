# VeroScript Java の保守

`Extensions/Language/Java` は、デスクトップ Java JNI ブリッジ（`VeroScriptJava`）、ソースツール（`VeroScriptJavaFrontend`、`VeroScriptJavaBindGen`、`VeroScriptJavaTranspiler`）、および Core ネイティブ AOT エミッター（`VeroScriptJavaAot`）を管理します。

## モジュール構成

- **`VeroScriptJava`**: 共有 JNI ネイティブライブラリ、共通 Java ランタイム JAR（`veroscript-java-<version>.jar`、`--release 17`、`org.veroscript.*`）、およびプラットフォーム別ネイティブ分類子 JAR。
- **`VeroScriptJavaFrontend`、`VeroScriptJavaBindGen`、`VeroScriptJavaTranspiler`**: 純粋 Java 17 のソース解析・バインディングカタログ／JNI 補助生成・トランスパイルモジュール。`org.veroscript.tools.JavaTools` とともに `veroscript-java-tools-<version>.jar` にまとめられます（外部 Java 依存なし）。
- **`VeroScriptJavaAot`**: `VeroScriptCppAot`（`VeroScriptCppCoreAot.h`）に対してビルドされるネイティブ実行ファイル `VeroScriptJavaAotGenerate`。実行時は `org.veroscript.AotProgram` と連携します。

## JNI ブリッジと ABI 検証

- `VeroScriptJava` は共有 `VeroScriptInterop` C ABI（`0x00000102`、`VEROSCRIPT_INTEROP_STATIC=OFF`）へリンクし、`Session` 作成前に ABI・ランタイムバージョン・JNI 契約の完全一致を検証します。
- `NativeLoader` は `META-INF/veroscript/sdk.properties` と分類子 JAR の `native.properties`（`schemaVersion`、`version`、`sourceIdentity`、`interopAbi`、`bridgeAbi`、`jniContract`、`target`）を照合し、展開時に SHA-256 ダイジェストを検証します。

## ビルド、クロスビルド、テスト

- CMake 3.25+、C++17、JDK 17+（`JAVA_HOME` / `FindJNI` + `FindJava`）、および対応する Core + Interop（`0x00000102`）ターゲットを用いて `Extensions/Language/Java/CMakeLists.txt` を構成します。
- バイトコードのコンパイルは `--release 17 -parameters -proc:none -Xlint:all -Werror` を使用します。
- `VeroScriptJavaAotGenerate` をクロスビルドする場合は `-DVS_VEROSCRIPT_JAVA_CROSS_BUILD=ON` を指定します（スタンドアロン構成では対応するホストビルドの `VEROSCRIPT_JAVA_CPP_AOT_LIBRARY` および `VEROSCRIPT_JAVA_CPP_AOT_INCLUDE_DIR` も指定します）。
- `-Xcheck:jni` を有効にして `VeroScriptJavaToolsTests`、`VeroScriptJavaPlatformTests`、`VeroScriptJavaTests`、`VeroScriptJavaCompatibilityTests`、`VeroScriptJavaAotTests` を実行します。

## パッケージングとリリース登録

- `Java` は `Resources/Tools/Packaging/veroscript_products.py` の `LANGUAGE_DISTRIBUTIONS`（全 48 登録プロダクトの一部）および `MOBILE_EXCLUSIONS` に登録されています。
- `Extensions/Language/Java/Resources/Tools/Packaging/package_java.py` でデスクトップ SDK と `VeroScriptJavaTools` アーカイブを生成し、`verify_bound_interop` でバインド済み Interop メタデータを検証します。

---

<!-- locale-navigation -->

[English](../en-US/index.md) · [Deutsch](../de-DE/index.md) · [Español](../es-ES/index.md) · [Français](../fr-FR/index.md) · [Italiano](../it-IT/index.md) · **日本語** · [한국어](../ko-KR/index.md) · [Português](../pt-BR/index.md) · [Русский](../ru-RU/index.md) · [简体中文](../zh-CN/index.md) · [繁體中文](../zh-TW/index.md)
