# ピアツーピアメッセージング

Runtime とターゲットに対応した `vs-p2p` と `vs-datachannel` を同じプロジェクトにインストールします。依存関係には `vs-network` が含まれます。プロジェクトを指定する方法やオフラインでの手順は、[パッケージのインストール](../../../../../../../VeroScriptPackageManager/Resources/Docs/User/ja-JP/index.md)を参照してください。ネイティブバインディングにより、そのプロジェクトのスクリプトで `VS::P2P` を使えます。`VS::P2P::create_peer("", options)` は `p2p` の[プロジェクトのサービス選択規則](../../../../../VeroScriptNetwork/Resources/Docs/User/ja-JP/index.md#backend-selection)に従います。既定のバックエンドが未設定なら、有効な互換バックエンドを自動選択します。[DataChannel バックエンド](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/User/ja-JP/index.md)を明示するには `VS::P2P::create_peer("datachannel", options)` を使います。

オフラインでインストールする場合、対応する `vs-network`、`vs-p2p`、`vs-datachannel` の `.vspkg` ファイルのパスを、`p2p-packages.txt` に 1 行ずつ記載します。プロジェクトディレクトリで `veroscript install -r p2p-packages.txt --offline` を実行します。

## 接続とメッセージの交換

1. 両方のピアを作成します。オファー側はローカルチャネルを開いてから `start_offer()` を呼び出します。オファーの開始は片側だけで行います。相手は受信したオファーを適用するとアンサーを生成します。
2. 各ピアで `next_signal()` が `nullptr` を返すまでシグナルを読み取ります。アプリケーションのシグナリングサービスを通じて種別、本文、メディア ID を相手に送り、相手はそのまま `apply_signal(kind, text, mid)` に渡します。種別は `0` が SDP オファー、`1` が SDP アンサー、`2` が ICE 候補です。メディア ID は SDP では空で、ICE 候補では必須です。シグナルを正しい接続試行に関連付けます。
3. 受信側は `accept_channel()` でチャネルを取得し、`is_open()` が真になってから送信します。`open_channel(label, protocol, true, -1, -1)` は順序付きの信頼性のある転送を要求します。順序を保証しない転送には `false` を使います。部分的な信頼性が必要なら、再送回数と有効期間（ミリ秒）のどちらか一方を 0〜65,535 にし、もう一方は `-1` にします。
4. テキストは `send(data, false)`、文字列に格納されたバイナリデータは `send(data, true)` で送ります。受信キューが空なら `receive()` は `nullptr` を返します。受信したメッセージの内容と種別は `data()` と `is_binary()` で取得します。チャネルの識別には `label()` と `protocol()` を使います。

次の同一プロセス内のループバック例をプロジェクトの `main.vs` として保存し、プロジェクト内で `veroscript main.vs` を実行します。メモリ内でシグナルを転送し、`"hello"` を受信すると終了コード 0 で終了します。プロセスを分ける場合は、メモリ内の転送をアプリケーションのシグナリング経路に置き換えてください。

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

## 制限と再接続

`make_peer_options()` の既定値は、ICE サーバー未設定、リレー専用モード無効、ネゴシエーション期限 30 秒、1 メッセージあたり 64 KiB、1 チャネルあたりのバッファ 1 MiB、受信キュー 256 件です。`set_timeout_ms(ms)` は 1〜3,600,000 を受け付けます。`set_limits(message_bytes, buffer_bytes, pending_messages)` の値は正で、上限は順に 16 MiB、64 MiB、4,096 件です。バッファには最大サイズのメッセージが 1 件以上収まる必要があります。`add_ice_server(url)` と `set_relay_only(bool)` は[バックエンドの制限](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/User/ja-JP/index.md)に従います。

`send()` が `true` を返すと、送信するメッセージがローカルで受け付けられています。`false` はローカルの空き容量が不足し、メッセージがキューに入っていないことを示します。`buffered_bytes()` を確認し、チャネルが開いている間に再試行できます。未開通または閉じたチャネルへの送信と、実際のメッセージサイズ上限を超過した送信は診断になります。実際の上限は設定値より小さい場合があります。DataChannel の受信キューがあふれた場合はチャネルが閉じられ、`failure()` で理由を取得できます。

`state()` は `0`（初期）、`1`（接続中）、`2`（接続済み）、`3`（切断）、`4`（失敗）、`5`（クローズ）、`6`（タイムアウト）を返します。`path()` は `0`（不明）、`1`（直接）、`2`（リレー）を返します。ネゴシエーション中は `state()` を確認し、異常時はピアまたはチャネルの `failure()` を参照します。期限はオファーの開始時または相手のオファーの処理時に始まり、接続が確立すると適用が終わります。

チャネルの `close()` はそのチャネルを閉じ、ピアの `close()` は接続と配下のチャネルを閉じます。再接続するには、アプリケーションで両側を調整して `restart()` を呼び出すかピアを作り直し、新しいチャネルを開いて新しいシグナルを交換します。再始動が成功するとオプションは引き継がれ、以前のチャネルは閉じられ、古いシグナルは破棄されます。シグナリングサービス側でも古い接続のシグナルを破棄してください。アプリケーションデータの再送が必要な場合は、アプリケーションで行います。

## C++ SDK

`find_package(VeroScriptP2P CONFIG REQUIRED)` で取得した `VeroScript::P2P` をリンクし、`<VeroScriptP2P.h>` をインクルードします。互換性のある `std::shared_ptr<const VeroScript::P2P::IService>` と、必要に応じて `FPeerOptions` を `VeroScript::P2P::CreatePeer` に渡します。`IPeer`、`FSignal`、`IChannel` で同じオファー、シグナリング、チャネルの操作を行います。キューが空なら `NextSignal()` と `Receive()` は空の optional を、`AcceptChannel()` はヌルポインターを返します。`TrySend()` の容量に関する戻り値はスクリプトと同じです。具体例は [DataChannel SDK の例](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/User/ja-JP/index.md#cpp-sdk)を参照してください。

## モバイル任意 SDK 対応（0.6.1）

デスクトップ対象に加え、P2P は Android および iOS 向けの正式な任意モバイル SDK として提供されます（`MOBILE-01`）。基本モバイル SDK では既定で無効（OFF）であり、対応する DataChannel モバイル SDK と組み合わせて明示的に導入します。

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
