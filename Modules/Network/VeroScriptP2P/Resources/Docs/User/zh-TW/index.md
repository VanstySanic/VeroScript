# 點對點訊息

在同一個專案安裝與 Runtime 和目標相符的 `vs-p2p` 和 `vs-datachannel` 套件。它們的相依項目包含 `vs-network`。如何指定專案及離線安裝，請參閱[套件安裝](../../../../../../../VeroScriptPackageManager/Resources/Docs/User/zh-TW/index.md)。原生繫結會在該專案的指令碼中提供 `VS::P2P`。`VS::P2P::create_peer("", options)` 遵循 `p2p` 的[專案服務選擇規則](../../../../../VeroScriptNetwork/Resources/Docs/User/zh-TW/index.md#backend-selection)。若未設定預設後端，會自動選擇已啟用且相容的後端。使用 `VS::P2P::create_peer("datachannel", options)` 可明確指定 [DataChannel 後端](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/User/zh-TW/index.md)。

離線安裝時，將相符的 `vs-network`、`vs-p2p` 和 `vs-datachannel` 的 `.vspkg` 檔案路徑逐行寫入 `p2p-packages.txt`，再從專案目錄執行 `veroscript install -r p2p-packages.txt --offline`。

## 建立連線並交換訊息

1. 建立兩個對等端。發起端先開啟本機通道，再呼叫 `start_offer()`。只由一端發起，另一端套用收到的提議後產生回覆。
2. 雙方持續讀取 `next_signal()`，直到傳回 `nullptr`。透過應用程式的信令服務把種類、內容和媒體識別碼送至另一端，讓對方原樣傳給 `apply_signal(kind, text, mid)`。種類 `0` 是 SDP 提議，`1` 是 SDP 回覆，`2` 是 ICE 候選項目。SDP 的媒體識別碼應為空，ICE 候選項目必須帶有媒體識別碼。將每筆信令關聯到正確的連線嘗試。
3. 接收端輪詢 `accept_channel()`，直到取得通道。等 `is_open()` 為真後再傳送。`open_channel(label, protocol, true, -1, -1)` 要求依序、可靠地傳輸。需要不保證順序時傳入 `false`。兩個部分可靠性限制分別為重傳次數和毫秒數。擇一指定 0 到 65,535，另一項保留 `-1`。
4. 文字使用 `send(data, false)`。字串中的二進位位元組使用 `send(data, true)`。接收佇列為空時 `receive()` 傳回 `nullptr`。用 `data()` 和 `is_binary()` 讀取訊息內容及類型，以 `label()` 和 `protocol()` 辨識通道。

將下列單一行程的回送範例存為專案中的 `main.vs`，在專案中執行 `veroscript main.vs`。範例在記憶體中轉送信令，收到 `"hello"` 後以結束代碼 0 離開。跨行程使用時，請以應用程式的信令傳輸取代記憶體轉送。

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

## 限制與復原

`make_peer_options()` 預設不設定 ICE 伺服器，關閉僅中繼模式，協商逾時為 30 秒，單則訊息上限為 64 KiB，每個通道緩衝上限為 1 MiB，接收佇列最多容納 256 則訊息。`set_timeout_ms(ms)` 接受 1 到 3,600,000。`set_limits(message_bytes, buffer_bytes, pending_messages)` 的參數必須為正數，上限依序為 16 MiB、64 MiB 和 4,096，且緩衝區至少要能容納一則達上限的訊息。`add_ice_server(url)` 和 `set_relay_only(bool)` 受[後端的 ICE 設定限制](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/User/zh-TW/index.md)約束。

`send()` 傳回 `true` 表示本機已接受訊息以供傳送。傳回 `false` 時，本機容量不足，訊息未進入佇列。可以檢查 `buffered_bytes()`，在通道仍開啟時重試。通道未開啟、已關閉或訊息超過實際大小上限時會回報診斷。實際上限可能小於設定值。DataChannel 的接收佇列溢位會關閉通道，可透過 `failure()` 查詢原因。

`state()` 傳回 `0`（初始）、`1`（連線中）、`2`（已連線）、`3`（已中斷）、`4`（失敗）、`5`（已關閉）或 `6`（逾時）。`path()` 傳回 `0`（未知）、`1`（直連）或 `2`（中繼）。協商期間輪詢 `state()`，用對等端或通道的 `failure()` 取得錯誤詳情。協商逾時從發起提議或處理遠端提議起算，協商完成後已建立的連線不受此期限約束。

通道的 `close()` 關閉個別通道，對等端的 `close()` 結束連線並關閉其通道。重新連線時，由應用程式協調雙方呼叫 `restart()` 或建立新的對等端，然後開啟新通道並交換新信令。重新啟動成功會沿用選項、關閉舊通道並捨棄舊信令。信令服務也應捨棄屬於舊連線的信令。如需重傳應用資料，由應用程式負責。

## C++ SDK

用 `find_package(VeroScriptP2P CONFIG REQUIRED)` 尋找 SDK，連結 `VeroScript::P2P` 並包含 `<VeroScriptP2P.h>`。將相容的 `std::shared_ptr<const VeroScript::P2P::IService>` 及選用的 `FPeerOptions` 傳給 `VeroScript::P2P::CreatePeer`。使用 `IPeer`、`FSignal` 和 `IChannel` 完成相同的提議、信令交換和通道操作。佇列為空時，`NextSignal()` 和 `Receive()` 傳回空的 optional，`AcceptChannel()` 傳回空指標。`TrySend()` 的容量傳回值與指令碼介面一致。實際的後端接入請參閱 [DataChannel SDK 範例](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/User/zh-TW/index.md#cpp-sdk)。

## 行動端可選 SDK 支援（0.6.1）

除桌面目標外，P2P 現提供正式的 Android 與 iOS 可選行動 SDK（`MOBILE-01`）。它在基礎行動 SDK 中預設關閉（OFF），按需與相符的 DataChannel 行動 SDK 一併啟用。

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](index.md)
