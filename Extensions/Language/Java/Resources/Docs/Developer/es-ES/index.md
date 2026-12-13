# Mantenimiento de VeroScript Java

`Extensions/Language/Java` contiene el puente de ejecución JNI para Java de escritorio (`VeroScriptJava`), las herramientas de código fuente de Java (`VeroScriptJavaFrontend`, `VeroScriptJavaBindGen`, `VeroScriptJavaTranspiler`) y el emisor AOT nativo de Core (`VeroScriptJavaAot`).

## Estructura de módulos

- **`VeroScriptJava`**: Biblioteca compartida de puente nativo JNI + JAR común del entorno de ejecución de Java (`veroscript-java-<version>.jar`, `--release 17`, `org.veroscript.*`) y JARs nativos por clasificador de plataforma.
- **`VeroScriptJavaFrontend`**, **`VeroScriptJavaBindGen`**, **`VeroScriptJavaTranspiler`**: Módulos en Java 17 puro para análisis de código fuente, generación del catálogo de bindings y utilidades JNI, y transpilación, empaquetados junto con `org.veroscript.tools.JavaTools` en `veroscript-java-tools-<version>.jar` (sin dependencias externas de Java).
- **`VeroScriptJavaAot`**: Ejecutable nativo `VeroScriptJavaAotGenerate` compilado contra `VeroScriptCppAot` (`VeroScriptCppCoreAot.h`), emparejado en tiempo de ejecución con `org.veroscript.AotProgram`.

## Puente JNI y validación de ABI

- `VeroScriptJava` enlaza con la ABI C compartida de `VeroScriptInterop` (`0x00000102`, `VEROSCRIPT_INTEROP_STATIC=OFF`) y valida la compatibilidad exacta de ABI, versión del entorno de ejecución y contrato del puente antes de crear cualquier `Session`.
- `NativeLoader` verifica `META-INF/veroscript/sdk.properties` frente al archivo `native.properties` del JAR clasificador (`schemaVersion`, `version`, `sourceIdentity`, `interopAbi`, `bridgeAbi`, `jniContract`, `target`) y comprueba los resúmenes SHA-256 al extraer.

## Compilación, compilación cruzada y pruebas

- Configura `Extensions/Language/Java/CMakeLists.txt` con CMake 3.25+, C++17, JDK 17+ (`JAVA_HOME` / `FindJNI` + `FindJava`) y los objetivos correspondientes de Core + Interop (`0x00000102`).
- La compilación de bytecode apunta a `--release 17` con `-parameters -proc:none -Xlint:all -Werror`.
- Al realizar una compilación cruzada de `VeroScriptJavaAotGenerate`, establece `-DVS_VEROSCRIPT_JAVA_CROSS_BUILD=ON` (y en configuraciones independientes, proporciona `VEROSCRIPT_JAVA_CPP_AOT_LIBRARY` y `VEROSCRIPT_JAVA_CPP_AOT_INCLUDE_DIR` apuntando a la compilación `VeroScriptCppAot` del host correspondiente).
- Ejecuta la suite CTest con `-Xcheck:jni` habilitado: `VeroScriptJavaToolsTests`, `VeroScriptJavaPlatformTests`, `VeroScriptJavaTests`, `VeroScriptJavaCompatibilityTests` y `VeroScriptJavaAotTests`.

## Empaquetado e inventario de publicación

- `Java` está registrado en `LANGUAGE_DISTRIBUTIONS` (dentro de las 48 unidades registradas) y en `MOBILE_EXCLUSIONS` en `Resources/Tools/Packaging/veroscript_products.py`.
- Prepara los archivos del SDK de escritorio y de `VeroScriptJavaTools` mediante `Extensions/Language/Java/Resources/Tools/Packaging/package_java.py` y verifica los metadatos de Interop enlazados con `verify_bound_interop`.

---

<!-- locale-navigation -->

[English](../en-US/index.md) · [Deutsch](../de-DE/index.md) · **Español** · [Français](../fr-FR/index.md) · [Italiano](../it-IT/index.md) · [日本語](../ja-JP/index.md) · [한국어](../ko-KR/index.md) · [Português](../pt-BR/index.md) · [Русский](../ru-RU/index.md) · [简体中文](../zh-CN/index.md) · [繁體中文](../zh-TW/index.md)
