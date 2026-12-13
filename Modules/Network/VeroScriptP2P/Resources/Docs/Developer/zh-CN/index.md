# P2P 前端维护

`VeroScriptP2P.h` 定义与提供者无关的 C++ 契约。`p2p` 服务使用 `veroscript.p2p.data-transport` 契约版本 `0.1.1`，独立于模块版本。`CreatePeer` 保持提供者存活并串行化对等端操作。返回的通道独立持有提供者。重启应先建好替代传输，再关闭旧连接。

启用 `VEROSCRIPT_BUILD_P2P` 构建前端。[DataChannel 提供者](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/Developer/zh-CN/index.md)会将其作为依赖启用，并单独注册传输。启用 `VEROSCRIPT_NETWORK_BUILD_BINDINGS` 后，使用与 Core 构建匹配的 CMake `Bindings` 组件。为 `Resources/Localization` 的全部语言保留 `p2p.binding` 和 `{0}` 参数。

模块包与 SDK 消费检查使用 `Resources/Tests/PeerExchange.vs` 覆盖自动与显式后端选择、文本和二进制交换、通道关闭。公共提供者注册及资源约定见 [Network 维护指南](../../../../../VeroScriptNetwork/Resources/Docs/Developer/zh-CN/index.md)。

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](index.md) · [zh-TW](../zh-TW/index.md)
