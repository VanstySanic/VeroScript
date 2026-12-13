# Manutenção do VeroScript Java

`Extensions/Language/Java` é responsável pela ponte de tempo de execução JNI para Java em desktop (`VeroScriptJava`), pelas ferramentas de código-fonte Java (`VeroScriptJavaFrontend`, `VeroScriptJavaBindGen`, `VeroScriptJavaTranspiler`) e pelo emissor AOT nativo do Core (`VeroScriptJavaAot`).

## Estrutura do módulo

- **`VeroScriptJava`**: biblioteca nativa compartilhada de ponte JNI + JAR comum de tempo de execução Java (`veroscript-java-<version>.jar`, `--release 17`, `org.veroscript.*`) e JARs nativos com classificador de plataforma.
- **`VeroScriptJavaFrontend`**, **`VeroScriptJavaBindGen`**, **`VeroScriptJavaTranspiler`**: módulos em Java 17 puro para análise de código-fonte, geração de catálogos de vinculação/auxiliares JNI e transpilação, empacotados em conjunto com `org.veroscript.tools.JavaTools` em `veroscript-java-tools-<version>.jar` (sem dependências Java externas).
- **`VeroScriptJavaAot`**: executável nativo `VeroScriptJavaAotGenerate` compilado contra `VeroScriptCppAot` (`VeroScriptCppCoreAot.h`), pareado em tempo de execução com `org.veroscript.AotProgram`.

## Ponte JNI e validação de ABI

- `VeroScriptJava` vincula-se à ABI C compartilhada `VeroScriptInterop` (`0x00000102`, `VEROSCRIPT_INTEROP_STATIC=OFF`) e valida a compatibilidade exata da ABI, da versão do runtime e do contrato da ponte antes de criar qualquer `Session`.
- `NativeLoader` verifica `META-INF/veroscript/sdk.properties` contra o `native.properties` do JAR de classificador (`schemaVersion`, `version`, `sourceIdentity`, `interopAbi`, `bridgeAbi`, `jniContract`, `target`) e valida os resumos SHA-256 durante a extração.

## Compilação, compilação cruzada e testes

- Configure `Extensions/Language/Java/CMakeLists.txt` com CMake 3.25+, C++17, JDK 17+ (`JAVA_HOME` / `FindJNI` + `FindJava`) e os alvos correspondentes de Core + Interop (`0x00000102`).
- A compilação de bytecode tem como alvo `--release 17` com `-parameters -proc:none -Xlint:all -Werror`.
- Ao realizar compilação cruzada de `VeroScriptJavaAotGenerate`, defina `-DVS_VEROSCRIPT_JAVA_CROSS_BUILD=ON` (e, em configurações independentes, forneça `VEROSCRIPT_JAVA_CPP_AOT_LIBRARY` e `VEROSCRIPT_JAVA_CPP_AOT_INCLUDE_DIR` apontando para a compilação de host correspondente de `VeroScriptCppAot`).
- Execute a suíte CTest com `-Xcheck:jni` habilitado: `VeroScriptJavaToolsTests`, `VeroScriptJavaPlatformTests`, `VeroScriptJavaTests`, `VeroScriptJavaCompatibilityTests` e `VeroScriptJavaAotTests`.

## Empacotamento e inventário de lançamento

- `Java` está registrado em `LANGUAGE_DISTRIBUTIONS` (dentre as 48 unidades registradas) e em `MOBILE_EXCLUSIONS` em `Resources/Tools/Packaging/veroscript_products.py`.
- Prepare os arquivos do SDK desktop e de `VeroScriptJavaTools` por meio de `Extensions/Language/Java/Resources/Tools/Packaging/package_java.py` e verifique os metadados do Interop vinculado com `verify_bound_interop`.

---

<!-- locale-navigation -->

[English](../en-US/index.md) · [Deutsch](../de-DE/index.md) · [Español](../es-ES/index.md) · [Français](../fr-FR/index.md) · [Italiano](../it-IT/index.md) · [日本語](../ja-JP/index.md) · [한국어](../ko-KR/index.md) · **Português** · [Русский](../ru-RU/index.md) · [简体中文](../zh-CN/index.md) · [繁體中文](../zh-TW/index.md)
