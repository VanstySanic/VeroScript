# WebSocket

前端安装与后端选择的公共规则统一见 [Network](../../../../../VeroScriptNetwork/Resources/Docs/User/zh-CN/index.md#backend-selection)。

`vs-websocket` · `VeroScript::WebSocket`

- [完成回调与程序生命周期](Reference/completion.md)
- [诊断与本地化](Reference/diagnostics.md)
- [JSON 适配](Reference/json-adapters.md)
- [网络参考](Reference/README.md)
- [TLS 配置](Reference/tls.md)
- [WebSocket 压缩](Reference/websocket-compression.md)
- [WebSocket CONNECT 代理](Reference/websocket-proxy.md)
- [WebSocket 有界重连](Reference/websocket-reconnect.md)
- [WebSocket 消息与控制帧](Reference/websocket.md)

[Network](../../../../../VeroScriptNetwork/Resources/Docs/User/zh-CN/index.md)

[Boost](../../../../../Backend/VeroScriptBoost/Resources/Docs/User/zh-CN/index.md) · [Curl](../../../../../Backend/VeroScriptCurl/Resources/Docs/User/zh-CN/index.md)

在 0.6.1（`NET-01`）中，使用 `set_backend("auto")` 的脚本 WebSocket 客户端、升级与重连调用会在本次调用的选项副本中将 `"auto"` 解析为所选提供者的真实 descriptor ID，同时保留显式 ID 匹配与 `"none"` 禁用语义。

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](index.md) · [zh-TW](../zh-TW/index.md)
