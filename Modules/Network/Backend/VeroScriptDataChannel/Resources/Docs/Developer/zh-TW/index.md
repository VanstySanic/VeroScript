# DataChannel 後端維護

`VeroScriptDataChannel` 負責 WebRTC 傳輸，以及實作 [P2P 契約](../../../../../../VeroScriptP2P/Resources/Docs/Developer/zh-TW/index.md)的 `datachannel` 提供者註冊。提供者生命週期與對等端和通道分別管理。修改回呼或關閉流程時，保留作用中通道、信令和接收佇列的上限。提供者會從各對等端的選項讀取 ICE 設定。

啟用 `VEROSCRIPT_BUILD_DATACHANNEL` 可建置原生共用程式庫，並一併建置 P2P 和 Network。建置使用固定修訂的 libdatachannel 及 OpenSSL 3.0 以上版本。libdatachannel 的媒體與 WebSocket 功能均關閉。提供者套件應保留原始碼清冊、修補檔和相依授權。組合指令碼繫結時，使用與 Core 建置相符的 CMake `Bindings` 元件。

`VeroScriptP2PDirectTests` 和 `VeroScriptP2PTurnTests` 涵蓋回送及本機中繼。發行複核應保留 SDK 及已安裝套件的使用端檢查，以驗證實際載入器與相依配置。

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](index.md)
