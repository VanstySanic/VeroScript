# 언어 어댑터

사용하는 VeroScript 버전의 릴리스 컬렉션에서 호스트 운영 체제와 아키텍처에 맞는 파일을 선택합니다. 네이티브 임베딩에 필요한 경우 같은 릴리스의 [Interop SDK](../../../../../VeroScriptInterop/Resources/Docs/User/ko-KR/index.md)와 [바이트코드 VM](../../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/User/ko-KR/index.md)을 준비합니다. [WebAssembly SDK](../../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/ko-KR/index.md)는 별도로 제공됩니다.

<a id="javascript"></a>

## JavaScript

Node.js 18 이상을 사용합니다. Node.js 프로세스에 맞는 `veroscript` npm 아카이브를 선택하고 다운로드한 파일을 `npm install`로 설치합니다. 패키지에는 Node-API 8 애드온과 대응하는 네이티브 Interop 라이브러리가 포함됩니다. `veroscript`를 가져와 `loadSource`, `run`, `close`를 갖춘 `Session`을 사용합니다.

분석, 트랜스파일 및 바인딩 생성에는 `veroscript/tools` 또는 `veroscript-js`를 사용합니다. 세 도구는 구문 분석에 TypeScript 5.9.x를 사용합니다. AOT에는 호스트의 `veroscript-js-aot`를 사용하거나 `veroscript-js aot`의 `--compiler`로 경로를 지정합니다.

`veroscript-js transpile`은 기본적으로 네이티브 SDK로 결과를 검증합니다. 소스 변환만 하려면 `--no-check`를 사용합니다. `bindgen --catalog`에도 네이티브 SDK가 필요합니다.

<a id="typescript"></a>

## TypeScript

Node.js 18.3 이상을 사용합니다. 이식 가능한 `veroscript-typescript` npm 아카이브를 설치합니다. 임베딩하려면 호스트에 맞는 같은 릴리스의 네이티브 `veroscript` 아카이브도 설치합니다. 프런트엔드, 트랜스파일러 및 바인딩 생성기 진입점은 애드온 없이 사용할 수 있습니다. Node.js 프로젝트는 `NodeNext` 모듈 해석을 사용합니다.

`vs-typescript aot`에 `.vs`를 입력하고 `--generator`로 호스트의 `VeroScriptTypeScriptAot` 실행 파일을 전달합니다. 해당 호스트용 TypeScript Tools 아카이브가 제공되면 이를 사용합니다.

호스트 선언은 TypeScript 5.0 구문을 사용합니다.

<a id="lua"></a>

## Lua

호스트용 Lua SDK 아카이브를 풀고 부호 있는 64비트 정수와 배정밀도 실수를 사용하는 PUC Lua 5.4를 사용합니다. `share/lua/5.4/?.lua`를 `LUA_PATH`에, `lib/lua/5.4/?.dll` 또는 `lib/lua/5.4/?.so` 같은 네이티브 모듈 패턴을 `LUA_CPATH`에 추가한 뒤 `require("veroscript")`로 로드합니다. Windows에서는 SDK의 `bin/VeroScriptLuaInterpreter.exe`를 사용해 인터프리터와 모듈이 같은 Lua DLL을 쓰도록 하세요.

Lua 소스를 처리하려면 `lua "<sdk>/share/lua/5.4/vs-lua.lua"`에 `check`, `transpile` 또는 `bindgen`을 전달합니다. 이 도구는 Lua 5.4를 사용합니다. CMake AOT 도우미는 호환 VeroScript CLI도 필요하며 네이티브 출력을 빌드하려면 C++ 컴파일러가 필요합니다.

<a id="rust"></a>

## Rust

Rust 1.85 이상을 사용합니다. 이식 가능한 Cargo SDK를 풀고 `VeroScriptRust`를 경로 의존성으로 사용합니다. 대응하는 네이티브 Interop SDK를 준비하고 `VEROSCRIPT_INTEROP_LIB_DIR`로 라이브러리 디렉터리를 지정합니다. `VEROSCRIPT_INTEROP_STATIC_ARCHIVE`로 특정 정적 아카이브를 지정할 수 있습니다. 개별 `.crate` 파일은 Cargo 레지스트리 아카이브 형식입니다.

압축을 푼 Cargo 작업 공간에서 `cargo --config .cargo/config.toml install --offline --locked --path VeroScriptRustTools`를 실행하면 `veroscript-rust`가 설치됩니다. Rust 소스를 검사하고 바인딩을 생성하며 지원되는 Rust 소스를 트랜스파일합니다. `aot`에는 호스트의 `--generator`와 배포 `--target`도 필요합니다.

<a id="visual-basic"></a>

## Visual Basic

릴리스 NuGet 패키지에서 `VeroScript.VisualBasic`을 추가하고 대응하는 `VeroScript.CSharp` 패키지를 피드에 준비합니다. 데스크톱 라이브러리는 .NET 8과 9를 대상으로 합니다. 대응하는 네이티브 Interop SDK를 사용하고, 필요할 경우 `VEROSCRIPT_INTEROP_LIBRARY`에 라이브러리의 절대 경로를 지정합니다. 임베딩 예제는 호환 VM 라이브러리를 첫 번째 인수로 받습니다.

`VeroScript.VisualBasicTools` NuGet 패키지를 .NET 도구로 설치하면 `analyze`, `bind`, `transpile`, `aot`를 제공하는 `vs-vb`를 사용할 수 있습니다. AOT는 `--runtime`으로 대응하는 Runtime 실행 파일을 지정합니다. 생성 프로젝트의 기본은 `net8.0`입니다. 다른 호환 프레임워크가 필요한 경우 `--target-framework`를 설정합니다.

<!-- docs-navigation -->

---

[en-US](../../en-US/toolchain/source-adapters.md) · [fr-FR](../../fr-FR/toolchain/source-adapters.md) · [ja-JP](../../ja-JP/toolchain/source-adapters.md) · [ko-KR](source-adapters.md) · [zh-CN](../../zh-CN/toolchain/source-adapters.md) · [zh-TW](../../zh-TW/toolchain/source-adapters.md)
