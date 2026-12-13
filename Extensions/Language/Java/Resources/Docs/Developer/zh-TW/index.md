# 維護 VeroScript Java

`Extensions/Language/Java` 負責桌面 Java JNI 執行環境橋接（`VeroScriptJava`）、Java 原始碼工具（`VeroScriptJavaFrontend`、`VeroScriptJavaBindGen`、`VeroScriptJavaTranspiler`）與 Core 原生 AOT 程式碼產生器（`VeroScriptJavaAot`）。

## 模組結構

- **`VeroScriptJava`**：共用 JNI 原生橋接程式庫、共用 Java 執行階段 JAR（`veroscript-java-<version>.jar`、`--release 17`、`org.veroscript.*`）及依平台區分的原生分類器 JAR。
- **`VeroScriptJavaFrontend`、`VeroScriptJavaBindGen`、`VeroScriptJavaTranspiler`**：純 Java 17 原始碼分析、繫結目錄與 JNI 註冊輔助程式碼產生、轉譯模組，與 `org.veroscript.tools.JavaTools` 一同封裝為 `veroscript-java-tools-<version>.jar`（無外部 Java 相依）。
- **`VeroScriptJavaAot`**：以 `VeroScriptCppAot`（`VeroScriptCppCoreAot.h`）建置的原生執行檔 `VeroScriptJavaAotGenerate`，執行階段搭配 `org.veroscript.AotProgram` 使用。

## JNI 橋接與 ABI 校驗

- `VeroScriptJava` 連結共用 `VeroScriptInterop` C ABI（`0x00000102`，`VEROSCRIPT_INTEROP_STATIC=OFF`），在建立任何 `Session` 前驗證精確的 ABI、執行階段版本與 JNI 橋接契約。
- `NativeLoader` 會核對 `META-INF/veroscript/sdk.properties` 與原生分類器 JAR 中的 `native.properties`（`schemaVersion`、`version`、`sourceIdentity`、`interopAbi`、`bridgeAbi`、`jniContract`、`target`），並於解壓時驗證 SHA-256 摘要。

## 建置、交叉建置與測試

- 使用 CMake 3.25+、C++17、JDK 17+（`JAVA_HOME` / `FindJNI` + `FindJava`）以及對應的 Core 與 Interop（`0x00000102`）目標設定 `Extensions/Language/Java/CMakeLists.txt`。
- Java 位元組碼編譯固定使用 `--release 17 -parameters -proc:none -Xlint:all -Werror`。
- 交叉建置 `VeroScriptJavaAotGenerate` 時請啟用 `-DVS_VEROSCRIPT_JAVA_CROSS_BUILD=ON`（獨立設定時另需提供相符宿主 `VeroScriptCppAot` 建置的 `VEROSCRIPT_JAVA_CPP_AOT_LIBRARY` 與 `VEROSCRIPT_JAVA_CPP_AOT_INCLUDE_DIR`）。
- 啟用 `-Xcheck:jni` 執行 CTest：`VeroScriptJavaToolsTests`、`VeroScriptJavaPlatformTests`、`VeroScriptJavaTests`、`VeroScriptJavaCompatibilityTests` 與 `VeroScriptJavaAotTests`。

## 打包與發行登記

- `Java` 在 `Resources/Tools/Packaging/veroscript_products.py` 中登記於 `LANGUAGE_DISTRIBUTIONS`（全倉 48 項登記業務之一）與 `MOBILE_EXCLUSIONS`。
- 透過 `Extensions/Language/Java/Resources/Tools/Packaging/package_java.py` 產生桌面 SDK 與 `VeroScriptJavaTools` 封存檔，並以 `verify_bound_interop` 核驗繫結的 Interop 中繼資料。

---

<!-- locale-navigation -->

[English](../en-US/index.md) · [Deutsch](../de-DE/index.md) · [Español](../es-ES/index.md) · [Français](../fr-FR/index.md) · [Italiano](../it-IT/index.md) · [日本語](../ja-JP/index.md) · [한국어](../ko-KR/index.md) · [Português](../pt-BR/index.md) · [Русский](../ru-RU/index.md) · [简体中文](../zh-CN/index.md) · **繁體中文**
