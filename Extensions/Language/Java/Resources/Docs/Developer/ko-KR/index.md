# VeroScript Java 유지 관리

`Extensions/Language/Java`는 데스크톱 Java JNI 브리지(`VeroScriptJava`), 소스 도구(`VeroScriptJavaFrontend`, `VeroScriptJavaBindGen`, `VeroScriptJavaTranspiler`) 및 Core 네이티브 AOT 이미터(`VeroScriptJavaAot`)를 소유합니다.

## 모듈 구조

- **`VeroScriptJava`**: 공유 JNI 네이티브 브리지 라이브러리, 공용 Java 런타임 JAR(`veroscript-java-<version>.jar`, `--release 17`, `org.veroscript.*`) 및 플랫폼별 네이티브 분류자 JAR.
- **`VeroScriptJavaFrontend`**, **`VeroScriptJavaBindGen`**, **`VeroScriptJavaTranspiler`**: 순수 Java 17 소스 분석, 바인딩 카탈로그/JNI 도우미 생성, 트랜스파일 모듈로 `org.veroscript.tools.JavaTools`와 함께 `veroscript-java-tools-<version>.jar`로 패키징됩니다(외부 Java 의존성 없음).
- **`VeroScriptJavaAot`**: `VeroScriptCppAot`(`VeroScriptCppCoreAot.h`)에 링크해 빌드하는 네이티브 실행 파일 `VeroScriptJavaAotGenerate`이며 런타임에서는 `org.veroscript.AotProgram`과 함께 동작합니다.

## JNI 브리지 및 ABI 검증

- `VeroScriptJava`는 공유 `VeroScriptInterop` C ABI(`0x00000102`, `VEROSCRIPT_INTEROP_STATIC=OFF`)에 링크하며, `Session` 생성 전에 ABI, 런타임 버전 및 JNI 계약 일치를 검증합니다.
- `NativeLoader`는 `META-INF/veroscript/sdk.properties`와 분류자 JAR의 `native.properties`(`schemaVersion`, `version`, `sourceIdentity`, `interopAbi`, `bridgeAbi`, `jniContract`, `target`)를 대조하고 추출 시 SHA-256 해시를 검증합니다.

## 빌드, 크로스 빌드 및 테스트

- CMake 3.25+, C++17, JDK 17+(`JAVA_HOME` / `FindJNI` + `FindJava`) 및 일치하는 Core + Interop(`0x00000102`) 대상으로 `Extensions/Language/Java/CMakeLists.txt`를 구성합니다.
- 바이트코드 컴파일 대상은 `--release 17 -parameters -proc:none -Xlint:all -Werror`입니다.
- `VeroScriptJavaAotGenerate`를 크로스 빌드할 때는 `-DVS_VEROSCRIPT_JAVA_CROSS_BUILD=ON`을 설정합니다(독립 구성에서는 일치하는 호스트 `VeroScriptCppAot` 빌드의 `VEROSCRIPT_JAVA_CPP_AOT_LIBRARY` 및 `VEROSCRIPT_JAVA_CPP_AOT_INCLUDE_DIR` 제공).
- `-Xcheck:jni`를 활성화하여 `VeroScriptJavaToolsTests`, `VeroScriptJavaPlatformTests`, `VeroScriptJavaTests`, `VeroScriptJavaCompatibilityTests`, `VeroScriptJavaAotTests`를 실행합니다.

## 패키징 및 릴리스 인벤토리

- `Java`는 `Resources/Tools/Packaging/veroscript_products.py`의 `LANGUAGE_DISTRIBUTIONS`(전체 48개 등록 제품 중 하나) 및 `MOBILE_EXCLUSIONS`에 등록되어 있습니다.
- `Extensions/Language/Java/Resources/Tools/Packaging/package_java.py`를 통해 데스크톱 SDK와 `VeroScriptJavaTools` 아카이브를 스테이징하고 `verify_bound_interop`로 바인딩된 Interop 메타데이터를 검증합니다.

---

<!-- locale-navigation -->

[English](../en-US/index.md) · [Deutsch](../de-DE/index.md) · [Español](../es-ES/index.md) · [Français](../fr-FR/index.md) · [Italiano](../it-IT/index.md) · [日本語](../ja-JP/index.md) · **한국어** · [Português](../pt-BR/index.md) · [Русский](../ru-RU/index.md) · [简体中文](../zh-CN/index.md) · [繁體中文](../zh-TW/index.md)
