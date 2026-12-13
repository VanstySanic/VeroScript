# Manutenzione di VeroScript Java

`Extensions/Language/Java` gestisce il bridge JNI di runtime per desktop (`VeroScriptJava`), gli strumenti per il codice sorgente Java (`VeroScriptJavaFrontend`, `VeroScriptJavaBindGen`, `VeroScriptJavaTranspiler`) e il generatore AOT nativo Core (`VeroScriptJavaAot`).

## Struttura dei moduli

- **`VeroScriptJava`**: libreria nativa condivisa JNI + JAR comune di runtime Java (`veroscript-java-<version>.jar`, `--release 17`, `org.veroscript.*`) e JAR nativi con classificatore di piattaforma.
- **`VeroScriptJavaFrontend`**, **`VeroScriptJavaBindGen`**, **`VeroScriptJavaTranspiler`**: moduli puramente Java 17 per analisi del codice sorgente, generazione di cataloghi di binding e helper JNI, e transpilazione, impacchettati insieme a `org.veroscript.tools.JavaTools` in `veroscript-java-tools-<version>.jar` (zero dipendenze Java esterne).
- **`VeroScriptJavaAot`**: eseguibile nativo `VeroScriptJavaAotGenerate` compilato rispetto a `VeroScriptCppAot` (`VeroScriptCppCoreAot.h`), abbinato a runtime a `org.veroscript.AotProgram`.

## Bridge JNI e validazione ABI

- `VeroScriptJava` si collega all'ABI C condivisa `VeroScriptInterop` (`0x00000102`, `VEROSCRIPT_INTEROP_STATIC=OFF`) e verifica la compatibilità esatta di ABI, versione di runtime e contratto del bridge prima di creare qualsiasi `Session`.
- `NativeLoader` verifica `META-INF/veroscript/sdk.properties` rispetto al file `native.properties` del JAR classificato (`schemaVersion`, `version`, `sourceIdentity`, `interopAbi`, `bridgeAbi`, `jniContract`, `target`) e controlla i digest SHA-256 durante l'estrazione.

## Compilazione, cross-compilazione e test

- Configurare `Extensions/Language/Java/CMakeLists.txt` con CMake 3.25+, C++17, JDK 17+ (`JAVA_HOME` / `FindJNI` + `FindJava`) e i target Core + Interop (`0x00000102`) corrispondenti.
- La compilazione del bytecode usa come target `--release 17` con `-parameters -proc:none -Xlint:all -Werror`.
- Quando si esegue la cross-compilazione di `VeroScriptJavaAotGenerate`, impostare `-DVS_VEROSCRIPT_JAVA_CROSS_BUILD=ON` (e, nelle configurazioni autonome, fornire `VEROSCRIPT_JAVA_CPP_AOT_LIBRARY` e `VEROSCRIPT_JAVA_CPP_AOT_INCLUDE_DIR` che puntano alla build host `VeroScriptCppAot` corrispondente).
- Eseguire la suite CTest con `-Xcheck:jni` abilitato: `VeroScriptJavaToolsTests`, `VeroScriptJavaPlatformTests`, `VeroScriptJavaTests`, `VeroScriptJavaCompatibilityTests` e `VeroScriptJavaAotTests`.

## Impacchettamento e inventario di rilascio

- `Java` è registrato in `LANGUAGE_DISTRIBUTIONS` (tra i 48 prodotti registrati) e in `MOBILE_EXCLUSIONS` in `Resources/Tools/Packaging/veroscript_products.py`.
- Preparare gli archivi dell'SDK desktop e di `VeroScriptJavaTools` tramite `Extensions/Language/Java/Resources/Tools/Packaging/package_java.py` e verificare i metadati Interop associati con `verify_bound_interop`.

---

<!-- locale-navigation -->

[English](../en-US/index.md) · [Deutsch](../de-DE/index.md) · [Español](../es-ES/index.md) · [Français](../fr-FR/index.md) · **Italiano** · [日本語](../ja-JP/index.md) · [한국어](../ko-KR/index.md) · [Português](../pt-BR/index.md) · [Русский](../ru-RU/index.md) · [简体中文](../zh-CN/index.md) · [繁體中文](../zh-TW/index.md)
