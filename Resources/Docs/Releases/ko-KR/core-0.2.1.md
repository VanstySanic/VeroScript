# Core 0.2.1 릴리스 가이드

Core 0.2.1 소스와 관련 제품의 변경 사항을 정리했습니다. 제품마다 버전과 배포 일정이 다를 수 있습니다. 업그레이드하기 전에 사용하는 제품과 대상 환경의 [다운로드 목록](https://github.com/VanstySanic/VeroScript/releases) 및 릴리스 매니페스트를 확인하세요. 아래 표는 Core 0.2.1에 맞춰 등록된 제품 버전을 보여 줍니다.

## 스크립트 작성자를 위한 변경 사항

- 맵과 집합은 순서가 있는 변형과 중복 키를 허용하는 변형을 포함해 스크립트 클래스 인스턴스를 키로 사용할 수 있습니다. 같은 인스턴스의 별칭은 같은 키를 가리킵니다. 필드 값이 같아도 서로 다른 인스턴스는 별개의 키입니다. null 및 인터페이스 타입 키는 거부됩니다. [컨테이너 키 규칙](../../../../VeroScript/Resources/Docs/User/ko-KR/language-basics/containers.md)을 참조하세요.
- C++ Session에서 활성화하고 선택한 VM이 지원하면 `yield;`, `yield value;`, `await expression`으로 호스트가 관리하는 실행 일시 중단이 가능합니다. 일반 CLI와 Interop의 실행 호출은 계속 동기 방식이며 `task.await()`도 계속 차단 호출로 동작합니다. [언어 규칙](../../../../VeroScript/Resources/Docs/User/ko-KR/standard-library/concurrent.md#host-driven-coroutines)과 [C++ 호스트 튜토리얼](../../Tutorials/ko-KR/standard-library/09-concurrency-and-events.md#host-driven-coroutine-example)을 참조하세요.
- 컴파일 시점 프로세서에서 `context.declarations(target, module, owner)`로 선언을 필터링하고 `context.has_top_level_function(name)`으로 현재 모듈의 최상위 함수가 있는지 확인할 수 있습니다. [컴파일 확장 가이드](../../../../VeroScript/Resources/Docs/User/ko-KR/standard-library/compiler.md)를 참조하세요.

## 업그레이드 전 확인

1. 대상 환경에 맞는 도구, SDK, 네이티브 공급자를 함께 설치하세요. 헤더와 라이브러리는 동일한 빌드의 것을 사용하고 아키텍처와 C++ 런타임 설정도 맞추세요.
2. 해당 도구 체인으로 `.vs` 소스를 다시 검사하고 `.vsbc` 캐시, `.vsapp` 애플리케이션, `.vslib` 라이브러리를 다시 빌드하세요. 배포하는 AOT 결과물도 다시 생성하세요. 이 릴리스의 Core와 바이트코드 버전은 `0.2.1`이며 Interop C ABI와 WebAssembly ABI는 각각 `0.1.1`을 유지합니다. [버전 및 호환성](../../../../VeroScript/Resources/Docs/User/ko-KR/language-reference/versioning.md)을 참조하세요.

## 제품과 도구

| 제품 | 등록 버전 | 안내 |
| --- | --- | --- |
| Runtime | 0.2.1 | [CLI, 디버깅 및 애플리케이션 배포 변경 사항](runtime-0.2.1.md) |
| Core SDK | 0.2.1 | [선언 검사와 빌드 연동](../../../../VeroScript/Resources/Docs/Releases/ko-KR/0.2.1.md) |
| C++ SDK | 0.2.1 | [Session 코루틴, 다시 로드 및 호스트 값](../../../../Extensions/Language/Cpp/Resources/Docs/Releases/ko-KR/0.2.1.md) |
| Interop SDK | 0.2.1 | [C ABI, 객체 키 및 세션 소유권](../../../../VeroScriptInterop/Resources/Docs/Releases/ko-KR/0.2.1.md) |
| 바이트코드 VM | 0.2.1 | [일시 중단 기능과 백엔드 선택](../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/Releases/ko-KR/0.2.1.md) |
| AsmJit | 0.2.1 | [네이티브 실행과 진단](../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/Releases/ko-KR/0.2.1.md) |
| C# SDK | 0.2.1 | [관리 수명, NuGet 및 AOT 출력](../../../../Extensions/Language/CSharp/Resources/Docs/Releases/ko-KR/0.2.1.md) |
| GUI | 0.2.1 | [마크업 가져오기, 프레임 재사용 및 애니메이션](../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/Releases/ko-KR/0.2.1.md) |
| RmlUi | 0.2.1 | [텍스트 편집과 입력 처리](../../../../Modules/Multimedia/Backend/VeroScriptRmlUi/Resources/Docs/Releases/ko-KR/0.2.1.md) |
| Python SDK | 0.2.1 | [SDK 가이드](../../../../Extensions/Language/Python/Resources/Docs/User/ko-KR/index.md). 소스는 네이티브 호출 중 보존된 값을 보호하며 [Python AOT](../../../../Extensions/Language/Python/Resources/Docs/User/ko-KR/aot.md)에서 객체 키를 일관되게 처리합니다. |
| WebAssembly SDK | 0.2.1 | [SDK 가이드](../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/ko-KR/index.md). 결과 JSON의 잘못된 UTF-8은 `U+FFFD`로 대체됩니다. 동일 빌드의 로더, Wasm, 바인딩과 선언을 함께 배포하세요. |
| VS Code 확장 | 각각 0.2.1 | [VeroScript](../../../../Extensions/Editor/VSCode/VeroScriptVSCode/CHANGELOG.md#021)는 준비된 프로그램 디버깅을 지원합니다. VeroScript와 [VeroScript GUI](../../../../Extensions/Editor/VSCode/VeroScriptGuiVSCode/CHANGELOG.md#021) 모두 활성 작업 영역 없이 절대 경로로 작업을 실행할 수 있습니다. |
| JetBrains 플러그인 | 각각 0.2.1 | [VeroScript](../../../../Extensions/Editor/JetBrains/VeroScriptJetBrains/Resources/Docs/User/ko-KR/index.md)는 호환 호스트에서 준비된 프로그램의 디버깅을 지원합니다. [VeroScript GUI](../../../../Extensions/Editor/JetBrains/VeroScriptGuiJetBrains/Resources/Docs/User/ko-KR/index.md)는 애플리케이션 이름 검증과 진단 위치 이동을 개선했습니다. |
| Resources | 0.2.1 | [사용자 가이드와 튜토리얼](../../User/ko-KR/index.md), 스크립트 예제는 오프라인에서 사용할 수 있는 별도 Resources 배포판으로 제공됩니다. |

대상 환경의 릴리스 인덱스에서 제공되는 제품을 확인하세요. 각 패키지에 기록된 의존성 버전, ABI 및 빌드 식별자도 확인하세요.

필요한 제품에 대해서는 [설치 가이드](../../../../VeroScriptInstaller/Resources/Docs/User/ko-KR/index.md)를 참조하세요. 선택적 모듈에는 별도의 배포 항목과 대상 환경 요구 사항이 있습니다. Android와 iOS 어댑터는 버전 `0.2.1`로 등록되어 있습니다.

---

[릴리스 노트](index.md)

<!-- locale-navigation -->

[English](../en-US/core-0.2.1.md) · [Deutsch](../de-DE/core-0.2.1.md) · [Español](../es-ES/core-0.2.1.md) · [Français](../fr-FR/core-0.2.1.md) · [Italiano](../it-IT/core-0.2.1.md) · [日本語](../ja-JP/core-0.2.1.md) · **한국어** · [Português](../pt-BR/core-0.2.1.md) · [Русский](../ru-RU/core-0.2.1.md) · [简体中文](../zh-CN/core-0.2.1.md) · [繁體中文](../zh-TW/core-0.2.1.md)
