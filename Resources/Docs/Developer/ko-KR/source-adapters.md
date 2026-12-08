# 소스 언어 어댑터 유지 관리

다음 진입점에서 `Extensions/Language`의 어댑터를 빌드합니다. [사용자 가이드](../../User/ko-KR/toolchain/source-adapters.md)는 실제로 내보내는 패키지와 CLI 인터페이스에 맞춥니다. 릴리스 등록, 소스 프로젝트 버전, 생태계 패키지 버전은 별개입니다.

<a id="javascript"></a>

## JavaScript

CMake 3.25 이상, C++17 및 일치하는 Interop SDK로 [애드온](../../../../Extensions/Language/JavaScript/VeroScriptJavaScript/CMakeLists.txt)을 구성합니다. `VEROSCRIPT_NODE_INCLUDE_DIR`를 Node.js 헤더로 지정합니다. Windows에서는 `VEROSCRIPT_NODE_LIBRARY`로 대상 Node 아키텍처의 임포트 라이브러리도 지정합니다. 애드온은 로드 시 Interop ABI와 최소 런타임 버전을 확인합니다. 호스트 AOT 컴파일러는 같은 상위 폴더의 [VeroScriptJavaScriptAot](../../../../Extensions/Language/JavaScript/VeroScriptJavaScriptAot/CMakeLists.txt) 프로젝트를 Core에 연결해 빌드합니다. `VEROSCRIPT_JAVASCRIPT_AOT_COMPILER`를 지정하면 애드온에 함께 넣을 수 있습니다.

<a id="typescript"></a>

## TypeScript

[패키지 매니페스트](../../../../Extensions/Language/TypeScript/package.json)에서 호스트, 프런트엔드, 트랜스파일러, 바인딩 생성기 및 AOT의 내보내기를 각각 선언합니다. TypeScript 의존성은 소스 도구용입니다. 호스트 진입점에서 JavaScript SDK 버전과 기능을 확인합니다. CMake 3.25 이상, C++17 및 Core SDK 0.4.1 이상으로 호스트에서 [AOT 생성기](../../../../Extensions/Language/TypeScript/VeroScriptTypeScriptAot/CMakeLists.txt)를 빌드합니다. AOT 소스는 생성기의 `Private` 디렉터리에 있습니다.

<a id="lua"></a>

## Lua

CMake 3.25 이상, C++17, PUC Lua 5.4 개발 파일과 `CMAKE_PREFIX_PATH`에 있는 일치하는 Interop SDK로 [VeroScriptLua](../../../../Extensions/Language/Lua/VeroScriptLua/CMakeLists.txt)를 구성합니다. Windows에서는 `VEROSCRIPT_LUA_SOURCE_DIR`에 PUC Lua 5.4의 `src` 디렉터리를 지정해 인터프리터와 해당 Lua DLL을 빌드하고 `VeroScriptLua` 구성 요소로 함께 설치할 수 있습니다. 소스 도구와 AOT용 CMake 도우미를 설치할 때 공개 `vs-lua.lua` 및 `veroscript_tools` 구조를 유지합니다.

구성 요소는 Lua 라이선스 고지를 `share/licenses/VeroScriptLua`에 설치합니다.

<a id="rust"></a>

## Rust

[Cargo 작업 공간](../../../../Extensions/Language/Rust/Cargo.toml)은 edition 2024와 Rust 1.85 이상을 사용합니다. CMake 진입점은 CMake 3.26 이상과 공유 Interop SDK가 필요합니다. `cargo build -p veroscript-rust-tools`로 소스 도구만 따로 빌드합니다. 호스트 [AOT 프로젝트](../../../../Extensions/Language/Rust/VeroScriptRustAot/CMakeLists.txt)에서 `VEROSCRIPT_RUST_BUILD_AOT_GENERATOR=ON`을 사용합니다. 독립 구성에는 일치하는 호스트 빌드의 `VeroScript_DIR`, `VEROSCRIPT_RUST_CPP_AOT_LIBRARY`, `VEROSCRIPT_RUST_CPP_AOT_INCLUDE_DIR`를 전달합니다. `VeroScriptRustAot` 구성 요소를 설치하고 `veroscript_add_rust_aot_archive`로 생성 코드를 컴파일합니다. 대상, 컴파일러, C++ 표준, 런타임 라이브러리와 빌드 ID를 배포 Interop SDK에 맞춥니다.

`VEROSCRIPT_RUST_TEST_CLI`, `VEROSCRIPT_RUST_STDLIB`, `VEROSCRIPT_RUST_TEST_VM` 및 `VEROSCRIPT_RUST_TEST_JIT`로 해당 선택적 통합 경로를 검사합니다.

<a id="visual-basic"></a>

## Visual Basic

[솔루션](../../../../Extensions/Language/VisualBasic/VeroScript.VisualBasic.slnx)과 필수 대상 팩이 있는 .NET SDK를 사용합니다. 데스크톱 프로젝트는 `net8.0`과 `net9.0`, 명령 프로젝트는 `net8.0`을 대상으로 합니다. `VeroScriptSourceRoot`를 설정하면 같은 트리의 C# 프로젝트를 참조합니다. 설정하지 않으면 `VeroScriptSdkVersion`으로 선택된 C# 패키지를 복원합니다. `VeroScriptIncludeMobile=true`는 호스트 프로젝트에 .NET 10 모바일 대상을 추가합니다. 여기에는 해당 워크로드와 C# 네이티브 입력이 필요합니다. 호스트 의존성이나 생성 대상 프레임워크 선택을 변경할 때 임베딩 예제와 `Tests/Aot/VerifyHostFrameworks.ps1`를 확인합니다.

<!-- docs-navigation -->

---

[en-US](../en-US/source-adapters.md) · [fr-FR](../fr-FR/source-adapters.md) · [ja-JP](../ja-JP/source-adapters.md) · [ko-KR](source-adapters.md) · [zh-CN](../zh-CN/source-adapters.md) · [zh-TW](../zh-TW/source-adapters.md)
