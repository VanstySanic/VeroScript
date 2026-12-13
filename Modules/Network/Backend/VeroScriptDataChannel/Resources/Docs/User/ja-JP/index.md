# WebRTC DataChannel バックエンド

任意の `vs-datachannel` パッケージは、WebRTC データチャネルでテキストとバイナリデータを交換するための [P2P](../../../../../../VeroScriptP2P/Resources/Docs/User/ja-JP/index.md) バックエンド `datachannel` を提供します。`vs-p2p` およびその依存パッケージと同じプロジェクトでインストールまたは有効化します。ピアを作成する際に `"datachannel"` を明示する場合、互換プロバイダーがプロジェクトで有効になっている必要があります。

## シグナリングと接続経路

SDP オファー、SDP アンサー、ICE 候補を交換するシグナリングサービスはアプリケーションが用意します。シグナリングサービスはデータチャネルや ICE サーバーとは別です。ピアを作成する前に、それぞれのネットワークに合わせて `add_ice_server(url)` を設定します。

ICE URL とリレーポリシーはピアのオプションで指定します。プロジェクトサービス側に空でない設定を渡すと、プロバイダーは拒否します。

- **直接接続。** ICE サーバーがなければ、ローカルで利用できるアドレスで直接接続を試みます。接続できるかは、両側のネットワークおよびファイアウォールに依存します。
- **STUN。** `stun:stun.example:3478` などのサーバーで外部から見えるアドレスを調べ、直接接続の ICE 経路の候補にできます。アプリケーションのメッセージは STUN を経由しません。
- **TURN。** ICE がリレー経路を選ぶと、別途運用されている到達可能な TURN サービスがデータを中継します。`turn:USER:PASSWORD@turn.example:3478` のように、実際のホストと資格情報を指定して認証付きの UDP TURN を使います。リレー専用にするには `set_relay_only(true)` を設定し、そのポリシーを適用する各ピアに TURN サーバーを指定します。

設定できるのは STUN サーバーが 1 台、TURN サーバーが 2 台までです。TCP または TLS 上の TURN は使用できません。ICE URL は最大 2,048 バイトです。ピアごとの有効なチャネルは、受け入れ待ちの着信チャネルを含めて 32 本までです。ローカルシグナルと SDP 待ちのリモート候補のキューはそれぞれ上限が 256 件です。SDP は最大 128 KiB、ICE 候補は最大 2,048 バイト、そのメディア ID は最大 256 バイトです。ネゴシエーションの結果によって、実際の送信メッセージの上限は設定値より小さくなることがあります。

接続確立後に `path()` を確認します。`1` は直接接続（STUN で見つかった直接経路を含む）、`2` はリレー、`0` は不明です。再接続と送信容量の扱いについては [P2P ガイド](../../../../../../VeroScriptP2P/Resources/Docs/User/ja-JP/index.md)を参照してください。

P2P と DataChannel はデスクトップ向けパッケージとして提供され、0.6.1 では Android および iOS 向けの任意モバイル SDK も利用できます（後述）。ネイティブモジュールと SDK を使うプログラムのテストは、Windows x64、WoW64 上の Windows x86、WSL 上の AlmaLinux 9.6 x64、macOS x64（Intel）で実行しました。Windows x64 と x86 の候補版では、パッケージのインストール、CLI、LSP のテストにも合格しています。Windows ARM64 ではクロスビルド、SDK のリンク、SDK アーカイブの検証を完了しています。Windows ARM64、Apple Silicon、およびその他のデスクトップアーキテクチャでの実行テストは今後行います。STUN と TURN のテストではローカルサービスを使用しました。公衆インターネット上の NAT を経由する構成は未検証です。 これらの結果は実際にテストしたビルドに適用されます。

<a id="cpp-sdk"></a>

## ネイティブ C++ SDK

互換性のある DataChannel SDK と、依存する P2P および Network SDK を使用します。CMake が SDK のインストールプレフィックスを参照できるようにして、既存の実行ファイルターゲットをリンクします。

```cmake
find_package(VeroScriptDataChannel CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::DataChannel)
```

具体的なプロバイダーを P2P フロントエンドに渡します。この例はローカルチャネルを開き、オファーを開始します。ピアとチャネルのハンドルを保持し、メッセージ送信前に相手と `FSignal` の値を交換します。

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

CMake ターゲットには P2P SDK への依存関係が含まれます。配布時に、プロセスからインストール済み DataChannel 共有ライブラリとその実行時依存ライブラリを読み込めるようにしてください。スクリプトバインディングもロードするホストでは、該当するバインディングコンポーネントを使用します。

## モバイル任意 SDK 対応（0.6.1）

DataChannel は Android および iOS 向けの正式な任意モバイル SDK としても提供されます（`MOBILE-01`、基本モバイル SDK では既定で OFF）。Android 16 KiB ページサイズ ABI ビルドおよび iOS 実機／シミュレータースライスを含みます。

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
