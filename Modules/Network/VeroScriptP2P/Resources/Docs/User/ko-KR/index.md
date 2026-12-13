# 피어 간 메시징

Runtime과 대상에 맞는 `vs-p2p` 및 `vs-datachannel` 패키지를 같은 프로젝트에 설치합니다. 의존성에는 `vs-network`가 포함됩니다. 프로젝트 지정 및 오프라인 설치는 [패키지 설치](../../../../../../../VeroScriptPackageManager/Resources/Docs/User/ko-KR/index.md)를 참조하세요. 네이티브 바인딩이 해당 프로젝트의 스크립트에 `VS::P2P`를 제공합니다. `VS::P2P::create_peer("", options)`는 `p2p`의 [프로젝트 서비스 선택 규칙](../../../../../VeroScriptNetwork/Resources/Docs/User/ko-KR/index.md#backend-selection)을 따릅니다. 기본값이 없으면 활성화된 호환 백엔드를 자동으로 선택합니다. `VS::P2P::create_peer("datachannel", options)`로 [DataChannel 백엔드](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/User/ko-KR/index.md)를 명시할 수 있습니다.

오프라인 설치의 경우 일치하는 `vs-network`, `vs-p2p` 및 `vs-datachannel`의 `.vspkg` 경로를 `p2p-packages.txt`에 한 줄에 하나씩 적습니다. 프로젝트 디렉터리에서 `veroscript install -r p2p-packages.txt --offline`를 실행합니다.

## 연결하고 메시지 교환하기

1. 양쪽 피어를 만듭니다. 제안을 시작하는 피어는 먼저 로컬 채널을 연 뒤 `start_offer()`를 호출합니다. 한쪽만 제안하며, 상대는 수신한 제안을 적용할 때 응답을 만듭니다.
2. 각 피어에서 `nullptr`가 나올 때까지 `next_signal()`을 읽습니다. 애플리케이션의 시그널링 서비스로 종류, 텍스트 및 미디어 ID를 상대에 보내고, 상대는 그대로 `apply_signal(kind, text, mid)`에 전달합니다. 종류는 SDP 제안 `0`, SDP 응답 `1`, ICE 후보 `2`입니다. SDP에는 빈 미디어 ID를 쓰고, ICE 후보에는 미디어 ID가 필요합니다. 각 신호를 올바른 연결 시도에 연결하세요.
3. 수신 측은 채널을 받을 때까지 `accept_channel()`을 폴링합니다. `is_open()`이 참일 때 전송합니다. `open_channel(label, protocol, true, -1, -1)`은 순서를 보장하는 신뢰성 있는 전송을 요청합니다. 순서가 필요 없다면 `false`를 사용합니다. 부분 신뢰성이 필요하면 재전송 횟수와 수명(밀리초) 중 한 값을 0~65,535로 지정하고 다른 값은 `-1`로 둡니다.
4. 텍스트는 `send(data, false)`로, 문자열 안의 바이너리 바이트는 `send(data, true)`로 전송합니다. 수신 큐가 비어 있으면 `receive()`는 `nullptr`를 반환합니다. 수신 메시지의 `data()` 및 `is_binary()`를 읽고, `label()`과 `protocol()`로 채널을 구분합니다.

아래의 단일 프로세스 루프백 예제를 프로젝트의 `main.vs`로 저장하고, 프로젝트에서 `veroscript main.vs`를 실행합니다. 신호를 메모리에서 전달하며 `"hello"`를 받으면 종료 코드 0으로 끝납니다. 별도 프로세스에서는 메모리 전달을 애플리케이션의 시그널링 전송으로 바꾸세요.

```cpp
void forward_signals(VS::P2P::peer source, VS::P2P::peer destination)
{
	for (int index = 0; index < 256; ++index)
	{
		VS::P2P::signal message = source.next_signal();
		if (message == nullptr)
		{
			return;
		}
		destination.apply_signal(message.kind(), message.text(), message.mid());
	}
}

int main()
{
	VS::P2P::peer_options options = VS::P2P::make_peer_options();
	options.set_timeout_ms(5000);
	VS::P2P::peer first = VS::P2P::create_peer("", options);
	VS::P2P::peer second = VS::P2P::create_peer("datachannel", options);
	VS::P2P::channel outgoing = first.open_channel("demo", "", true, -1, -1);
	first.start_offer();

	VS::P2P::channel incoming = nullptr;
	for (int attempt = 0; attempt < 5000; ++attempt)
	{
		forward_signals(first, second);
		forward_signals(second, first);
		if (incoming == nullptr)
		{
			incoming = second.accept_channel();
		}
		if (incoming != nullptr && incoming.is_open() && outgoing.is_open())
		{
			break;
		}
		std::this_thread::sleep(1);
	}
	assert(incoming != nullptr && incoming.is_open() && outgoing.is_open());

	bool sent = outgoing.send("hello", false);
	assert(sent);
	VS::P2P::message received = nullptr;
	for (int attempt = 0; attempt < 5000; ++attempt)
	{
		received = incoming.receive();
		if (received != nullptr)
		{
			break;
		}
		std::this_thread::sleep(1);
	}
	assert(received != nullptr && received.data() == "hello" && !received.is_binary());
	first.close();
	second.close();
	return 0;
}
```

## 제한과 복구

`make_peer_options()`의 기본값은 ICE 서버 없음, 릴레이 전용 모드 비활성화, 협상 제한 시간 30초, 메시지당 64 KiB, 채널당 버퍼 1 MiB 및 수신 큐 256개입니다. `set_timeout_ms(ms)`는 1~3,600,000을 받습니다. `set_limits(message_bytes, buffer_bytes, pending_messages)`의 값은 각각 양수이며 상한은 16 MiB, 64 MiB 및 4,096개입니다. 버퍼에 최대 크기 메시지가 한 개 이상 들어가야 합니다. `add_ice_server(url)`과 `set_relay_only(bool)`에는 [백엔드 설정 제한](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/User/ko-KR/index.md)이 적용됩니다.

`send()`가 `true`를 반환하면 메시지를 로컬에서 전송용으로 받아들인 것입니다. `false`를 반환하면 로컬 전송 용량이 부족하여 큐에 넣지 못한 것입니다. `buffered_bytes()`를 확인하고 채널이 열려 있는 동안 다시 시도할 수 있습니다. 열리지 않았거나 이미 닫힌 채널에서 전송하거나 실제 메시지 크기 상한을 넘으면 진단이 발생합니다. 실제 크기 상한은 설정값보다 작을 수 있습니다. DataChannel의 수신 큐가 넘치면 채널을 닫으며 `failure()`에서 이유를 확인할 수 있습니다.

`state()`는 `0`(초기), `1`(연결 중), `2`(연결됨), `3`(연결 끊김), `4`(실패), `5`(닫힘) 또는 `6`(시간 초과)를 반환합니다. `path()`는 `0`(알 수 없음), `1`(직접) 또는 `2`(릴레이)를 반환합니다. 협상 중에 `state()`를 폴링하고, 문제가 있으면 피어나 채널의 `failure()`를 확인합니다. 제한 시간은 제안을 시작하거나 상대 제안의 처리를 시작할 때부터 적용되며 연결이 성립하면 끝납니다.

채널의 `close()`는 해당 채널을 닫고, 피어의 `close()`는 연결과 연결에 속한 채널을 닫습니다. 다시 연결하려면 애플리케이션에서 양측을 조율해 `restart()`를 호출하거나 새 피어를 만든 뒤, 새 채널을 열고 새 신호를 교환합니다. 재시작에 성공하면 기존 옵션을 유지하고 이전 채널을 닫으며 이전 신호를 버립니다. 시그널링 서비스에서도 이전 연결의 신호를 폐기하세요. 데이터 재전송이 필요하면 애플리케이션에서 직접 처리합니다.

## C++ SDK

`find_package(VeroScriptP2P CONFIG REQUIRED)`로 찾은 `VeroScript::P2P`를 링크하고 `<VeroScriptP2P.h>`를 포함합니다. `VeroScript::P2P::CreatePeer`에 호환되는 `std::shared_ptr<const VeroScript::P2P::IService>`와 필요한 경우 `FPeerOptions`를 전달합니다. `IPeer`, `FSignal`, `IChannel`로 같은 순서의 제안, 시그널링 및 채널 작업을 수행합니다. 큐가 비어 있으면 `NextSignal()`과 `Receive()`는 빈 optional을, `AcceptChannel()`은 널 포인터를 반환합니다. `TrySend()`는 스크립트와 같은 방식으로 용량 부족을 알립니다. [DataChannel SDK 예제](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/User/ko-KR/index.md#cpp-sdk)에서 실제 연결 방법을 확인할 수 있습니다.

## 모바일 선택 SDK 지원 (0.6.1)

데스크톱 대상 외에도 P2P는 Android 및 iOS용 공식 선택 모바일 SDK로 제공됩니다(`MOBILE-01`). 기본 모바일 SDK에서는 기본적으로 비활성화(OFF)되며, 일치하는 DataChannel 모바일 SDK와 함께 선택적으로 포함합니다.

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
