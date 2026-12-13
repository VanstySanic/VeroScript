# Maintenance de VeroScript Java

`Extensions/Language/Java` contient le pont JNI de bureau (`VeroScriptJava`), les outils source (`VeroScriptJavaFrontend`, `VeroScriptJavaBindGen`, `VeroScriptJavaTranspiler`) et le générateur AOT natif Core (`VeroScriptJavaAot`).

## Structure des modules

- **`VeroScriptJava`** : Bibliothèque native JNI partagée, JAR commun (`veroscript-java-<version>.jar`, `--release 17`, `org.veroscript.*`) et JAR natifs classifiés par plateforme.
- **`VeroScriptJavaFrontend`**, **`VeroScriptJavaBindGen`**, **`VeroScriptJavaTranspiler`** : Modules Java 17 purs d’analyse source, de génération de catalogues de liaisons / aides JNI et de transpilation, regroupés avec `org.veroscript.tools.JavaTools` dans `veroscript-java-tools-<version>.jar` (sans dépendance Java externe).
- **`VeroScriptJavaAot`** : Exécutable natif `VeroScriptJavaAotGenerate` lié à `VeroScriptCppAot` (`VeroScriptCppCoreAot.h`), associé à l’exécution à `org.veroscript.AotProgram`.

## Pont JNI et validation ABI

- `VeroScriptJava` se lie à l’ABI C partagée `VeroScriptInterop` (`0x00000102`, `VEROSCRIPT_INTEROP_STATIC=OFF`) et vérifie la correspondance exacte de l’ABI, de la version d’exécution et du contrat JNI avant toute création de `Session`.
- `NativeLoader` compare `META-INF/veroscript/sdk.properties` au fichier `native.properties` du JAR classifié (`schemaVersion`, `version`, `sourceIdentity`, `interopAbi`, `bridgeAbi`, `jniContract`, `target`) et vérifie les empreintes SHA-256 à l’extraction.

## Construction, compilation croisée et tests

- Configurez `Extensions/Language/Java/CMakeLists.txt` avec CMake 3.25+, C++17, JDK 17+ (`JAVA_HOME` / `FindJNI` + `FindJava`) et les cibles Core + Interop (`0x00000102`) correspondantes.
- La compilation bytecode cible `--release 17` avec `-parameters -proc:none -Xlint:all -Werror`.
- Pour la compilation croisée de `VeroScriptJavaAotGenerate`, activez `-DVS_VEROSCRIPT_JAVA_CROSS_BUILD=ON` (et, en configuration autonome, renseignez `VEROSCRIPT_JAVA_CPP_AOT_LIBRARY` et `VEROSCRIPT_JAVA_CPP_AOT_INCLUDE_DIR` vers le build hôte `VeroScriptCppAot` correspondant).
- Exécutez la suite CTest avec `-Xcheck:jni` : `VeroScriptJavaToolsTests`, `VeroScriptJavaPlatformTests`, `VeroScriptJavaTests`, `VeroScriptJavaCompatibilityTests` et `VeroScriptJavaAotTests`.

## Empaquetage et inventaire de publication

- `Java` est enregistré dans `LANGUAGE_DISTRIBUTIONS` (parmi les 48 produits enregistrés) et `MOBILE_EXCLUSIONS` dans `Resources/Tools/Packaging/veroscript_products.py`.
- Préparez les archives SDK de bureau et `VeroScriptJavaTools` via `Extensions/Language/Java/Resources/Tools/Packaging/package_java.py` et vérifiez l’Interop lié avec `verify_bound_interop`.

---

<!-- locale-navigation -->

[English](../en-US/index.md) · [Deutsch](../de-DE/index.md) · [Español](../es-ES/index.md) · **Français** · [Italiano](../it-IT/index.md) · [日本語](../ja-JP/index.md) · [한국어](../ko-KR/index.md) · [Português](../pt-BR/index.md) · [Русский](../ru-RU/index.md) · [简体中文](../zh-CN/index.md) · [繁體中文](../zh-TW/index.md)
