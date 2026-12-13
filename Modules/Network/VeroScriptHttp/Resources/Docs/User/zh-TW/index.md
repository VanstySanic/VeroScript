# Http

前端安裝與後端選擇的公共規則統一見 [Network](../../../../../VeroScriptNetwork/Resources/Docs/User/zh-TW/index.md#backend-selection)。

`vs-http` · `VeroScript::Http`

- [HTTP 用戶端策略](Reference/client-policy.md)
- [完成回呼與程式生命週期](Reference/completion.md)
- [診斷與本地化](Reference/diagnostics.md)
- [檔案與原子輸出](Reference/files.md)
- [HTTP 回應鏈與統計](Reference/http-trace.md)
- [JSON 配接](Reference/json-adapters.md)
- [multipart 上傳與解析](Reference/multipart.md)
- [網路參考](Reference/README.md)
- [HTTP 路由](Reference/routing.md)
- [SSE 用戶端](Reference/sse-client.md)
- [有界位元組串流](Reference/streaming.md)
- [TLS 設定](Reference/tls.md)
- [HTTP 升級為 WebSocket](Reference/upgrade.md)

[Network](../../../../../VeroScriptNetwork/Resources/Docs/User/zh-TW/index.md)

[Boost](../../../../../Backend/VeroScriptBoost/Resources/Docs/User/zh-TW/index.md) · [Curl](../../../../../Backend/VeroScriptCurl/Resources/Docs/User/zh-TW/index.md)

在 0.6.1（`NET-01`）中，使用 `set_backend("auto")` 的腳本 HTTP 伺服器、HTTP 用戶端與 SSE 呼叫會在本次呼叫的選項副本中將 `"auto"` 解析為所選提供者的真實 descriptor ID，同時保留明確 ID 匹配與 `"none"` 停用語意。

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](index.md)
