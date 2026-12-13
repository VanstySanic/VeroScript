# Mensageria peer-to-peer

Instale pacotes compatíveis `vs-p2p` e `vs-datachannel` para o seu Runtime e alvo no mesmo projeto. Suas dependências incluem `vs-network`. Consulte [instalação de pacotes](../../../../../../../VeroScriptPackageManager/Resources/Docs/User/pt-BR/index.md) para instalação de projeto e offline. O binding nativo expõe `VS::P2P` para scripts nesse projeto. `VS::P2P::create_peer("", options)` segue a [seleção de serviço do projeto](../../../../../VeroScriptNetwork/Resources/Docs/User/pt-BR/index.md#backend-selection) para `p2p`. Sem padrão configurado, ele seleciona automaticamente um backend compatível habilitado. Use `VS::P2P::create_peer("datachannel", options)` para solicitar o [backend DataChannel](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/User/pt-BR/index.md) explicitamente.

Para instalação offline, liste os caminhos dos arquivos `.vspkg` correspondentes de `vs-network`, `vs-p2p` e `vs-datachannel` em `p2p-packages.txt`, um por linha. A partir do diretório do projeto, execute `veroscript install -r p2p-packages.txt --offline`.

## Conectar e trocar mensagens

1. Crie ambos os peers. No ofertante, abra um canal local antes de chamar `start_offer()`. Apenas um lado inicia a oferta. O outro lado gera a resposta ao aplicar a oferta.
2. Em cada peer, drene `next_signal()` até retornar `nullptr`. Envie o tipo, o texto e o ID de mídia ao outro peer por meio do serviço de sinalização da sua aplicação e passe-os inalterados para `apply_signal(kind, text, mid)`. Os tipos são `0` (oferta SDP), `1` (resposta SDP) e `2` (candidato ICE). O ID de mídia fica vazio para SDP e é obrigatório para um candidato. Associe cada sinal à tentativa de conexão correta.
3. Faça polling de `accept_channel()` no peer receptor até retornar um canal. Aguarde `is_open()` antes de enviar. `open_channel(label, protocol, true, -1, -1)` solicita entrega ordenada e confiável. Use `false` para entrega não ordenada. Qualquer um dos limites de confiabilidade parcial pode ser definido de 0 a 65.535 (retransmissões ou milissegundos). Deixe o outro em `-1`.
4. Use `send(data, false)` para texto e `send(data, true)` para bytes binários em uma string. `receive()` retorna `nullptr` quando a fila está vazia. Leia `data()` e `is_binary()` em uma mensagem recebida. Use `label()` e `protocol()` para identificar canais.

Salve este exemplo de loopback em processo único como `main.vs` no projeto e execute `veroscript main.vs` nesse diretório. Ele encaminha a sinalização em memória e encerra com código 0 após receber `"hello"`. Para processos separados, substitua o encaminhamento em memória pelo seu transporte de sinalização.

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

## Limites e recuperação

`make_peer_options()` inicia sem servidores ICE, com modo somente retransmissão desabilitado, prazo de negociação de 30 segundos, limite de mensagem de 64 KiB, limite de buffer por canal de 1 MiB e 256 mensagens de entrada enfileiradas por canal. `set_timeout_ms(ms)` aceita de 1 a 3.600.000. `set_limits(message_bytes, buffer_bytes, pending_messages)` aceita até 16 MiB, 64 MiB e 4.096, respectivamente. Cada valor deve ser positivo e o buffer deve comportar pelo menos uma mensagem de tamanho máximo. `add_ice_server(url)` e `set_relay_only(bool)` configuram o ICE dentro dos [limites do backend](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/User/pt-BR/index.md).

`send()` retorna `true` quando aceito localmente para transmissão. Se retornar `false`, a capacidade local foi esgotada e a mensagem nunca foi enfileirada. Verifique `buffered_bytes()` e tente novamente enquanto o canal estiver aberto. Enviar em um canal não aberto ou fechado, ou exceder o limite efetivo de tamanho de mensagem, gera um diagnóstico. O limite real de mensagem pode ser menor que o limite configurado. O DataChannel fecha um canal em caso de estouro da fila de recebimento e relata o motivo em `failure()`.

`state()` retorna `0` novo, `1` conectando, `2` conectado, `3` desconectado, `4` com falha, `5` fechado ou `6` expirado. `path()` retorna `0` desconhecido, `1` direto ou `2` retransmitido. Faça polling de `state()` durante a negociação e use `failure()` do peer ou do canal para detalhes de erro. O tempo limite cobre a negociação, começando na oferta ou ao processar uma oferta remota. Canais estabelecidos permanecem abertos independentemente desse prazo.

Use `close()` do canal para fechar um canal ou `close()` do peer para encerrar a conexão e fechar seus canais. Para reconectar, coordene ambos os lados na aplicação. Chame `restart()` ou crie novos peers, depois abra um novo canal e troque novos sinais. Um reinício bem-sucedido mantém as opções, fecha os canais antigos e descarta sinais antigos. Descarte sinais obsoletos no seu serviço de sinalização também. Reenvie dados da aplicação explicitamente, se necessário.

## SDK C++

Inclua `<VeroScriptP2P.h>` e vincule `VeroScript::P2P` a partir de `find_package(VeroScriptP2P CONFIG REQUIRED)`. Passe um `std::shared_ptr<const VeroScript::P2P::IService>` compatível para `VeroScript::P2P::CreatePeer` com `FPeerOptions` opcional. Siga a mesma sequência de oferta, sinais e canal com `IPeer`, `FSignal` e `IChannel`. `NextSignal()` e `Receive()` retornam optionals vazios quando suas filas estão vazias. `AcceptChannel()` retorna um ponteiro nulo quando não há canal pendente. `TrySend()` usa o mesmo resultado de capacidade. Consulte o [exemplo do SDK DataChannel](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/User/pt-BR/index.md#cpp-sdk) para um provedor concreto.

## Disponibilidade de SDK móvel opcional (0.6.1)

Além dos alvos desktop, o P2P está disponível como SDK móvel opcional para Android e iOS (`MOBILE-01`). Ele permanece desabilitado por padrão nos SDKs móveis base e é habilitado separadamente junto com o SDK móvel DataChannel correspondente.

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
