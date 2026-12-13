# DataChannel 백엔드 유지 관리

`VeroScriptDataChannel`은 WebRTC 전송과 [P2P 계약](../../../../../../VeroScriptP2P/Resources/Docs/Developer/ko-KR/index.md)에 대한 `datachannel` 제공자 등록을 맡습니다. 제공자 수명은 피어 및 채널과 별도로 관리하세요. 콜백이나 종료 처리를 변경할 때 활성 채널, 신호 및 수신 큐 제한을 보존합니다. ICE 설정은 각 피어의 옵션에서 읽습니다.

`VEROSCRIPT_BUILD_DATACHANNEL`을 켜면 네이티브 공유 라이브러리와 P2P 및 Network를 함께 빌드합니다. 고정된 libdatachannel 소스와 OpenSSL 3.0 이상을 사용하며 libdatachannel의 미디어 및 WebSocket 기능을 끕니다. 소스 목록, 패치 및 의존성 라이선스를 제공자 패키지에 보존하세요. 스크립트 바인딩을 구성할 때는 동일한 Core 빌드에 맞는 CMake `Bindings` 구성 요소를 요청합니다.

`VeroScriptP2PDirectTests`와 `VeroScriptP2PTurnTests`는 루프백 및 로컬 릴레이를 확인합니다. 릴리스 검토에 SDK 및 설치된 패키지 소비 검사를 포함해 실제 로더와 의존성 배치를 확인하세요.

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
