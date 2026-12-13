# Maintaining VeroScript Java

`Extensions/Language/Java` owns the desktop Java JNI runtime bridge (`VeroScriptJava`), Java source tools (`VeroScriptJavaFrontend`, `VeroScriptJavaBindGen`, `VeroScriptJavaTranspiler`), and the Core-native AOT emitter (`VeroScriptJavaAot`).

## Module Structure

- **`VeroScriptJava`**: Shared JNI native bridge library + common Java runtime JAR (`veroscript-java-<version>.jar`, `--release 17`, `org.veroscript.*`) and platform native classifier JARs.
- **`VeroScriptJavaFrontend`**, **`VeroScriptJavaBindGen`**, **`VeroScriptJavaTranspiler`**: Pure Java 17 source analysis, binding catalog/JNI helper generation, and transpilation modules packaged together with `org.veroscript.tools.JavaTools` into `veroscript-java-tools-<version>.jar` (zero external Java dependencies).
- **`VeroScriptJavaAot`**: Native `VeroScriptJavaAotGenerate` executable built against `VeroScriptCppAot` (`VeroScriptCppCoreAot.h`), paired at runtime with `org.veroscript.AotProgram`.

## JNI Bridge & ABI Validation

- `VeroScriptJava` links against the shared `VeroScriptInterop` C ABI (`0x00000102`, `VEROSCRIPT_INTEROP_STATIC=OFF`) and validates exact ABI, runtime version, and bridge contract compatibility before creating any `Session`.
- `NativeLoader` verifies `META-INF/veroscript/sdk.properties` against the classifier JAR's `native.properties` (`schemaVersion`, `version`, `sourceIdentity`, `interopAbi`, `bridgeAbi`, `jniContract`, `target`) and checks SHA-256 digests on extraction.

## Build, Cross-Build & Test

- Configure `Extensions/Language/Java/CMakeLists.txt` with CMake 3.25+, C++17, JDK 17+ (`JAVA_HOME` / `FindJNI` + `FindJava`), and the matching Core + Interop (`0x00000102`) targets.
- Bytecode compilation targets `--release 17` with `-parameters -proc:none -Xlint:all -Werror`.
- When cross-building `VeroScriptJavaAotGenerate`, set `-DVS_VEROSCRIPT_JAVA_CROSS_BUILD=ON` (and in standalone configurations, supply `VEROSCRIPT_JAVA_CPP_AOT_LIBRARY` and `VEROSCRIPT_JAVA_CPP_AOT_INCLUDE_DIR` pointing to the matching host `VeroScriptCppAot` build).
- Run the CTest suite with `-Xcheck:jni` enabled: `VeroScriptJavaToolsTests`, `VeroScriptJavaPlatformTests`, `VeroScriptJavaTests`, `VeroScriptJavaCompatibilityTests`, and `VeroScriptJavaAotTests`.

## Packaging & Release Inventory

- `Java` is registered in `LANGUAGE_DISTRIBUTIONS` (within the 48 registered businesses) and `MOBILE_EXCLUSIONS` in `Resources/Tools/Packaging/veroscript_products.py`.
- Stage desktop SDK and `VeroScriptJavaTools` archives via `Extensions/Language/Java/Resources/Tools/Packaging/package_java.py` and verify bound Interop metadata with `verify_bound_interop`.

---

<!-- locale-navigation -->

**English** · [Deutsch](../de-DE/index.md) · [Español](../es-ES/index.md) · [Français](../fr-FR/index.md) · [Italiano](../it-IT/index.md) · [日本語](../ja-JP/index.md) · [한국어](../ko-KR/index.md) · [Português](../pt-BR/index.md) · [Русский](../ru-RU/index.md) · [简体中文](../zh-CN/index.md) · [繁體中文](../zh-TW/index.md)
