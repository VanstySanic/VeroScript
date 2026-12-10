# 버전 및 계약 레지스트리

이 문서는 VeroScript가 유지하는 6계층 버전 및 호환성 계약, 현재 0.5.1 기준 값, 정본 정의 위치, 그리고 업그레이드 트리거 조건을 정리합니다. 자동 일관성 검증은 `Resources/Tools/Packaging/tests/test_veroscript_version_contracts.py`에 있습니다.

## 6계층 계약 표

| 계층 | 계약 식별자 | 현재 0.5.1 값 | 정본 정의 위치 | 업그레이드 트리거 |
| --- | --- | --- | --- | --- |
| 1. 제품 버전 | `VEROSCRIPT_VERSION`, `nativeVersion`, 등록된 40개 비즈니스 및 각 매니페스트 | `0.5.1` (`{0, 5, 1}`, `Java` 포함 40개 비즈니스) | `VeroScript/Public/VeroScriptVersion.h`, `Resources/Tools/Packaging/ReleaseVersions.json`, `Modules/Multimedia/VeroScriptGui/Public/VeroScriptGuiVersion.h` | 모든 사용자 대상 릴리스. 제품 버전만으로 바이너리 형식이나 ABI 검증을 대체할 수 없습니다. |
| 2. 바이트코드 매직 및 독립 버전 | `VEROSCRIPT_BC_MAGIC`, `VEROSCRIPT_BC_VERSION`, `VEROSCRIPT_BYTECODE_LAYOUT` | 영구 고정 매직: `"VSBC"` (`0x43425356`); 버전: `0.5.1` (`{0, 5, 1}`); 레이아웃: `0xD5F91E6A8B704C32ull` | `VeroScript/Public/VeroScriptBytecode.h`, `VeroScript/Public/VeroScriptVersion.h`, `VeroScript/Public/VeroScriptBytecodeIO.h` | `VEROSCRIPT_BC_MAGIC`은 `"VSBC"`로 영구 고정됩니다. 명령어, 직렬화 스키마 또는 컴파일된 의미론 불변식이 바뀔 때 `VEROSCRIPT_BC_VERSION`을 올리고, 바이너리 레이아웃 변경 시 `VEROSCRIPT_BYTECODE_LAYOUT`을 갱신합니다. 이전 `.vsbc` 캐시는 자동 무효화 후 재구성됩니다. |
| 3. 바이너리 패키지 형식 | `VEROSCRIPT_PACKAGE_MAGIC`, `VEROSCRIPT_PACKAGE_FORMAT_MAJOR`, `VEROSCRIPT_PACKAGE_FORMAT_MINOR` | 영구 고정 매직: `"VSPK"` (`0x4B505356`); 형식: `1.1` | `VeroScript/Public/VeroScriptPackage.h` | `VSPK` 매직은 영구 고정됩니다. `.vslib`/`.vsapp` 컨테이너, 메타데이터 또는 의미론 경계 변경 시 버전을 올립니다(0.5.1에서 `1.0` -> `1.1`). |
| 4. C Interop ABI | `VS_INTEROP_ABI_VERSION` | `0x00000102` (ABI `0.1.2`) | `VeroScriptInterop/Public/VeroScriptInterop.h` (`VeroScriptInterop.def` 및 `VeroScriptInteropCHeaderTest.c`와 3방향 일치) | 공개 C ABI 심볼, 호출 규약, 구조체 레이아웃 또는 열거형 의미가 변경될 때만 올립니다. 0.5.1에서는 유지되며 언어 배포판은 `verify_bound_interop`으로 동일 빌드 결합을 검증합니다. |
| 5. Core 자동 해시 계약 | `VEROSCRIPT_JIT_PUBLIC_ABI`, `VEROSCRIPT_CORE_IMPLEMENTATION_ID`, `VEROSCRIPT_NATIVE_EXTENSION_CONTRACT` | 빌드 시 자동 계산되는 SHA-256 해시 | `VeroScript/CMakeLists.txt` -> `Generated/VeroScriptJitBuild.h` | 자동 계산(수동 편집 금지). 해시 대상 헤더·구현 변경 시 자동 갱신되어 Core/VM/AsmJit/네이티브 확장의 동일 빌드 일치를 보장합니다. |
| 6. Application / Runtime / Build / 패키지 락 매니페스트 | `veroscript-app.json`, `veroscript-app.files.json`, `veroscript-runtime.json`, `veroscript-build.json`, `veroscript-lock.json`, `PackageManagerCapabilityVersion`, `.vsbc.proof` | App/AppFiles/Runtime/Build: `"0.1.1"`; Package/Lock/InstallState/Deployment: `"0.2.1"`; Project/Component/Registry: `"0.1.1"`; 기능 버전: `"0.5.1"`; 캐시 증명: `"vs-env-proof-v1"` | `VeroScriptApplication/Resources/Schemas/*.schema.json`, `VeroScriptBuild/Resources/Schemas/veroscript-build.schema.json`, `VeroScriptPackageManager/Public/VeroScriptPackageContracts.h`, `VeroScriptPackageManager/Resources/Schemas/*.schema.json`, `Extensions/Language/Cpp/VeroScriptCpp/Private/VeroScriptEngineInternal.cpp` | 비호환 스키마·락·프로비저닝 규칙 변경 시 `formatVersion` 또는 증명 태그를 올립니다. 하위 호환 선택 필드는 현재 형식을 유지하고 기능을 명시적으로 선언합니다. |

## 검증 규칙

1. `VEROSCRIPT_BC_MAGIC`은 항상 `"VSBC"` (`0x43425356`)로 고정합니다.
2. 비호환 형식 경계는 구/신 리더 양방향 거부와 `.vsbc` 시작 캐시 자동 무효화·재구성으로 검증합니다.
3. 계약 수정 시 `python -m unittest discover -s Resources/Tools/Packaging/tests -p "test_veroscript_version_contracts.py"`를 실행합니다.

<!-- docs-navigation -->

---

[개발자 문서](index.md)

언어: [en-US](../en-US/version-contracts.md) · [fr-FR](../fr-FR/version-contracts.md) · [ja-JP](../ja-JP/version-contracts.md) · [ko-KR](version-contracts.md) · [zh-CN](../zh-CN/version-contracts.md) · [zh-TW](../zh-TW/version-contracts.md)
