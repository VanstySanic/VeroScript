# Wartung von VeroScript Java

`Extensions/Language/Java` verantwortet die Desktop-Java-JNI-Laufzeitbrücke (`VeroScriptJava`), Java-Quellcode-Werkzeuge (`VeroScriptJavaFrontend`, `VeroScriptJavaBindGen`, `VeroScriptJavaTranspiler`) sowie den Core-nativen AOT-Emitter (`VeroScriptJavaAot`).

## Modulstruktur

- **`VeroScriptJava`**: Gemeinsame native JNI-Brückenbibliothek + allgemeines Java-Laufzeit-JAR (`veroscript-java-<version>.jar`, `--release 17`, `org.veroscript.*`) sowie plattformspezifische native Classifier-JARs.
- **`VeroScriptJavaFrontend`**, **`VeroScriptJavaBindGen`**, **`VeroScriptJavaTranspiler`**: Reine Java-17-Module für Quellanalyse, Generierung von Bindungskatalogen/JNI-Helfern und Transpilierung, gemeinsam mit `org.veroscript.tools.JavaTools` paketiert in `veroscript-java-tools-<version>.jar` (keine externen Java-Abhängigkeiten).
- **`VeroScriptJavaAot`**: Native ausführbare Datei `VeroScriptJavaAotGenerate`, gebaut gegen `VeroScriptCppAot` (`VeroScriptCppCoreAot.h`), zur Laufzeit gekoppelt mit `org.veroscript.AotProgram`.

## JNI-Brücke & ABI-Validierung

- `VeroScriptJava` linkt gegen die gemeinsame `VeroScriptInterop`-C-ABI (`0x00000102`, `VEROSCRIPT_INTEROP_STATIC=OFF`) und validiert vor dem Erstellen einer `Session` die exakte Kompatibilität von ABI, Laufzeitversion und Brückenvertrag.
- `NativeLoader` prüft `META-INF/veroscript/sdk.properties` gegen `native.properties` des Classifier-JARs (`schemaVersion`, `version`, `sourceIdentity`, `interopAbi`, `bridgeAbi`, `jniContract`, `target`) und verifiziert beim Entpacken die SHA-256-Prüfsummen.

## Build, Cross-Build & Test

- Konfigurieren Sie `Extensions/Language/Java/CMakeLists.txt` mit CMake 3.25+, C++17, JDK 17+ (`JAVA_HOME` / `FindJNI` + `FindJava`) sowie den passenden Core- + Interop-Zielen (`0x00000102`).
- Die Bytecode-Kompilierung zielt auf `--release 17` mit `-parameters -proc:none -Xlint:all -Werror`.
- Setzen Sie beim Cross-Build von `VeroScriptJavaAotGenerate` `-DVS_VEROSCRIPT_JAVA_CROSS_BUILD=ON` (und geben Sie in eigenständigen Konfigurationen `VEROSCRIPT_JAVA_CPP_AOT_LIBRARY` und `VEROSCRIPT_JAVA_CPP_AOT_INCLUDE_DIR` an, die auf den passenden Host-Build von `VeroScriptCppAot` zeigen).
- Führen Sie die CTest-Suite mit aktiviertem `-Xcheck:jni` aus: `VeroScriptJavaToolsTests`, `VeroScriptJavaPlatformTests`, `VeroScriptJavaTests`, `VeroScriptJavaCompatibilityTests` und `VeroScriptJavaAotTests`.

## Paketierung & Release-Inventar

- `Java` ist in `LANGUAGE_DISTRIBUTIONS` (innerhalb der 48 registrierten Geschäftsbereiche) und in `MOBILE_EXCLUSIONS` in `Resources/Tools/Packaging/veroscript_products.py` registriert.
- Stellen Sie das Desktop-SDK und die `VeroScriptJavaTools`-Archive über `Extensions/Language/Java/Resources/Tools/Packaging/package_java.py` bereit und prüfen Sie gebundene Interop-Metadaten mit `verify_bound_interop`.

---

<!-- locale-navigation -->

[English](../en-US/index.md) · **Deutsch** · [Español](../es-ES/index.md) · [Français](../fr-FR/index.md) · [Italiano](../it-IT/index.md) · [日本語](../ja-JP/index.md) · [한국어](../ko-KR/index.md) · [Português](../pt-BR/index.md) · [Русский](../ru-RU/index.md) · [简体中文](../zh-CN/index.md) · [繁體中文](../zh-TW/index.md)
