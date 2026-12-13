# 언어 어댑터

사용하는 VeroScript 버전의 릴리스 컬렉션에서 호스트 운영 체제와 아키텍처에 맞는 파일을 선택합니다. 네이티브 임베딩에 필요한 경우 같은 릴리스의 [Interop SDK](../../../../../VeroScriptInterop/Resources/Docs/User/ko-KR/index.md)와 [바이트코드 VM](../../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/User/ko-KR/index.md)을 준비합니다. [WebAssembly SDK](../../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/ko-KR/index.md)는 별도로 제공됩니다.

<a id="javascript"></a>

## JavaScript

Node.js 18 이상을 사용합니다. Node.js 프로세스에 맞는 `veroscript` npm 아카이브를 선택하고 다운로드한 파일을 `npm install`로 설치합니다. 패키지에는 Node-API 8 애드온과 대응하는 네이티브 Interop 라이브러리가 포함됩니다. `veroscript`를 가져와 `loadSource`, `run`, `close`를 갖춘 `Session`을 사용합니다.

분석, 트랜스파일 및 바인딩 생성에는 `veroscript/tools` 또는 `veroscript-js`를 사용합니다. 세 도구는 구문 분석에 TypeScript 5.9.x를 사용합니다. AOT에는 호스트의 `veroscript-js-aot`를 사용하거나 `veroscript-js aot`의 `--compiler`로 경로를 지정합니다.

`veroscript-js transpile`은 기본적으로 네이티브 SDK로 결과를 검증합니다. 소스 변환만 하려면 `--no-check`를 사용합니다. `bindgen --catalog`에도 네이티브 SDK가 필요합니다.

Android(API 26+, `arm64-v8a` / `x86_64`, 16 KiB 페이지 정렬) 및 iOS(15.1+, `arm64` 기기 및 `arm64` / `x86_64` 시뮬레이터) 모바일 임베딩에는 Bytecode VM 백엔드를 사용하는 공용 React Native 0.76+ Turbo Native Module(JSI) 패키지 `veroscript-react-native`(`VeroScriptJavaScriptMobile`)를 설치합니다. 패키지에는 `dist/index.cjs`, `dist/index.mjs`, `dist/index.d.ts` TypeScript 선언이 포함되며 `bytes`(`Uint8Array`)와 `string`의 왕복 구분(NUL/상위 바이트 및 Base64 형태 문자열 포함) 및 React Native 인스턴스 무효화/리로드 시 깔끔한 세션 정리를 보장합니다(`SDK-01`). Android에서는 Gradle 속성 `veroscriptInteropSdkDir` 또는 환경 변수 `VEROSCRIPT_MOBILE_SDK_DIR`로 모바일 Interop SDK를 지정하고, iOS에서는 `VeroScriptReactNative.podspec`으로 등록 및 링크합니다. 모바일 대상은 실험적 단계입니다.

<a id="typescript"></a>

## TypeScript

Node.js 18.3 이상을 사용합니다. 이식 가능한 `veroscript-typescript` npm 아카이브를 설치합니다. 데스크톱 임베딩에는 호스트에 맞는 같은 릴리스의 네이티브 `veroscript` 아카이브도 설치합니다. Android 및 iOS 모바일 임베딩에서는 `veroscript-react-native`에 내장된 TypeScript 선언(`dist/index.d.ts`)을 사용하며 데스크톱 `veroscript-typescript` Node 도구는 별도 선택 패키지로 유지됩니다. 프런트엔드, 트랜스파일러 및 바인딩 생성기 진입점은 네이티브 런타임 없이 사용할 수 있습니다. Node.js 프로젝트는 `NodeNext` 모듈 해석을 사용합니다.

`vs-typescript aot`에 `.vs`를 입력하고 `--generator`로 호스트의 `VeroScriptTypeScriptAot` 실행 파일을 전달합니다. 해당 호스트용 TypeScript Tools 아카이브가 제공되면 이를 사용합니다.

호스트 선언은 TypeScript 5.0 구문을 사용합니다.

<a id="lua"></a>

## Lua

호스트용 Lua SDK 아카이브를 풀고 부호 있는 64비트 정수와 배정밀도 실수를 사용하는 PUC Lua 5.4를 사용합니다. `share/lua/5.4/?.lua`를 `LUA_PATH`에, `lib/lua/5.4/?.dll` 또는 `lib/lua/5.4/?.so` 같은 네이티브 모듈 패턴을 `LUA_CPATH`에 추가한 뒤 `require("veroscript")`로 로드합니다. Windows에서는 SDK의 `bin/VeroScriptLuaInterpreter.exe`를 사용해 인터프리터와 모듈이 같은 Lua DLL을 쓰도록 하세요.

Android(API 26+, `arm64-v8a` / `x86_64`, 16 KiB ELF 페이지 정렬 `-Wl,-z,max-page-size=16384`) 및 iOS(15.0+, `arm64` 기기 및 `arm64` / `x86_64` 시뮬레이터) 모바일 임베딩에서는 등록된 `VeroScriptLuaMobileSDK` 아카이브를 `find_package(VeroScriptLua CONFIG REQUIRED)`로 소비(번들 Lua 5.4 및 재배치 가능한 외부 PUC Lua 5.4 지원, `SDK-03`)하고 `VeroScript::VeroScriptLua`를 링크한 뒤 각 `lua_State*`에 `luaL_requiref(L, "veroscript", luaopen_veroscript, 0)` 또는 `veroscript_lua_register_module(L, stdlib_dir, localization_dir)`로 등록합니다. 소스 빌드(`-DVEROSCRIPT_LUA_STATIC=ON`)는 개발자 가이드를 참고하세요.

Lua 소스를 처리하려면 `lua "<sdk>/share/lua/5.4/vs-lua.lua"`에 `check`, `transpile` 또는 `bindgen`을 전달합니다. 이 도구는 Lua 5.4를 사용합니다. CMake AOT 도우미는 호환 VeroScript CLI도 필요하며 네이티브 출력을 빌드하려면 C++ 컴파일러가 필요합니다.

<a id="rust"></a>

## Rust

Rust 1.85 이상을 사용합니다. 이식 가능한 Cargo SDK를 풀고 `VeroScriptRust`를 경로 의존성으로 사용합니다. 대응하는 네이티브 Interop SDK를 준비하고 `VEROSCRIPT_INTEROP_LIB_DIR`로 라이브러리 디렉터리를 지정합니다. `VEROSCRIPT_INTEROP_STATIC_ARCHIVE`로 특정 정적 아카이브를 지정할 수 있습니다. 개별 `.crate` 파일은 Cargo 레지스트리 아카이브 형식입니다.

Bytecode VM 백엔드 기반의 Android(`aarch64-linux-android` / `arm64-v8a`, `x86_64-linux-android` / `x86_64`, API 26+) 및 iOS(`aarch64-apple-ios`, `aarch64-apple-ios-sim`, `x86_64-apple-ios`, iOS 15.0+) 모바일 임베딩에서는 압축을 푼 모바일 Interop SDK 디렉터리를 `VEROSCRIPT_MOBILE_SDK_DIR`에 설정합니다. `veroscript-sys`가 대응 슬라이스를 선택해 정적 링크 클로저(`VeroScriptInterop`, `VeroScriptCpp`, `VeroScriptBytecodeVm`, `VeroScript`)와 대상 C++ 런타임(Android는 `c++_shared`, iOS는 `c++`)을 링크합니다. Android에서는 일치하는 `libc++_shared.so`를 함께 패키징하고 `-Wl,-z,max-page-size=16384`를 전달해 16 KiB ELF/ZIP 정렬을 유지하세요. `MobileEmbedding` 샘플 크레이트는 이식형 `.crate` 아카이브가 아니라 소스 트리의 `Extensions/Language/Rust/Resources/Examples/MobileEmbedding/Cargo.toml`에 있습니다.

압축을 푼 Cargo 작업 공간에서 `cargo --config .cargo/config.toml install --offline --locked --path VeroScriptRustTools`를 실행하면 `veroscript-rust`가 설치됩니다. Rust 소스를 검사하고 바인딩을 생성하며 지원되는 Rust 소스를 트랜스파일합니다. `aot`에는 호스트의 `--generator`와 배포 `--target`도 필요합니다.

<a id="visual-basic"></a>

## Visual Basic

릴리스 NuGet 패키지에서 `VeroScript.VisualBasic`과 일치하는 4-TFM 통합 `VeroScript.CSharp` 패키지(`net8.0`, `net9.0`, `net10.0-android`, `net10.0-ios`)를 피드에 준비합니다. Interop ABI `0x00000102`로 데스크톱(`.NET 8`, `.NET 9`)과 모바일(`net10.0-android` API 26+ `arm64-v8a`/`x86_64`, `net10.0-ios` iOS 15.0+ `arm64` 기기 및 시뮬레이터)을 모두 지원하며, 모바일 샘플 프로젝트는 `Extensions/Language/VisualBasic/Resources/Examples/MobileLibrary/MobileLibrary.vbproj`에 있습니다. 데스크톱에서는 대응하는 네이티브 Interop SDK를 사용하고 필요 시 `VEROSCRIPT_INTEROP_LIBRARY`에 라이브러리 절대 경로를 지정합니다. 임베딩 예제는 호환 VM 라이브러리를 첫 번째 인수로 받습니다.

`VeroScript.VisualBasicTools` NuGet 패키지를 .NET 도구로 설치하면 `analyze`, `bind`, `transpile`, `aot`를 제공하는 `vs-vb`를 사용할 수 있습니다. AOT는 `--runtime`으로 대응하는 Runtime 실행 파일을 지정합니다. 생성 프로젝트의 기본은 `net8.0`입니다. 다른 호환 프레임워크가 필요한 경우 `--target-framework`를 설정합니다.

<a id="java"></a>

## Java

JDK 17 이상(`--release 17`)을 사용하세요. 호스트용 데스크톱 Java SDK 아카이브(`win-x64`, `win-x86`, `win-arm64`, `linux-x64`, `linux-arm64`, `macos-x64`, `macos-arm64`)를 풀고 공용 JAR과 일치하는 네이티브 분류자 JAR(또는 명시적인 Interop `0x00000102` 및 Bytecode VM 라이브러리)을 함께 배포합니다. 함께 제공되는 `VeroScriptJavaTools` 호스트 아카이브에는 프런트엔드, BindGen, 트랜스파일러, AOT 이미터가 포함됩니다. 데스크톱 Java SDK는 모바일 배포판이 아니므로 Android에서는 전용 [Android SDK](../../../../../Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Docs/User/ko-KR/index.md)를 사용하며 iOS에는 JVM 런타임이 없습니다. 자세한 내용은 [Java SDK 안내](../../../../../Extensions/Language/Java/Resources/Docs/User/ko-KR/index.md)를 참고하세요.

<!-- docs-navigation -->

---

[en-US](../../en-US/toolchain/source-adapters.md) · [de-DE](../../de-DE/toolchain/source-adapters.md) · [es-ES](../../es-ES/toolchain/source-adapters.md) · [fr-FR](../../fr-FR/toolchain/source-adapters.md) · [it-IT](../../it-IT/toolchain/source-adapters.md) · [ja-JP](../../ja-JP/toolchain/source-adapters.md) · [ko-KR](source-adapters.md) · [pt-BR](../../pt-BR/toolchain/source-adapters.md) · [ru-RU](../../ru-RU/toolchain/source-adapters.md) · [zh-CN](../../zh-CN/toolchain/source-adapters.md) · [zh-TW](../../zh-TW/toolchain/source-adapters.md)
