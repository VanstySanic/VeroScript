# WebSocket

前端安裝與後端選擇的公共規則統一見 [Network](../../../../../VeroScriptNetwork/Resources/Docs/User/zh-TW/index.md#backend-selection)。

`vs-websocket` · `VeroScript::WebSocket`

- [完成回呼與程式生命週期](Reference/completion.md)
- [診斷與本地化](Reference/diagnostics.md)
- [JSON 配接](Reference/json-adapters.md)
- [網路參考](Reference/README.md)
- [TLS 設定](Reference/tls.md)
- [WebSocket 壓縮](Reference/websocket-compression.md)
- [WebSocket CONNECT 代理](Reference/websocket-proxy.md)
- [WebSocket 有界重連](Reference/websocket-reconnect.md)
- [WebSocket 訊息與控制框架](Reference/websocket.md)

[Network](../../../../../VeroScriptNetwork/Resources/Docs/User/zh-TW/index.md)

[Boost](../../../../../Backend/VeroScriptBoost/Resources/Docs/User/zh-TW/index.md) · [Curl](../../../../../Backend/VeroScriptCurl/Resources/Docs/User/zh-TW/index.md)

在 0.6.1（`NET-01`）中，使用 `set_backend("auto")` 的腳本 WebSocket 用戶端、升級與重連呼叫會在本次呼叫的選項副本中將 `"auto"` 解析為所選提供者的真實 descriptor ID，同時保留明確 ID 匹配與 `"none"` 停用語意。

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](index.md)
