# Http

前端安装与后端选择的公共规则统一见 [Network](../../../../../VeroScriptNetwork/Resources/Docs/User/zh-CN/index.md#backend-selection)。

`vs-http` · `VeroScript::Http`

- [HTTP 客户端策略](Reference/client-policy.md)
- [完成回调与程序生命周期](Reference/completion.md)
- [诊断与本地化](Reference/diagnostics.md)
- [文件与原子输出](Reference/files.md)
- [HTTP 响应链与统计](Reference/http-trace.md)
- [JSON 适配](Reference/json-adapters.md)
- [multipart 上传与解析](Reference/multipart.md)
- [网络参考](Reference/README.md)
- [HTTP 路由](Reference/routing.md)
- [SSE 客户端](Reference/sse-client.md)
- [有界字节流](Reference/streaming.md)
- [TLS 配置](Reference/tls.md)
- [HTTP 升级为 WebSocket](Reference/upgrade.md)

[Network](../../../../../VeroScriptNetwork/Resources/Docs/User/zh-CN/index.md)

[Boost](../../../../../Backend/VeroScriptBoost/Resources/Docs/User/zh-CN/index.md) · [Curl](../../../../../Backend/VeroScriptCurl/Resources/Docs/User/zh-CN/index.md)

在 0.6.1（`NET-01`）中，使用 `set_backend("auto")` 的脚本 HTTP 服务端、HTTP 客户端与 SSE 调用会在本次调用的选项副本中将 `"auto"` 解析为所选提供者的真实 descriptor ID，同时保留显式 ID 匹配与 `"none"` 禁用语义。

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](index.md) · [zh-TW](../zh-TW/index.md)
