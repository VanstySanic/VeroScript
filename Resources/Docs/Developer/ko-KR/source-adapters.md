# 소스 언어 어댑터 유지 관리

다음 진입점에서 `Extensions/Language`의 어댑터를 빌드합니다. [사용자 가이드](../../User/ko-KR/toolchain/source-adapters.md)는 실제로 내보내는 패키지와 CLI 인터페이스에 맞춥니다. 릴리스 등록, 소스 프로젝트 버전, 생태계 패키지 버전은 별개입니다.

<a id="javascript"></a>

## JavaScript

CMake 3.25 이상, C++17 및 일치하는 Interop SDK로 [애드온](../../../../Extensions/Language/JavaScript/VeroScriptJavaScript/CMakeLists.txt)을 구성합니다. `VEROSCRIPT_NODE_INCLUDE_DIR`를 Node.js 헤더로 지정합니다. Windows에서는 `VEROSCRIPT_NODE_LIBRARY`로 대상 Node 아키텍처의 임포트 라이브러리도 지정합니다. 애드온은 로드 시 Interop ABI와 최소 런타임 버전을 확인합니다. 호스트 AOT 컴파일러는 같은 상위 폴더의 [VeroScriptJavaScriptAot](../../../../Extensions/Language/JavaScript/VeroScriptJavaScriptAot/CMakeLists.txt) 프로젝트를 Core에 연결해 빌드합니다. `VEROSCRIPT_JAVASCRIPT_AOT_COMPILER`를 지정하면 애드온에 함께 넣을 수 있습니다.

React Native 0.76+ 모바일 빌드(JavaScript와 TypeScript가 공유하는 `veroscript-react-native`: Android API 26+ `arm64-v8a` / `x86_64` 16 KiB 페이지 정렬, iOS 15.1+ `arm64` 기기 및 `arm64` / `x86_64` 시뮬레이터)에서는 일치하는 모바일 Interop SDK 및 Bytecode VM 백엔드에 대해 [VeroScriptJavaScriptMobile](../../../../Extensions/Language/JavaScript/VeroScriptJavaScriptMobile/README.md)의 순수 C++ Turbo Native Module(JSI)을 빌드하고 검증합니다.

<a id="typescript"></a>

## TypeScript

[패키지 매니페스트](../../../../Extensions/Language/TypeScript/package.json)에서 호스트, 프런트엔드, 트랜스파일러, 바인딩 생성기 및 AOT의 내보내기를 각각 선언합니다. TypeScript 의존성은 소스 도구용입니다. 호스트 진입점에서 JavaScript SDK 버전과 기능을 확인합니다. CMake 3.25 이상, C++17 및 Core SDK 0.7.1 이상으로 호스트에서 [AOT 생성기](../../../../Extensions/Language/TypeScript/VeroScriptTypeScriptAot/CMakeLists.txt)를 빌드합니다. AOT 소스는 생성기의 `Private` 디렉터리에 있습니다.

<a id="lua"></a>

## Lua

CMake 3.25 이상, C++17, PUC Lua 5.4 개발 파일과 `CMAKE_PREFIX_PATH`에 있는 일치하는 Interop SDK로 [VeroScriptLua](../../../../Extensions/Language/Lua/VeroScriptLua/CMakeLists.txt)를 구성합니다. Windows에서는 `VEROSCRIPT_LUA_SOURCE_DIR`에 PUC Lua 5.4의 `src` 디렉터리를 지정해 인터프리터와 해당 Lua DLL을 빌드하고 `VeroScriptLua` 구성 요소로 함께 설치할 수 있습니다. 소스 도구와 AOT용 CMake 도우미를 설치할 때 공개 `vs-lua.lua` 및 `veroscript_tools` 구조를 유지합니다.

구성 요소는 Lua 라이선스 고지를 `share/licenses/VeroScriptLua`에 설치합니다.

Android(API 26+, `arm64-v8a` / `x86_64`) 및 iOS(15.0+, `arm64` / 시뮬레이터 `arm64` 및 `x86_64`) 모바일 빌드에서는 `-DVEROSCRIPT_LUA_STATIC=ON`, `-DVEROSCRIPT_LUA_SOURCE_DIR=<lua-5.4-src>`(또는 일치하는 대상 Lua 5.4 라이브러리), `-DCMAKE_PREFIX_PATH=<VeroScriptInteropMobileSDK>`로 `VeroScriptLua`를 구성합니다. 모바일 정적 통합과 Android 16 KiB ELF 페이지 정렬(`-Wl,-z,max-page-size=16384`)은 `Extensions/Language/Lua/Resources/Examples/MobileEmbedding`으로 검증합니다.

<a id="rust"></a>

## Rust

[Cargo 작업 공간](../../../../Extensions/Language/Rust/Cargo.toml)은 edition 2024와 Rust 1.85 이상을 사용합니다. CMake 진입점은 CMake 3.26 이상과 공유 Interop SDK가 필요합니다. `cargo build -p veroscript-rust-tools`로 소스 도구만 따로 빌드합니다. 호스트 [AOT 프로젝트](../../../../Extensions/Language/Rust/VeroScriptRustAot/CMakeLists.txt)에서 `VEROSCRIPT_RUST_BUILD_AOT_GENERATOR=ON`을 사용합니다. 독립 구성에는 일치하는 호스트 빌드의 `VeroScript_DIR`, `VEROSCRIPT_RUST_CPP_AOT_LIBRARY`, `VEROSCRIPT_RUST_CPP_AOT_INCLUDE_DIR`를 전달합니다. `VeroScriptRustAot` 구성 요소를 설치하고 `veroscript_add_rust_aot_archive`로 생성 코드를 컴파일합니다. 대상, 컴파일러, C++ 표준, 런타임 라이브러리와 빌드 ID를 배포 Interop SDK에 맞춥니다.

`VEROSCRIPT_RUST_TEST_CLI`, `VEROSCRIPT_RUST_STDLIB`, `VEROSCRIPT_RUST_TEST_VM` 및 `VEROSCRIPT_RUST_TEST_JIT`로 해당 선택적 통합 경로를 검사합니다.

Android(`aarch64-linux-android`, `x86_64-linux-android`) 및 iOS(`aarch64-apple-ios`, `aarch64-apple-ios-sim`, `x86_64-apple-ios`) 모바일 빌드에서는 `VEROSCRIPT_MOBILE_SDK_DIR`를 압축을 푼 모바일 Interop SDK로 설정해 `veroscript-sys`가 슬라이스 메타데이터를 검증하고 정적 링크 클로저(`VeroScriptInterop`, `VeroScriptCpp`, `VeroScriptBytecodeVm`, `VeroScript`)와 대상 C++ 런타임(Android는 `-Wl,-z,max-page-size=16384`를 포함한 `c++_shared`, iOS는 `c++`)을 링크하도록 합니다. 모바일 링크는 `Extensions/Language/Rust/Resources/Examples/MobileEmbedding`으로 검증합니다.

<a id="visual-basic"></a>

## Visual Basic

[솔루션](../../../../Extensions/Language/VisualBasic/VeroScript.VisualBasic.slnx)과 필수 대상 팩이 있는 .NET SDK를 사용합니다. 데스크톱 프로젝트는 `net8.0`과 `net9.0`, 명령 프로젝트는 `net8.0`을 대상으로 합니다. `VeroScriptSourceRoot`를 설정하면 같은 트리의 C# 프로젝트를 참조합니다. 설정하지 않으면 `VeroScriptSdkVersion`으로 선택된 C# 패키지를 복원합니다. `VeroScriptIncludeMobile=true`는 호스트 프로젝트에 .NET 10 모바일 대상을 추가합니다. 여기에는 해당 워크로드와 C# 네이티브 입력이 필요합니다. 호스트 의존성이나 생성 대상 프레임워크 선택을 변경할 때 임베딩 예제와 `Tests/Aot/VerifyHostFrameworks.ps1`를 확인합니다.

<a id="java"></a>

## Java

CMake 3.25 이상, C++17, JDK 17+(`--release 17`) 및 일치하는 Core/Interop(`0x00000102`) 대상으로 [VeroScriptJava](../../../../Extensions/Language/Java/CMakeLists.txt)를 구성합니다. JNI 및 AOT 테스트는 `-Xcheck:jni`로 실행합니다. `Java`는 `LANGUAGE_DISTRIBUTIONS`의 40번째 공식 제품으로 등록되며 `MOBILE_EXCLUSIONS`에서 모바일 대상에서 제외됩니다. 자세한 내용은 [VeroScript Java 유지 관리](../../../../Extensions/Language/Java/Resources/Docs/Developer/ko-KR/index.md)를 참고하세요.

<!-- docs-navigation -->

---

[en-US](../en-US/source-adapters.md) · [de-DE](../de-DE/source-adapters.md) · [es-ES](../es-ES/source-adapters.md) · [fr-FR](../fr-FR/source-adapters.md) · [it-IT](../it-IT/source-adapters.md) · [ja-JP](../ja-JP/source-adapters.md) · [ko-KR](source-adapters.md) · [pt-BR](../pt-BR/source-adapters.md) · [ru-RU](../ru-RU/source-adapters.md) · [zh-CN](../zh-CN/source-adapters.md) · [zh-TW](../zh-TW/source-adapters.md)
