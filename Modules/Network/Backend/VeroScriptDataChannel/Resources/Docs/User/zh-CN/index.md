# WebRTC DataChannel 后端

可选的 `vs-datachannel` 包为 [P2P](../../../../../../VeroScriptP2P/Resources/Docs/User/zh-CN/index.md) 提供 `datachannel` 后端，用于通过 WebRTC 数据通道收发文本和二进制消息。将它与 `vs-p2p` 及其依赖安装或启用在同一个项目中。创建对等端时若显式指定 `"datachannel"`，该项目必须已启用兼容的提供者。

## 信令与连接路径

应用自行提供信令服务，用于交换 SDP 提议、应答和 ICE 候选。信令服务独立于数据通道和 ICE 服务器。创建对等端前，按各端的网络情况通过 `add_ice_server(url)` 配置。

在各对等端的选项中指定 ICE URL 和中继策略。提供者会拒绝非空的项目服务配置。

- **直连。** 未配置 ICE 服务器时，后端可使用本地可用地址尝试直连。能否建立连接取决于两端的网络和防火墙。
- **STUN。** 如 `stun:stun.example:3478`，帮助对等端发现对外地址，供 ICE 尝试直连。应用消息不通过 STUN 传输。
- **TURN。** ICE 选中中继路径时，由独立部署且可访问的 TURN 服务转发数据。使用带认证的 UDP TURN，例如 `turn:USER:PASSWORD@turn.example:3478`，并替换为实际部署的主机和凭据。需要仅中继时设置 `set_relay_only(true)`，并为应用该策略的每一端配置一台 TURN 服务器。

此后端最多接受一台 STUN 和两台 TURN 服务器，支持 UDP TURN。TCP 和 TLS 方式不可用。ICE URL 最长 2,048 字节。每个对等端最多有 32 个活动通道，包含等待接收的入站通道。本地信令队列与等待 SDP 的远端候选队列各有 256 条上限。SDP 最长 128 KiB，ICE 候选最长 2,048 字节，媒体标识最长 256 字节。协商出的消息大小上限可能使实际发送上限低于配置值。

连接建立后读取 `path()`。值 `1` 为直连（包括借助 STUN 找到的直连），`2` 为中继，`0` 为未知。恢复连接及处理发送容量见 [P2P 指南](../../../../../../VeroScriptP2P/Resources/Docs/User/zh-CN/index.md)。

P2P 和 DataChannel 默认作为桌面端模块包发布，0.6.1 另提供可选的 Android 与 iOS 移动 SDK（见下文）。原生模块与 SDK 消费测试已在 Windows x64、WoW64 下的 Windows x86、WSL 中的 AlmaLinux 9.6 x64 和 macOS x64（Intel）实际运行。Windows x64 和 x86 的候选包还通过了安装、CLI 和 LSP 检查。Windows ARM64 已通过交叉构建、SDK 链接和归档检查。Windows ARM64、Apple Silicon 和其余桌面架构的设备运行仍待验证。STUN 与 TURN 测试使用本地服务，公网 NAT 部署尚未验证。 这些结果仅适用于实际测试过的构建。

<a id="cpp-sdk"></a>

## 原生 C++ SDK

使用兼容的 DataChannel SDK，以及它所依赖的 P2P 和 Network SDK。让 CMake 能找到 SDK 安装前缀，再将已有的可执行目标链接到 SDK。

```cmake
find_package(VeroScriptDataChannel CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::DataChannel)
```

将具体提供者交给 P2P 前端。下面的示例打开本地通道并开始发起提议。请保留对等端和通道句柄，发消息前先与远端交换 `FSignal`。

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

CMake 目标会带入 P2P SDK 依赖。部署时应确保进程能加载已安装的 DataChannel 共享库及其运行时依赖。宿主需要加载脚本绑定时，再使用相应的绑定组件。

## 移动端可选 SDK 支持（0.6.1）

DataChannel 现亦提供正式的 Android 与 iOS 可选移动 SDK（`MOBILE-01`，在基础移动 SDK 中默认关闭），包含 Android 16 KiB 页对齐 ABI 与 iOS 真机/模拟器切片。

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](index.md) · [zh-TW](../zh-TW/index.md)
