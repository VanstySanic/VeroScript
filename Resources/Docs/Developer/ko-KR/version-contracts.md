# 버전 및 계약 레지스트리

이 문서는 VeroScript가 유지하는 6계층 버전 및 호환성 계약, 현재 0.8.1 기준 값, 정본 정의 위치, 그리고 업그레이드 트리거 조건을 정리합니다. 자동 일관성 검증은 `Resources/Tools/Packaging/tests/test_veroscript_version_contracts.py`에 있습니다.

## 6계층 계약 표

| 계층 | 계약 식별자 | 현재 0.8.1 값 | 정본 정의 위치 | 업그레이드 트리거 |
| --- | --- | --- | --- | --- |
| 1. 제품 버전 | `VEROSCRIPT_VERSION`, `nativeVersion`, 등록된 48개 비즈니스 및 각 매니페스트 | `0.8.1` (`{0, 8, 1}`, `Java`, `Media`, `CEF`, `WebView`, `GuiMedia`, `GuiCEF`, `GuiWebView` 포함 48개 비즈니스) | `VeroScript/Public/VeroScriptVersion.h`, `Resources/Tools/Packaging/ReleaseVersions.json`, `Modules/Multimedia/VeroScriptGui/Public/VeroScriptGuiVersion.h` | 모든 사용자 대상 릴리스. 제품 버전만으로 바이너리 형식이나 ABI 검증을 대체할 수 없습니다. |
| 2. 바이트코드 매직 및 독립 버전 | `VEROSCRIPT_BC_MAGIC`, `VEROSCRIPT_BC_VERSION`, `VEROSCRIPT_BYTECODE_LAYOUT` | 영구 고정 매직: `"VSBC"` (`0x43425356`); 버전: `0.7.1` (`{0, 7, 1}`) (0.8.1에서 변경 없음); 레이아웃: `0x71C4B8E29A530F61ull` | `VeroScript/Public/VeroScriptBytecode.h`, `VeroScript/Public/VeroScriptVersion.h`, `VeroScript/Public/VeroScriptBytecodeIO.h` | `VEROSCRIPT_BC_MAGIC`은 `"VSBC"`로 영구 고정됩니다. 명령어, 직렬화 스키마 또는 컴파일된 의미론 불변식이 바뀔 때 `VEROSCRIPT_BC_VERSION`을 올리고, 바이너리 레이아웃 변경 시 `VEROSCRIPT_BYTECODE_LAYOUT`을 갱신합니다. 이전 `.vsbc` 캐시는 자동 무효화 후 재구성됩니다. |
| 3. 바이너리 패키지 이미지(`VSPK`) | `VEROSCRIPT_PACKAGE_MAGIC`, `VEROSCRIPT_PACKAGE_FORMAT_MAJOR`, `VEROSCRIPT_PACKAGE_FORMAT_MINOR` | 영구 고정 매직: `"VSPK"` (`0x4B505356`); 형식: `1.1` | `VeroScript/Public/VeroScriptPackage.h` | `VSPK` 매직은 영구 고정됩니다. `.vslib` 및 컴파일된 `.vsapp`의 `program/entry.bin` 이미지를 규정합니다(계층 6의 외부 `.vsapp` ZIP 매니페스트 및 계층 2의 `.vsbc` 시작 캐시와 구분). 비호환 이미지는 로드 전 거부되며 소스에서 재빌드해야 합니다. |
| 4. C Interop ABI | `VS_INTEROP_ABI_VERSION`, `veroscript/interop-identity.json` (`REL-05`) | `0x00000102` (ABI `0.1.2`); Python wheel 사이드카 `veroscript/interop-identity.json` | `VeroScriptInterop/Public/VeroScriptInterop.h` (`VeroScriptInterop.def` 및 `VeroScriptInteropCHeaderTest.c`와 3방향 일치) | 공개 C ABI 심볼, 호출 규약, 구조체 레이아웃 또는 열거형 의미가 변경될 때만 올립니다. 0.8.1에서는 유지되며 언어 배포판은 `verify_bound_interop`으로 동일 빌드 결합을 검증하고, Python wheel은 `veroscript/interop-identity.json`(`REL-05`)을 포함해 내장 네이티브 Interop 정체성을 고정합니다. |
| 5. Core 자동 해시 계약 | `VEROSCRIPT_JIT_PUBLIC_ABI`, `VEROSCRIPT_CORE_IMPLEMENTATION_ID`, `VEROSCRIPT_NATIVE_EXTENSION_CONTRACT` | 빌드 시 자동 계산되는 SHA-256 해시 | `VeroScript/CMakeLists.txt` -> `Generated/VeroScriptJitBuild.h` | 자동 계산(수동 편집 금지). 해시 대상 헤더·구현 변경 시 자동 갱신되어 Core/VM/AsmJit/네이티브 확장의 동일 빌드 일치를 보장합니다. |
| 6. Application ZIP 매니페스트, Runtime, Build 및 패키지 락 매니페스트 | `veroscript-app.json`, `veroscript-app.files.json`, `veroscript-runtime.json`, `veroscript-build.json`, `veroscript-lock.json`, `PackageManagerCapabilityVersion`, `CompileInputProofVersion`, Build `cacheRevision`, 메모리 내 재사용 키, C++ `.vsbc` 캐시 키 및 증명 사이드카 | App/AppFiles/Runtime/Build: `"0.1.1"`; Package/Lock/InstallState/Deployment: `"0.2.1"`; Project/Component/Registry: `"0.1.1"`; 기능 버전: `"0.8.1"`; `CompileInputProofVersion = 3`; Build `cacheRevision = 7`; 메모리 키: `vs-prep-v2`, `vs-pqs-v3`, `proof:v3`; C++ 파일 캐시 키: `"vs-env-vsbc-v2"`, 증명 사이드카: `"vs-env-proof-v1"` (`ver=3`) | `VeroScriptApplication/Resources/Schemas/*.schema.json`, `VeroScriptBuild/Resources/Schemas/veroscript-build.schema.json`, `VeroScriptPackageManager/Public/VeroScriptPackageContracts.h`, `VeroScriptPackageManager/Resources/Schemas/*.schema.json`, `VeroScript/Public/VeroScriptCompileInputs.h`, `VeroScriptBuild/Private/VeroScriptBuild.cpp`, `Extensions/Language/Cpp/VeroScriptCpp/Private/VeroScriptEngineInternal.cpp` | 외부 `.vsapp` ZIP 컨테이너는 스키마, `requirements.coreVersion` 대상 Core 일치, 의존성 락 식별자를 검증합니다(`source` 항목은 해당 Core로 컴파일, `compiled-image`는 계층 3 `VSPK`도 검증). 비호환 스키마·캐시·증명 규칙 변경 시 태그(`vs-env-vsbc-v2`, `vs-env-proof-v1`, `CompileInputProofVersion`, `cacheRevision`)를 올립니다. |

## 디스크 증분 캐시(`CORE-11`, `VSIC v3`)

`CORE-11` 및 `INC-01..06`은 `.vsbc` 시작 캐시, `.vslib`/`.vsapp`(`VSPK`) 이미지, 외부 `.vsapp` ZIP 컨테이너와 독립된 로컬 디스크 증분 컴파일 캐시를 유지합니다.

- **샤드 구조 및 헤더**: 모듈별 `mod_<sha256_24>.vsic` 파일에 `Magic = "VSIC"`, `FormatVersion = 3`, `VEROSCRIPT_CORE_IMPLEMENTATION_ID` 계약 문자열, SHA-256 페이로드 다이제스트, 그리고 `ProofFormatVersion`, `ProgramSurfaceDigest`, `ParameterScopeDigest`, 전체 지역 정적 상수 메타데이터 및 전이적 컴파일 타임 의존성 증명을 포함한 원시 포인터 없는 `FRelocatableFunctionRecord` 항목을 기록합니다. 기존 `VSIC v1` 및 `VSIC v2` 샤드는 자동으로 무효화되어 깔끔하게 업그레이드됩니다.
- **영속화, 축출 및 세션 예산**: 임시 파일 생성 후 원자적 이름 변경으로 기록합니다. 디렉터리 크기는 `FCompileOptions::IncrementalCacheMaxBytes`(기본 `64 MiB`) 상한에 따라 수정 시각(mtime) 기준으로 축출하며, `FCompileReuseSession`은 `FCompileReuseSessionOptions`(PIMPL 생성자 오버로드)를 통해 구성 가능한 메모리 내 재사용 예산을 지원합니다.
- **무음 메모리 폴백**: 계약/버전 불일치, 샤드 손상, `Cacheable = false` 컴파일 프로세서, 컴파일 경고, 읽기 전용/쓰기 불가 캐시 디렉터리 시 자동으로 무효화하거나 조용히 메모리 내 컴파일로 폴백합니다.
- **동결된 ABI/형식 경계**: `VSIC v3`는 로컬 캐시 전용 계약이며 동결된 `VSBC` 바이트코드 형식, `.vsapp`/`.vslib`(`VSPK`) 구조 또는 C Interop ABI `0x102`를 변경하지 않습니다.

## 동적 GUI 확장 브리지 ABI (`GUI-28`)

동적으로 로드되는 `vs-gui-*` 확장 패키지(`VeroScriptGuiMedia`, `VeroScriptGuiCEF`, `VeroScriptGuiWebView`)는 `Modules/Multimedia/VeroScriptGui/Public/VeroScriptGuiExtensionBridge.h`에 정의된 브리지를 통해 `VeroScriptGui`에 결합합니다.

- **진입점 및 버전**: 확장은 `veroscript_gui_extension_query`(`GuiExtensionQuerySymbol`)를 내보내며 `FGuiExtensionHostBridge`와 `FGuiExtensionDescriptor` 모두에서 `GuiExtensionBridgeAbiVersion = 1`을 검증합니다.
- **바이너리 호환성 지문**: `FGuiExtensionDescriptor`는 `PointerSize`(`sizeof(void*)`)와 `GetGuiExtensionAbiFingerprint()`가 반환하는 `BuildAbiFingerprint`(컴파일러, CRT/표준 라이브러리, 포인터 폭)를 함께 전달하여 불일치하는 확장 바이너리를 초기화 전에 거부합니다.

## 검증 규칙

1. `VEROSCRIPT_BC_MAGIC`은 항상 `"VSBC"` (`0x43425356`)로 고정합니다.
2. 비호환 형식 경계는 구/신 리더 양방향 거부와 `.vsbc` 시작 캐시 자동 무효화·재구성으로 검증합니다.
3. 계약 수정 시 `python -m unittest discover -s Resources/Tools/Packaging/tests -p "test_veroscript_version_contracts.py"`를 실행합니다.

<!-- docs-navigation -->

---

[개발자 문서](index.md)

언어: [en-US](../en-US/version-contracts.md) · [de-DE](../de-DE/version-contracts.md) · [es-ES](../es-ES/version-contracts.md) · [fr-FR](../fr-FR/version-contracts.md) · [it-IT](../it-IT/version-contracts.md) · [ja-JP](../ja-JP/version-contracts.md) · [ko-KR](version-contracts.md) · [pt-BR](../pt-BR/version-contracts.md) · [ru-RU](../ru-RU/version-contracts.md) · [zh-CN](../zh-CN/version-contracts.md) · [zh-TW](../zh-TW/version-contracts.md)
