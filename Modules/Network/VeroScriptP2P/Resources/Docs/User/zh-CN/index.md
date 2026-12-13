# 点对点消息

在同一个项目中安装与 Runtime 和目标匹配的 `vs-p2p` 和 `vs-datachannel` 包，其依赖包含 `vs-network`。指定项目和离线安装的方式见[包安装](../../../../../../../VeroScriptPackageManager/Resources/Docs/User/zh-CN/index.md)。原生绑定会在该项目的脚本中提供 `VS::P2P`。`VS::P2P::create_peer("", options)` 遵循 `p2p` 的[项目服务选择规则](../../../../../VeroScriptNetwork/Resources/Docs/User/zh-CN/index.md#backend-selection)。未配置默认后端时，会自动选用已启用的兼容后端。用 `VS::P2P::create_peer("datachannel", options)` 可显式选择 [DataChannel 后端](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/User/zh-CN/index.md)。

离线安装时，将匹配的 `vs-network`、`vs-p2p`、`vs-datachannel` 的 `.vspkg` 文件路径逐行写入 `p2p-packages.txt`，然后从项目目录执行 `veroscript install -r p2p-packages.txt --offline`。

## 建立连接并交换消息

1. 创建两个对等端。发起端先打开本地通道，再调用 `start_offer()`。只由一端发起，另一端应用收到的提议后生成应答。
2. 双方持续读取 `next_signal()`，直到返回 `nullptr`。通过应用的信令服务把类型、正文和媒体标识发给另一端，由对端原样传给 `apply_signal(kind, text, mid)`。类型 `0` 为 SDP 提议，`1` 为 SDP 应答，`2` 为 ICE 候选。SDP 的媒体标识为空，ICE 候选必须带媒体标识。把每条信令关联到正确的连接尝试。
3. 接收端轮询 `accept_channel()`，直到拿到通道。等 `is_open()` 为真后再发消息。`open_channel(label, protocol, true, -1, -1)` 请求有序、可靠传输。需要无序传输时传入 `false`。两项部分可靠性限制分别表示重传次数和毫秒数。选一项填 0 到 65,535，另一项保留 `-1`。
4. 文本使用 `send(data, false)`，字符串中的二进制字节使用 `send(data, true)`。接收队列为空时 `receive()` 返回 `nullptr`。收到消息后用 `data()` 和 `is_binary()` 读取内容及类型，用 `label()` 和 `protocol()` 区分通道。

将下面的单进程回环示例保存为项目中的 `main.vs`，在项目内执行 `veroscript main.vs`。示例在内存中转发信令，收到 `"hello"` 后以状态码 0 退出。跨进程使用时，用应用的信令连接替换内存转发。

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

## 限制与恢复

`make_peer_options()` 默认无 ICE 服务器，关闭仅中继模式，协商超时为 30 秒，单条消息上限为 64 KiB，每个通道缓冲上限为 1 MiB，接收队列最多容纳 256 条消息。`set_timeout_ms(ms)` 接受 1 到 3,600,000。`set_limits(message_bytes, buffer_bytes, pending_messages)` 的参数必须为正数，上限分别为 16 MiB、64 MiB 和 4,096，缓冲至少能容纳一条达到上限的消息。`add_ice_server(url)` 和 `set_relay_only(bool)` 受[后端 ICE 配置限制](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/User/zh-CN/index.md)约束。

`send()` 返回 `true` 表示本地已接受消息以供发送。返回 `false` 时本地容量不足，消息未入队。可以检查 `buffered_bytes()`，在通道仍打开时重试。通道未打开、已关闭或消息超过实际单条上限时会报告诊断。实际单条上限可能低于配置值。DataChannel 的接收队列溢出时会关闭通道，并通过 `failure()` 提供原因。

`state()` 返回 `0`（初始）、`1`（连接中）、`2`（已连接）、`3`（已断开）、`4`（失败）、`5`（已关闭）或 `6`（超时）。`path()` 返回 `0`（未知）、`1`（直连）或 `2`（中继）。协商时轮询 `state()`，用对等端或通道的 `failure()` 获取错误详情。协商超时从发起提议或处理远端提议时开始计时，协商完成后该时限不再约束已建立的连接。

通道的 `close()` 关闭单个通道，对等端的 `close()` 结束连接并关闭其通道。重连由应用协调双方调用 `restart()` 或重新创建对等端，然后打开新通道、交换新信令。重启成功会沿用配置、关闭旧通道、丢弃旧信令。信令服务也应丢弃属于旧连接的信令。如需重发应用数据，由应用负责。

## C++ SDK

用 `find_package(VeroScriptP2P CONFIG REQUIRED)` 查找 SDK，链接 `VeroScript::P2P` 并包含 `<VeroScriptP2P.h>`。将兼容的 `std::shared_ptr<const VeroScript::P2P::IService>` 及可选的 `FPeerOptions` 传给 `VeroScript::P2P::CreatePeer`。使用 `IPeer`、`FSignal` 和 `IChannel` 完成同样的提议、信令交换和通道操作。队列为空时，`NextSignal()` 和 `Receive()` 返回空的 optional，`AcceptChannel()` 返回空指针。`TrySend()` 的容量返回值与脚本接口一致。具体后端接入见 [DataChannel SDK 示例](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/User/zh-CN/index.md#cpp-sdk)。

## 移动端可选 SDK 支持（0.6.1）

除桌面目标外，P2P 现提供正式的 Android 与 iOS 可选移动 SDK（`MOBILE-01`）。它在基础移动 SDK 中默认关闭（OFF），按需与匹配的 DataChannel 移动 SDK 一并启用。

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](index.md) · [zh-TW](../zh-TW/index.md)
