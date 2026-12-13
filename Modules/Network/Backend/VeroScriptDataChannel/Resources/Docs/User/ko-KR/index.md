# WebRTC DataChannel 백엔드

선택 사항인 `vs-datachannel` 패키지는 WebRTC 데이터 채널로 텍스트와 바이너리를 교환하는 [P2P](../../../../../../VeroScriptP2P/Resources/Docs/User/ko-KR/index.md) 백엔드 `datachannel`을 제공합니다. `vs-p2p` 및 의존 패키지와 같은 프로젝트에 설치하거나 활성화합니다. 피어를 만들 때 `"datachannel"`을 명시하려면 프로젝트에서 호환 제공자가 활성화되어 있어야 합니다.

## 시그널링과 연결 경로

애플리케이션이 자체 시그널링 서비스를 제공해 SDP 제안과 응답 및 ICE 후보를 교환합니다. 이 서비스는 데이터 채널 및 ICE 서버와 별개입니다. 피어를 만들기 전에 각 피어의 네트워크 상황에 맞춰 `add_ice_server(url)`을 사용합니다.

ICE URL과 릴레이 정책은 피어별 옵션으로 지정합니다. 제공자는 프로젝트 서비스에 비어 있지 않은 설정을 전달하면 거부합니다.

- **직접 연결.** ICE 서버를 지정하지 않으면 로컬에서 사용 가능한 주소로 직접 연결을 시도할 수 있습니다. 연결 가능 여부는 양쪽 네트워크와 방화벽에 따라 달라집니다.
- **STUN.** `stun:stun.example:3478` 같은 서버로 외부에 보이는 주소를 확인하여 직접 연결 ICE 경로를 시도할 수 있습니다. 애플리케이션 메시지는 STUN을 거치지 않습니다.
- **TURN.** ICE가 릴레이 경로를 선택하면 별도로 운영되는 연결 가능한 TURN 서비스가 데이터를 중계합니다. 인증이 필요한 UDP TURN을 사용합니다. 예를 들어 `turn:USER:PASSWORD@turn.example:3478`에 실제 호스트와 자격 증명을 지정합니다. 릴레이 전용으로 사용하려면 `set_relay_only(true)`를 설정하고 이 정책을 적용하는 각 피어에 TURN 서버를 설정합니다.

이 백엔드는 STUN 서버 한 대와 TURN 서버 두 대까지 지원합니다. TCP 및 TLS를 통한 TURN은 사용할 수 없습니다. ICE URL의 길이는 최대 2,048바이트입니다. 피어당 활성 채널은 수락을 기다리는 수신 채널을 포함해 최대 32개입니다. 로컬 신호 큐와 SDP를 기다리는 원격 후보 큐는 각각 최대 256개입니다. SDP는 최대 128 KiB, ICE 후보는 최대 2,048바이트, 미디어 ID는 최대 256바이트입니다. 협상 결과에 따라 실제 전송 메시지 크기 제한이 설정값보다 작을 수 있습니다.

연결이 성립한 후 `path()`를 확인합니다. `1`은 직접 연결(STUN을 통해 찾은 직접 경로 포함), `2`는 릴레이, `0`은 알 수 없는 경로입니다. 연결 복구와 전송 용량 관리는 [P2P 안내](../../../../../../VeroScriptP2P/Resources/Docs/User/ko-KR/index.md)를 참조하세요.

P2P와 DataChannel은 데스크톱용 패키지로 제공되며, 0.6.1에서는 Android 및 iOS용 선택 모바일 SDK도 제공됩니다(아래 참조). 네이티브 모듈 및 SDK 사용 프로그램 테스트는 Windows x64, WoW64의 Windows x86, WSL의 AlmaLinux 9.6 x64, macOS x64(Intel)에서 실행했습니다. Windows x64와 x86 후보는 패키지 설치, CLI 및 LSP 테스트도 통과했습니다. Windows ARM64는 교차 빌드, SDK 링크 및 SDK 아카이브 검증을 마쳤습니다. Windows ARM64, Apple Silicon과 나머지 데스크톱 아키텍처에서의 실행 검증은 아직 남아 있습니다. STUN과 TURN 테스트에는 로컬 서비스를 사용했습니다. 공용 인터넷의 NAT를 경유하는 배포는 아직 검증되지 않았습니다. 이 결과는 실제로 테스트한 빌드에 적용됩니다.

<a id="cpp-sdk"></a>

## 네이티브 C++ SDK

호환되는 DataChannel SDK와 여기에 필요한 P2P 및 Network SDK를 사용합니다. CMake에서 SDK 설치 경로를 찾을 수 있게 한 뒤 기존 실행 파일 타깃을 연결합니다.

```cmake
find_package(VeroScriptDataChannel CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::DataChannel)
```

실제 제공자를 P2P 프런트엔드에 전달합니다. 이 예제는 로컬 채널을 열고 제안을 시작합니다. 피어와 채널 핸들을 유지하고 메시지를 보내기 전에 원격 피어와 `FSignal` 값을 교환합니다.

```cpp
#include <VeroScriptDataChannel.h>

int main()
{
	using namespace VeroScript;
	auto Peer = P2P::CreatePeer(DataChannel::CreateService());
	P2P::FChannelOptions Options;
	Options.Label = "native-sdk";
	auto Channel = Peer->OpenChannel(Options);
	Peer->StartOffer();

	// Keep Peer and Channel alive while exchanging signals and messages.
	Peer->Close();
}
```

CMake 타깃을 링크하면 P2P SDK 의존성이 포함됩니다. 배포 시 프로세스에서 설치한 DataChannel 공유 라이브러리와 런타임 의존성을 로드할 수 있게 하세요. 호스트에서 스크립트 바인딩도 로드하는 경우에만 해당 바인딩 구성 요소가 필요합니다.

## 모바일 선택 SDK 지원 (0.6.1)

DataChannel은 Android 및 iOS용 공식 선택 모바일 SDK로도 제공됩니다(`MOBILE-01`, 기본 모바일 SDK에서는 기본값 OFF). Android 16 KiB 페이지 크기 ABI 빌드와 iOS 기기/시뮬레이터 슬라이스를 포함합니다.

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
