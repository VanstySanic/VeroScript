# Runtime 0.2.1

- Windows에서 파일 이름에 시스템 코드 페이지에 없는 문자가 포함되어도 CLI가 UTF-8 경로의 지원 파일 확장자를 인식합니다.
- 호스트가 해당 기능을 알리면 디버그 어댑터에서 준비된 실행과 준비된 프로그램 연결을 사용할 수 있습니다. 호환 호스트는 코루틴이 일시 중단된 동안 디버그 연결을 유지하면서 코루틴 상태 변화를 보고할 수 있습니다. [호스트에서 준비한 프로그램 디버깅](../../../../VeroScriptTooling/Resources/Docs/User/ko-KR/debugging.md#prepared-host-debugging)을 참조하세요.
- 언어 서버는 사용할 수 있는 위치에서 코루틴 구문을 인식합니다. LSP 이름 바꾸기에서 단독 CR이 보고되면 관련 문서를 LF 또는 CRLF로 변환한 뒤 다시 시도하세요. [이름 바꾸기와 줄바꿈](../../../../VeroScriptTooling/Resources/Docs/User/ko-KR/lsp.md#rename-line-endings)을 참조하세요.

업그레이드할 때는 표준 라이브러리와 `Vm/` 디렉터리를 포함한 [해당 Runtime](../../../../VeroScriptInstaller/Resources/Docs/User/ko-KR/index.md)을 설치하거나 압축을 푸세요. `veroscript --version`으로 선택된 실행 파일을 확인하고 기존 바이트코드와 애플리케이션을 다시 빌드한 뒤 배포하세요. 소스 형식의 `.vsapp`도 매니페스트에 정확한 Core 버전을 지정합니다. [애플리케이션 컨테이너](../../../../VeroScriptApplication/Resources/Docs/User/ko-KR/index.md)와 [CLI 레퍼런스](../../../../VeroScriptCli/Resources/Docs/User/ko-KR/index.md)를 참조하세요.

---

[릴리스 노트](index.md) · [Core 0.2.1 릴리스 가이드](core-0.2.1.md)

<!-- locale-navigation -->

[English](../en-US/runtime-0.2.1.md) · [Deutsch](../de-DE/runtime-0.2.1.md) · [Español](../es-ES/runtime-0.2.1.md) · [Français](../fr-FR/runtime-0.2.1.md) · [Italiano](../it-IT/runtime-0.2.1.md) · [日本語](../ja-JP/runtime-0.2.1.md) · **한국어** · [Português](../pt-BR/runtime-0.2.1.md) · [Русский](../ru-RU/runtime-0.2.1.md) · [简体中文](../zh-CN/runtime-0.2.1.md) · [繁體中文](../zh-TW/runtime-0.2.1.md)
