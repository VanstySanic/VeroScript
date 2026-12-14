# VeroScript

<!-- locale-navigation -->

[English](../../../README.md) · [Deutsch](README.de-DE.md) · [Español](README.es-ES.md) · [Français](README.fr-FR.md) · [Italiano](README.it-IT.md) · [日本語](README.ja-JP.md) · **한국어** · [Português](README.pt-BR.md) · [Русский](README.ru-RU.md) · [简体中文](README.zh-CN.md) · [繁體中文](README.zh-TW.md)

VeroScript는 애플리케이션에 내장할 수 있는 크로스 플랫폼 스크립트 언어입니다. 컴파일러, 표준 라이브러리, 독립적인 바이트코드 VM, 선택적 네이티브 JIT, 명령줄 도구를 제공합니다. C++ 임베딩 API, C11 프로세스 ABI, Python·C#·데스크톱 Java SDK, 데스크톱 및 모바일 다국어 통합, WebAssembly SDK를 사용할 수 있습니다.

[공식 웹사이트](https://veroscript.org/) · [소스 코드](https://github.com/VanstySanic/VeroScript)

<a id="releases"></a>

## 빠른 시작

VeroScript는 아직 개발 초기 단계이며, 새 버전에는 이전 버전과 호환되지 않는 변경 사항이 포함될 수 있습니다. 업그레이드하기 전에 [릴리스 노트](../Releases/ko-KR/index.md)에서 호환성 변경 사항과 필요한 마이그레이션 절차를 확인하세요.

1. [Runtime 다운로드](https://github.com/VanstySanic/VeroScript/releases) 페이지에서 운영 체제와 CPU 아키텍처에 맞는 패키지를 확인합니다. 맞는 패키지가 없으면 [소스 빌드 안내](../../../VeroScriptInstaller/Resources/Docs/Developer/ko-KR/build-and-bundle.md)를 참조하세요.
2. [Runtime 설치 또는 압축 풀기](../../../VeroScriptInstaller/Resources/Docs/User/ko-KR/index.md) 안내를 따라 `PATH`에서 `veroscript`를 실행할 수 있도록 설정합니다.
3. [첫 스크립트 실행](../Tutorials/ko-KR/getting-started/01-first-script.md) 안내를 따라 터미널에서 `Hello, World!` 출력을 확인합니다.

## 플랫폼

| 배포 방식 | 대상 구성 |
| --- | --- |
| 데스크톱 Runtime 및 코어 SDK | Windows(x86, x64, ARM64), Linux(x64, ARM64), macOS(x64, ARM64) |
| 호스트 언어 SDK 및 어댑터 | C++, C(Interop), Python, C#, Java(데스크톱 JVM) 및 [JavaScript, TypeScript, Lua, Rust, Visual Basic](../User/ko-KR/toolchain/source-adapters.md) |
| 모바일 임베딩 | Android 및 iOS 네이티브 어댑터와 C#, Visual Basic, Python, JavaScript/TypeScript(React Native), Lua, Rust 모바일 임베딩(실험적) |
| 브라우저 및 WebAssembly 호스트 | WebAssembly SDK |

제공되는 패키지와 검증 상태는 제품과 버전에 따라 달라집니다. 관련 가이드, 종속성, 백엔드 기능은 [크로스 플랫폼 배포 개요](../Overview/ko-KR/index.md#크로스-플랫폼-배포)를 참조하세요.

## 문서

[통합 개요](../Overview/ko-KR/index.md) · [사용자 안내](../User/ko-KR/index.md) · [튜토리얼](../Tutorials/ko-KR/index.md) · [예제](../../../VeroScript/Resources/Scripts/examples/README.md) · [개발자 안내](../Developer/ko-KR/index.md) · [문서 색인](../README.md) · [릴리스 노트](../Releases/ko-KR/index.md) · [VeroScript 0.8.1](../Releases/ko-KR/0.8.1.md)

## 저장소

런타임, 도구, 선택적 서비스, 언어·플랫폼·편집기 연동 기능을 한 저장소에서 관리합니다. 독립적으로 사용하는 모듈에는 소스 README가 있으며, 자세한 가이드는 해당 모듈의 `Resources/Docs`에 있습니다.

[소스 구성](../source-layout.md) · [기여 규약](../Standards/ko-KR/README.md) · [릴리스 준비](../../../VeroScriptInstaller/Resources/Docs/Developer/ko-KR/release-validation.md#release-source-preparation)

## 개발 방식

이 프로젝트 코드의 대부분은 AI의 도움을 받아 개발했습니다. 프로젝트 유지 관리, 문제 처리, 릴리스 결정은 유지 관리자가 담당합니다.

VeroScript는 AI를 활용한 스크립트 작성과 빠른 반복 개발에 적합한 언어를 지향합니다. 바이브 코딩(vibe coding)을 활용한 실험도 환영합니다.

## 라이선스

VeroScript 자체 코드는 MIT 라이선스로 배포됩니다. 상업적 사용, 수정 및 재배포가 가능합니다. 바이너리 배포물을 포함한 소프트웨어 복제본 또는 실질적인 부분에는 저작권 표시와 라이선스 고지를 유지해야 합니다. 소스 수정에 대한 별도의 변경 표시는 필요하지 않습니다. [MIT 라이선스](../../../LICENSE)

릴리스 패키지는 `LICENSE`에 전체 고지를 포함합니다. 단일 파일 애플리케이션은 이 고지를 내장하여 라이선스 화면이나 명령으로 표시할 수 있습니다. SPDX 식별자나 웹 링크를 제공할 때도 고지 전문을 보존하세요.

서드파티 구성 요소에는 각자의 라이선스가 적용됩니다. [서드파티 라이선스 고지](../../Licenses/README.md)
