# Сопровождение VeroScript Java

`Extensions/Language/Java` отвечает за настольный JNI-мост среды выполнения Java (`VeroScriptJava`), инструменты анализа и преобразования исходного кода Java (`VeroScriptJavaFrontend`, `VeroScriptJavaBindGen`, `VeroScriptJavaTranspiler`) и нативный AOT-генератор ядра (`VeroScriptJavaAot`).

## Структура модулей

- **`VeroScriptJava`**: разделяемая нативная библиотека JNI-моста + общий JAR среды выполнения Java (`veroscript-java-<version>.jar`, `--release 17`, `org.veroscript.*`) и платформенные JAR-архивы с нативными библиотеками (classifier JAR).
- **`VeroScriptJavaFrontend`**, **`VeroScriptJavaBindGen`**, **`VeroScriptJavaTranspiler`**: чистые модули на Java 17 для анализа исходного кода, генерации каталога привязок / JNI-помощников и транспиляции, упакованные вместе с `org.veroscript.tools.JavaTools` в `veroscript-java-tools-<version>.jar` (без внешних зависимостей Java).
- **`VeroScriptJavaAot`**: нативный исполняемый файл `VeroScriptJavaAotGenerate`, собираемый с `VeroScriptCppAot` (`VeroScriptCppCoreAot.h`) и работающий в паре с `org.veroscript.AotProgram` во время выполнения.

## JNI-мост и проверка ABI

- `VeroScriptJava` компонуется с разделяемым C ABI `VeroScriptInterop` (`0x00000102`, `VEROSCRIPT_INTEROP_STATIC=OFF`) и проверяет точное совпадение ABI, версии среды выполнения и контракта моста перед созданием любого экземпляра `Session`.
- `NativeLoader` сверяет `META-INF/veroscript/sdk.properties` с файлом `native.properties` из classifier JAR (`schemaVersion`, `version`, `sourceIdentity`, `interopAbi`, `bridgeAbi`, `jniContract`, `target`) и проверяет контрольные суммы SHA-256 при распаковке.

## Сборка, кросс-сборка и тестирование

- Настройте `Extensions/Language/Java/CMakeLists.txt` с CMake 3.25+, C++17, JDK 17+ (`JAVA_HOME` / `FindJNI` + `FindJava`) и соответствующими целями Core + Interop (`0x00000102`).
- Компиляция байт-кода ориентирована на `--release 17` с флагами `-parameters -proc:none -Xlint:all -Werror`.
- При кросс-сборке `VeroScriptJavaAotGenerate` задайте `-DVS_VEROSCRIPT_JAVA_CROSS_BUILD=ON` (а в автономных конфигурациях укажите `VEROSCRIPT_JAVA_CPP_AOT_LIBRARY` и `VEROSCRIPT_JAVA_CPP_AOT_INCLUDE_DIR`, указывающие на соответствующую хостовую сборку `VeroScriptCppAot`).
- Запускайте набор тестов CTest с включённым `-Xcheck:jni`: `VeroScriptJavaToolsTests`, `VeroScriptJavaPlatformTests`, `VeroScriptJavaTests`, `VeroScriptJavaCompatibilityTests` и `VeroScriptJavaAotTests`.

## Упаковка и релизная опись

- `Java` зарегистрирован в `LANGUAGE_DISTRIBUTIONS` (в числе 48 зарегистрированных направлений) и в `MOBILE_EXCLUSIONS` в `Resources/Tools/Packaging/veroscript_products.py`.
- Формируйте архивы настольного SDK и `VeroScriptJavaTools` с помощью `Extensions/Language/Java/Resources/Tools/Packaging/package_java.py` и проверяйте метаданные привязанного Interop через `verify_bound_interop`.

---

<!-- locale-navigation -->

[English](../en-US/index.md) · [Deutsch](../de-DE/index.md) · [Español](../es-ES/index.md) · [Français](../fr-FR/index.md) · [Italiano](../it-IT/index.md) · [日本語](../ja-JP/index.md) · [한국어](../ko-KR/index.md) · [Português](../pt-BR/index.md) · **Русский** · [简体中文](../zh-CN/index.md) · [繁體中文](../zh-TW/index.md)
