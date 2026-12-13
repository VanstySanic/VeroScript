# JSON

`vs-json` · `VS::Json` · `VeroScript::Json`

- [JSON 참조](Reference/README.md)
- [C++ 형식 매핑](Reference/native-mapping.md)
- [스크립트 객체 매핑](Reference/script-mapping.md)
- [닫힌 다형 매핑](Reference/polymorphic-mapping.md)
- [Schema 주석 보고서](Reference/schema-annotations.md)
- [Schema 형식과 방언](Reference/schema-formats.md)
- [진단과 현지화](Reference/diagnostics.md)

## 스트리밍 Reader 계약 및 선택적 Schema 빌드 옵션 (0.6.1)

- **스트리밍 `JsonReader` 엄격 검증 (`JSON-01`)**: 공개 스트리밍 `FReader`와 스크립트 스트림 API는 중복 키 정책으로 `Reject`와 `ReportAll`만 허용하며, DOM 전용 `KeepFirst`/`KeepLast`는 첫 이벤트 전에 명시적으로 거부합니다(DOM 파싱은 `Reject`/`KeepFirst`/`KeepLast` 유지). `TokenBytes` 예산 검사는 숫자의 첫 바이트에도 적용됩니다(`TokenBytes = 0`은 `"0"` 거부).
- **선택적 Schema 검증 빌드 (`JSON-02`)**: `VEROSCRIPT_JSON_BUILD_SCHEMA`는 기본값이 `ON`입니다(공식 `vs-json` 패키지와 SDK는 전체 Schema 검증 포함). 임베디드 소스 빌드에서 `VEROSCRIPT_JSON_BUILD_SCHEMA=OFF`로 설정하면 `compile_schema` 등 검증 API와 검증 전용 의존성을 제거하면서 JSON 값/파싱/직렬화/스트림/Pointer/Patch, C++/스크립트 매핑, Schema 문서 생성(`TryMappingSchema`, `converter<T>::schema()`)을 유지할 수 있습니다.

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
