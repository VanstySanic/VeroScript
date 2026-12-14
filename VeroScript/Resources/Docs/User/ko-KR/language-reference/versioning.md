# 버전 관리 및 호환성


버전 정보는 소스 파일, 바이트코드 캐시, 애플리케이션 패키지, 라이브러리 패키지 및 호스트 바인딩에 영향을 미칩니다. 배포에서는 이러한 모든 구성 요소에 대해 상호 호환되는 언어 및 런타임 버전을 사용해야 합니다.

다음을 사용하여 설치된 버전을 검사합니다.

```powershell
veroscript --version
```

## 파일 형식 호환성

Core 바이트코드 형식에는 별도의 버전이 있으며 `veroscript --version`은 네이티브 버전과 함께 이를 표시합니다. Interop C ABI는 `0.1.2`(`0x102`)입니다. WebAssembly는 독립적인 ABI `0.1.1`을 사용합니다. 바이트코드 로더는 형식 버전과 매직 값의 정확한 일치를 요구합니다. 이전 개발 빌드의 `.vsbc`, `.vsapp`, `.vslib` 파일은 소스에서 다시 빌드하십시오. 이전 바이너리와의 호환성은 제공하지 않습니다.

- `.vs`은 소스이며 일반적으로 일치하는 컴파일러에서 다시 확인해야 합니다.
- `.vsbc`은 바이트코드 캐시이므로 버전 간 배포 형식으로 처리하면 안 됩니다.
- `.vsapp`는 실행 가능한 애플리케이션 패키지이며 런타임 및 패키지 버전과 일치해야 합니다.
- `.vslib`은 공개 선언, 패키지 버전 및 런타임이 호환되어야 하는 라이브러리 패키지입니다.

버전 업그레이드 후 `--check`을 다시 실행하고, 패키지를 다시 빌드하고, AOT 또는 호스트 바인딩을 사용할 때 기본 아티팩트를 재생성하거나 유효성을 검사하십시오.

현재 길이와 선형 인덱스 API는 `int64`를 사용합니다. `--version`이 같은 제품 버전을 표시하더라도 이 변경 이전의 바이너리 패키지와 바이트코드 캐시는 다시 빌드하세요. 업그레이드할 때 일치하는 표준 라이브러리를 사용하고 AOT 결과물도 다시 생성하세요.

## 언어 경계

현재 구현에서는 스크립트 포인터 의미 체계를 제공하지 않습니다. 후행 `requires (...)` 절, `concept` 선언, `template<Concept T>` 단축 구문(문서화된 v1 범위 내), 가변 매크로용 `__VA_OPT__`, 람다 참조 캡처, 참조 반환 및 런타임 리플렉션은 공개 기능입니다. 그래픽 사용자 인터페이스는 핵심 런타임 외부에 있습니다. C++ 구문을 자동으로 사용할 수 있다고 가정하는 대신 구현된 기능 목록과 버전 참고 사항을 신뢰할 수 있는 것으로 간주하십시오.

## 호스트 바인딩 호환성

`find_package(VeroScript ...)`에는 설치된 SDK 패키지 버전을 지정합니다. 미리 빌드된 바인딩에는 빌드 시 사용한 SDK 버전과 빌드가 정확히 일치해야 할 수 있습니다. 설치 가능한 네이티브 패키지의 `requires.core`는 Runtime의 네이티브 버전을 확인합니다. 재사용하려면 기록된 ABI, 대상, 의존성 조건도 충족해야 합니다. [네이티브 패키지의 대상 요구사항](../../../../../../VeroScriptPackageManager/Resources/Docs/User/ko-KR/authoring.md#native-package-targets)

호스트 바인딩은 함수 이름뿐만 아니라 매개변수 유형, 반환 유형, 컨테이너 요소 유형, 키/값 유형 및 호스트 개체 수명에 따라 달라집니다. 이러한 경계가 변경되면 바인딩 카탈로그, 호스트 코드 및 스크립트 호출자를 함께 업데이트한 다음 확인 및 런타임 유효성 검사를 반복하세요.

## 아티팩트, 이미지 및 캐시 형식 경계

업그레이드나 배포 시 다음 네 계층을 구분합니다.

- **외부 `.vsapp` ZIP 컨테이너**: `veroscript-app.json`과 `veroscript-app.files.json`으로 검증되며 `requirements.coreVersion`의 대상 Core 정확 일치 및 의존성 락 식별자를 확인합니다. `source` 항목은 해당 Core로 컴파일되며, `compiled-image`(`program/entry.bin`)는 내장 `VSPK` 이미지도 함께 검증합니다.
- **내장 `VSPK` 바이너리 패키지 이미지**: `.vslib`와 컴파일된 `.vsapp` 항목이 사용하는 영구 고정 매직 `VSPK`(`1.1`). 비호환 구버전 아티팩트는 로드 전 거부되므로 소스에서 재빌드해야 합니다.
- **관리형 `.vsbc` 시작 캐시**: 영구 고정 매직 `VSBC`와 독립 바이트코드 버전(`0.7.1`). 오래된 `.vsbc` 시작 캐시는 자동으로 무효화되어 재생성됩니다.
- **로컬 `VSIC v3` 디스크 증분 캐시**: 선택적 모듈 단위 컴파일러 캐시(`mod_<sha256_24>.vsic`, `FormatVersion = 3`, `VEROSCRIPT_CORE_IMPLEMENTATION_ID` 및 SHA-256 다이제스트 검증; 컴파일 입력 증명 버전 `CompileInputProofVersion = 3`과 구분). 기존 `VSIC v1`/`v2` 샤드 및 불일치·손상·경고·쓰기 불가 시 조용히 메모리 내 컴파일로 폴백하며 `VSBC`, `VSPK`, C Interop ABI `0x102`를 변경하지 않습니다.

<!-- docs-navigation -->

---

[사용자 문서](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/ko-KR/index.md)

언어: [en-US](../../en-US/language-reference/versioning.md) · [de-DE](../../de-DE/language-reference/versioning.md) · [es-ES](../../es-ES/language-reference/versioning.md) · [fr-FR](../../fr-FR/language-reference/versioning.md) · [it-IT](../../it-IT/language-reference/versioning.md) · [ja-JP](../../ja-JP/language-reference/versioning.md) · [ko-KR](versioning.md) · [pt-BR](../../pt-BR/language-reference/versioning.md) · [ru-RU](../../ru-RU/language-reference/versioning.md) · [zh-CN](../../zh-CN/language-reference/versioning.md) · [zh-TW](../../zh-TW/language-reference/versioning.md)
