# Backend WebRTC DataChannel

O pacote opcional `vs-datachannel` fornece o backend `datachannel` para [P2P](../../../../../../VeroScriptP2P/Resources/Docs/User/pt-BR/index.md). Use-o para canais de dados WebRTC de texto e binários. Instale ou habilite-o no mesmo projeto que `vs-p2p` e suas dependências. Se você nomear `"datachannel"` explicitamente ao criar peers, o projeto deverá ter um provedor compatível habilitado.

## Sinalização e caminhos de conexão

A aplicação fornece seu próprio serviço de sinalização para trocar ofertas e respostas SDP e candidatos ICE. Esse serviço é separado do canal de dados e dos servidores ICE. Configure cada peer com `add_ice_server(url)` antes de criá-lo, de acordo com a rede daquele lado.

Defina as URLs ICE e a política de retransmissão nas opções de cada peer. O provedor rejeita uma configuração de serviço de projeto não vazia.

- **Direto.** Sem servidores ICE, o backend pode tentar uma conexão direta usando endereços disponíveis localmente. Se a conexão será estabelecida depende das redes e firewalls dos peers.
- **STUN.** Um servidor como `stun:stun.example:3478` ajuda um peer a descobrir seu endereço público para um possível caminho ICE direto. Mensagens da aplicação não trafegam pelo STUN.
- **TURN.** Um serviço TURN operado de forma independente e acessível retransmite dados quando o ICE seleciona um caminho retransmitido. Use TURN autenticado sobre UDP, por exemplo `turn:USER:PASSWORD@turn.example:3478`. Use o host e as credenciais da sua implantação. Para comportamento somente por retransmissão, defina `set_relay_only(true)` e configure um servidor TURN em cada peer ao qual a política se aplica.

Este backend aceita até um servidor STUN e dois servidores TURN. TURN sobre TCP e TLS não é suportado. URLs ICE podem ter até 2.048 bytes. O backend permite até 32 canais ativos por peer, contando canais de entrada aguardando aceitação. Ele limita a fila de sinais locais e a fila de candidatos remotos antecipados a 256 entradas cada. O SDP é limitado a 128 KiB, um candidato ICE a 2.048 bytes e seu ID de mídia a 256 bytes. O tamanho máximo de mensagem negociado pode reduzir o limite de envio configurado.

Leia `path()` após o estabelecimento da conexão. O valor `1` significa direto (incluindo um caminho direto encontrado com STUN), `2` significa retransmitido e `0` significa que o caminho é desconhecido. Para recuperação e controle de fluxo, siga o [guia P2P](../../../../../../VeroScriptP2P/Resources/Docs/User/pt-BR/index.md).

P2P e DataChannel são distribuídos como pacotes desktop, com SDKs móveis opcionais para Android e iOS disponíveis na versão 0.6.1 (veja abaixo). Os testes de módulo nativo e consumidor de SDK foram executados em Windows x64, Windows x86 sob WoW64, AlmaLinux 9.6 x64 sob WSL e macOS x64 (Intel). Os candidatos Windows x64 e x86 também passaram nas verificações de instalação de pacote, CLI e LSP. O Windows ARM64 passou nas verificações de compilação cruzada, vinculação do SDK e arquivo do SDK. A execução no alvo em Windows ARM64, Apple Silicon e demais arquiteturas desktop está pendente. Os testes STUN e TURN usaram serviços locais. A implantação em NAT público ainda não foi verificada. Os resultados aplicam-se às compilações específicas testadas.

<a id="cpp-sdk"></a>

## SDK C++ nativo

Use o SDK DataChannel compatível e suas dependências P2P e Network. Torne o prefixo do SDK visível ao CMake e vincule seu alvo executável existente.

```cmake
find_package(VeroScriptDataChannel CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::DataChannel)
```

Passe o provedor concreto para o frontend P2P. Este exemplo abre um canal local e inicia a oferta. Mantenha os handles de peer e canal e troque valores `FSignal` com o lado remoto antes de enviar.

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

O alvo CMake carrega a dependência do SDK P2P. Ao implantar a aplicação, mantenha a biblioteca compartilhada DataChannel instalada e suas dependências de tempo de execução disponíveis para o processo. Os componentes de binding de script só são necessários se o host também carregar esses bindings.

## Disponibilidade de SDK móvel opcional (0.6.1)

O DataChannel também está disponível como SDK móvel opcional para Android e iOS (`MOBILE-01`, desabilitado por padrão nos SDKs móveis base), incluindo compilações de ABI com tamanho de página de 16 KiB no Android e slices de dispositivo/simulador no iOS.

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
