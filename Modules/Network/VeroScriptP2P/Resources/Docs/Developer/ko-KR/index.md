# P2P 프런트엔드 유지 관리

`VeroScriptP2P.h`는 제공자에 독립적인 C++ 계약을 정의합니다. `p2p` 서비스는 `veroscript.p2p.data-transport` 버전 `0.1.1`을 사용합니다. 모듈 버전과 별도로 관리하세요. `CreatePeer`는 제공자를 유지하고 피어 작업을 직렬화합니다. 반환된 채널도 제공자에 대한 참조를 따로 유지합니다. 재시작 시 새 전송 객체를 만든 뒤 기존 연결을 닫습니다.

`VEROSCRIPT_BUILD_P2P`를 켜면 프런트엔드를 빌드합니다. [DataChannel 제공자](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/Developer/ko-KR/index.md)는 이를 의존성으로 활성화하고 전송 기능을 별도로 등록합니다. `VEROSCRIPT_NETWORK_BUILD_BINDINGS`를 켠 경우 같은 Core 빌드에 맞는 CMake `Bindings` 구성 요소를 요청합니다. `Resources/Localization`의 모든 언어에 `p2p.binding`과 `{0}` 인수를 유지합니다.

모듈 패키지 및 SDK 소비 검사는 `Resources/Tests/PeerExchange.vs`로 자동 및 명시적 백엔드 선택, 텍스트 및 바이너리 교환, 채널 닫기를 확인합니다. 공통 등록 및 리소스는 [Network 유지 관리 안내](../../../../../VeroScriptNetwork/Resources/Docs/Developer/ko-KR/index.md)를 참조하세요.

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
