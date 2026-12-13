# 라이브러리와 애플리케이션 만들기

Build/Application을 지원하는 일치 CLI, 쓰기 가능한 저장소와 배포된 hello 예제가 필요합니다. 스크립트 콘텐츠만 사용하므로 네이티브 공급자 설치나 네트워크 서비스는 필요 없습니다.

`/absolute/hello`를 실제 절대 경로로 바꿉니다. Windows에서는 `C:/work/hello` 등을 사용합니다.

1. 매니페스트 링크에서 `hello` 예제를 찾으세요. 예제 디렉터리 전체를 앞에서 정한 쓰기 가능한 절대 경로로 복사하고 `src`와 `package`를 유지하세요. 계획을 확인한 다음 `release` 프로필로 `application` 대상을 빌드하세요. 필요한 라이브러리도 자동으로 빌드됩니다.

   [veroscript-build.json](../../../../../VeroScriptBuild/Resources/Examples/hello/veroscript-build.json)

```sh
veroscript build --path /absolute/hello --profile release --target application --plan --json
veroscript build --path /absolute/hello --profile release --target application
veroscript /absolute/hello/dist/release/portable/application/sample.vsapp
```

2. 계획은 사용자 단계를 실행하지 않고 의존 그래프를 보여줍니다. 성공하면 dist/release/portable/application/sample.vsapp와 라이브러리를 만들고 실행 결과는 result: 42, 종료값 0입니다. 계획/빌드 오류를 먼저 고치며 생성만으로 실행 성공을 판단하지 않습니다.

3. 라이브러리 답을 43으로 바꾸고 새 계획과 빌드를 진행합니다. 예상 출력은 result: 43입니다. 생성 컨테이너를 수정하지 말고 소스와 설정을 입력으로 유지합니다.

[Build](../../../../../VeroScriptBuild/Resources/Docs/User/ko-KR/index.md) · [Application](../../../../../VeroScriptApplication/Resources/Docs/User/ko-KR/index.md)

## 소스 입력

- [veroscript-build.json](../../../../../VeroScriptBuild/Resources/Examples/hello/veroscript-build.json)
- [src/main.vs](../../../../../VeroScriptBuild/Resources/Examples/hello/src/main.vs)
- [src/library.vs](../../../../../VeroScriptBuild/Resources/Examples/hello/src/library.vs)
- [package/veroscript-package.json](../../../../../VeroScriptBuild/Resources/Examples/hello/package/veroscript-package.json)
- [package/scripts/library.vs](../../../../../VeroScriptBuild/Resources/Examples/hello/package/scripts/library.vs)

## 잠금 외부 의존성 워크플로

잠긴 매니페스트로부터 첫 실행 시 외부 의존성을 설치하는 데스크톱 앱을 패키징하려면:

1. `veroscript-build.json`에 비 portable 구체 대상(`"platform": "host"`)을 지정하고 프로젝트 루트에 `veroscript-project.json`과 `veroscript.lock`을 둔 뒤 `"environment": {"mode": "external", "provision": "locked"}` 번들 대상을 추가합니다.
2. 번들을 빌드합니다(`veroscript build --path /absolute/project`).
3. 첫 실행 전 읽기 전용 검증(`--check`와 `--no-install`은 `--application-data-root`를 생성하지 않고 0이 아닌 코드로 종료), 콜드 실행, 웜 실행, 순수 소비 Runtime용 수동 내보내기를 차례로 확인합니다.

```sh
veroscript-runtime --check --offline --application-data-root /absolute/data-root /absolute/ext-locked.vsapp
veroscript-runtime --offline --application-data-root /absolute/data-root /absolute/ext-locked.vsapp -- arg1
veroscript-runtime --offline --no-install --application-data-root /absolute/data-root /absolute/ext-locked.vsapp -- arg1
veroscript-runtime --check --offline --application-data-root /absolute/data-root /absolute/ext-locked.vsapp

# 순수 소비 Runtime 수동 내보내기:
veroscript-runtime --export-dependencies /absolute/export-dir /absolute/ext-locked.vsapp
veroscript install --path /absolute/export-dir --locked --offline
veroscript-runtime --path /absolute/export-dir /absolute/ext-locked.vsapp -- arg1
```

예상 결과: 첫 `--check`는 `/absolute/data-root`를 만들지 않고 실패하며, 콜드 실행이 정확한 잠금 환경을 설치한 뒤 웜 실행과 두 번째 `--check`가 재설치 없이 성공합니다. `--export-dependencies`는 `veroscript-project.json`과 `veroscript.lock`을 내보냅니다.

<!-- docs-navigation -->

---

[튜토리얼](../index.md)

언어: [en-US](../../en-US/toolchain/23-application-build.md) · [de-DE](../../de-DE/toolchain/23-application-build.md) · [es-ES](../../es-ES/toolchain/23-application-build.md) · [fr-FR](../../fr-FR/toolchain/23-application-build.md) · [it-IT](../../it-IT/toolchain/23-application-build.md) · [ja-JP](../../ja-JP/toolchain/23-application-build.md) · [ko-KR](23-application-build.md) · [pt-BR](../../pt-BR/toolchain/23-application-build.md) · [ru-RU](../../ru-RU/toolchain/23-application-build.md) · [zh-CN](../../zh-CN/toolchain/23-application-build.md) · [zh-TW](../../zh-TW/toolchain/23-application-build.md)
