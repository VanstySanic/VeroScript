# WebRTC DataChannel 後端

選用的 `vs-datachannel` 套件為 [P2P](../../../../../../VeroScriptP2P/Resources/Docs/User/zh-TW/index.md) 提供 `datachannel` 後端，用於透過 WebRTC 資料通道傳送和接收文字與二進位訊息。請在同一個專案安裝或啟用此套件、`vs-p2p` 及其相依項目。建立對等端時若明確指定 `"datachannel"`，該專案須已啟用相容的提供者。

## 信令與連線路徑

應用程式需自行提供信令服務，以交換 SDP 提議、回覆及 ICE 候選項目。信令服務獨立於資料通道及 ICE 伺服器。建立對等端之前，依各端的網路狀況呼叫 `add_ice_server(url)` 設定。

在各對等端的選項中指定 ICE URL 和中繼原則。提供者會拒絕非空的專案服務設定。

- **直連。** 未設定 ICE 伺服器時，後端可使用本機可用的位址嘗試直接連線。能否連線取決於兩端的網路和防火牆。
- **STUN。** 例如 `stun:stun.example:3478`，有助於對等端取得其對外位址，供 ICE 嘗試直連。應用程式訊息不經由 STUN 伺服器傳輸。
- **TURN。** ICE 選到中繼路徑時，由獨立部署且可連線的 TURN 服務轉送資料。使用經驗證的 UDP TURN，例如 `turn:USER:PASSWORD@turn.example:3478`，並填入實際的主機與憑證。需要僅使用中繼時，設定 `set_relay_only(true)`，並為套用此原則的每一端設定一部 TURN 伺服器。

此後端最多可設定一部 STUN 及兩部 TURN 伺服器。支援 UDP TURN，無法經由 TCP 或 TLS 使用 TURN。ICE URL 最長為 2,048 位元組。每個對等端最多有 32 個作用中通道，包含等候接受的傳入通道。本機信令佇列與等候 SDP 的遠端候選佇列上限各為 256 筆。SDP 最長 128 KiB，ICE 候選項目最長 2,048 位元組，媒體識別碼最長 256 位元組。協商出的單則訊息大小可能低於設定的傳送上限。

連線建立後呼叫 `path()`。傳回值 `1` 代表直連（包含利用 STUN 找到的直連），`2` 代表中繼，`0` 代表路徑未知。連線復原和傳送容量管理請參閱 [P2P 指南](../../../../../../VeroScriptP2P/Resources/Docs/User/zh-TW/index.md)。

P2P 和 DataChannel 預設作為桌面平台套件發布，0.6.1 另提供可選的 Android 與 iOS 行動 SDK（見下文）。原生模組與 SDK 整合測試已在 Windows x64、WoW64 下的 Windows x86、WSL 中的 AlmaLinux 9.6 x64，以及 macOS x64（Intel）實際執行。Windows x64 和 x86 的候選套件也通過了安裝、CLI 與 LSP 檢查。Windows ARM64 已通過交叉建置、SDK 連結及封存檢查。Windows ARM64、Apple Silicon 和其餘桌面架構的裝置執行仍待驗證。STUN 與 TURN 測試使用本機服務，透過網際網路 NAT 的部署尚未驗證。 這些結果僅適用於實際測試過的建置。

<a id="cpp-sdk"></a>

## 原生 C++ SDK

使用相容的 DataChannel SDK 及其相依的 P2P 和 Network SDK。讓 CMake 找到 SDK 安裝前綴，並將現有的執行檔目標連結至 SDK。

```cmake
find_package(VeroScriptDataChannel CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::DataChannel)
```

將實際的提供者傳給 P2P 前端。下列範例開啟本機通道並發出提議。保留對等端和通道控制代碼，並在傳送前與遠端交換 `FSignal` 值。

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

CMake 目標會帶入 P2P SDK 相依項目。部署時，請確保處理程序可載入已安裝的 DataChannel 共用程式庫及其執行階段相依項目。只有宿主也要載入指令碼繫結時，才需使用相關的繫結元件。

## 行動端可選 SDK 支援（0.6.1）

DataChannel 現亦提供正式的 Android 與 iOS 可選行動 SDK（`MOBILE-01`，在基礎行動 SDK 中預設關閉），包含 Android 16 KiB 頁對齊 ABI 與 iOS 實機/模擬器切片。

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](index.md)
