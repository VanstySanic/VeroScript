# P2P 前端維護

`VeroScriptP2P.h` 定義與提供者無關的 C++ 契約。`p2p` 服務使用 `veroscript.p2p.data-transport` 契約版本 `0.1.1`，與模組版本分開管理。`CreatePeer` 維持提供者存活並依序執行對等端操作。傳回的通道會另行保留提供者。重新啟動時先建立替代傳輸，再關閉原本的連線。

啟用 `VEROSCRIPT_BUILD_P2P` 以建置前端。[DataChannel 提供者](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/Developer/zh-TW/index.md)會將它當作相依項目開啟，並另外註冊傳輸。啟用 `VEROSCRIPT_NETWORK_BUILD_BINDINGS` 後，使用與 Core 建置相符的 CMake `Bindings` 元件。為 `Resources/Localization` 的所有語言保留 `p2p.binding` 和 `{0}` 引數。

模組套件及 SDK 使用端檢查透過 `Resources/Tests/PeerExchange.vs` 涵蓋自動與明確指定後端、交換文字與二進位訊息，以及關閉通道。共用提供者註冊及資源請參閱 [Network 維護指南](../../../../../VeroScriptNetwork/Resources/Docs/Developer/zh-TW/index.md)。

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](index.md)
