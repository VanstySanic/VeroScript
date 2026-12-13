# 维护 VeroScript Java

`Extensions/Language/Java` 负责桌面 Java JNI 运行时桥接（`VeroScriptJava`）、Java 源码工具（`VeroScriptJavaFrontend`、`VeroScriptJavaBindGen`、`VeroScriptJavaTranspiler`）与 Core 原生 AOT 代码生成器（`VeroScriptJavaAot`）。

## 模块结构

- **`VeroScriptJava`**：共享 JNI 原生桥接库、通用 Java 运行时 JAR（`veroscript-java-<version>.jar`、`--release 17`、`org.veroscript.*`）及按平台划分的原生分类器 JAR。
- **`VeroScriptJavaFrontend`、`VeroScriptJavaBindGen`、`VeroScriptJavaTranspiler`**：纯 Java 17 源码分析、绑定目录与 JNI 注册辅助代码生成、转译模块，与 `org.veroscript.tools.JavaTools` 一并打包为 `veroscript-java-tools-<version>.jar`（无外部 Java 依赖）。
- **`VeroScriptJavaAot`**：基于 `VeroScriptCppAot`（`VeroScriptCppCoreAot.h`）构建的原生可执行文件 `VeroScriptJavaAotGenerate`，运行时与 `org.veroscript.AotProgram` 配合使用。

## JNI 桥接与 ABI 校验

- `VeroScriptJava` 链接共享 `VeroScriptInterop` C ABI（`0x00000102`，`VEROSCRIPT_INTEROP_STATIC=OFF`），在创建任何 `Session` 前校验精确的 ABI、运行时版本及 JNI 桥接契约。
- `NativeLoader` 会比对 `META-INF/veroscript/sdk.properties` 与原生分类器 JAR 中的 `native.properties`（`schemaVersion`、`version`、`sourceIdentity`、`interopAbi`、`bridgeAbi`、`jniContract`、`target`），并在解压时校验 SHA-256 摘要。

## 构建、交叉构建与测试

- 使用 CMake 3.25+、C++17、JDK 17+（`JAVA_HOME` / `FindJNI` + `FindJava`）以及匹配的 Core 与 Interop（`0x00000102`）目标配置 `Extensions/Language/Java/CMakeLists.txt`。
- Java 字节码编译固定使用 `--release 17 -parameters -proc:none -Xlint:all -Werror`。
- 交叉构建 `VeroScriptJavaAotGenerate` 时启用 `-DVS_VEROSCRIPT_JAVA_CROSS_BUILD=ON`（独立配置时还需提供配套宿主 `VeroScriptCppAot` 构建的 `VEROSCRIPT_JAVA_CPP_AOT_LIBRARY` 与 `VEROSCRIPT_JAVA_CPP_AOT_INCLUDE_DIR`）。
- 启用 `-Xcheck:jni` 运行 CTest：`VeroScriptJavaToolsTests`、`VeroScriptJavaPlatformTests`、`VeroScriptJavaTests`、`VeroScriptJavaCompatibilityTests` 与 `VeroScriptJavaAotTests`。

## 打包与发行登记

- `Java` 在 `Resources/Tools/Packaging/veroscript_products.py` 中登记于 `LANGUAGE_DISTRIBUTIONS`（全仓 48 项登记业务之一）与 `MOBILE_EXCLUSIONS`。
- 通过 `Extensions/Language/Java/Resources/Tools/Packaging/package_java.py` 生成桌面 SDK 与 `VeroScriptJavaTools` 归档，并通过 `verify_bound_interop` 核验绑定的 Interop 元数据。

---

<!-- locale-navigation -->

[English](../en-US/index.md) · [Deutsch](../de-DE/index.md) · [Español](../es-ES/index.md) · [Français](../fr-FR/index.md) · [Italiano](../it-IT/index.md) · [日本語](../ja-JP/index.md) · [한국어](../ko-KR/index.md) · [Português](../pt-BR/index.md) · [Русский](../ru-RU/index.md) · **简体中文** · [繁體中文](../zh-TW/index.md)
