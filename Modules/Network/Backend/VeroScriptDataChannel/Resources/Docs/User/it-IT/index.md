# Backend WebRTC DataChannel

Il pacchetto opzionale `vs-datachannel` fornisce il backend `datachannel` per [P2P](../../../../../../VeroScriptP2P/Resources/Docs/User/it-IT/index.md). Usalo per i canali dati WebRTC di testo e binari. Installalo o abilitalo nello stesso progetto insieme a `vs-p2p` e alle relative dipendenze. Se specifichi esplicitamente `"datachannel"` alla creazione dei peer, il progetto deve avere abilitato un provider compatibile.

## Segnalazione e percorsi di connessione

L'applicazione fornisce il proprio servizio di segnalazione per scambiare offerte e risposte SDP e candidati ICE. Questo servizio è separato dal canale dati e dai server ICE. Configura ciascun peer con `add_ice_server(url)` prima di crearlo, in base alla rete su quel lato.

Imposta gli URL ICE e la policy di relay nelle opzioni di ciascun peer. Il provider rifiuta una configurazione di servizio di progetto non vuota.

- **Diretto.** Senza server ICE, il backend può tentare una connessione diretta usando gli indirizzi disponibili localmente. La riuscita della connessione dipende dalle reti e dai firewall dei peer.
- **STUN.** Un server come `stun:stun.example:3478` aiuta un peer a scoprire il proprio indirizzo pubblico per un possibile percorso ICE diretto. I messaggi dell'applicazione non transitano attraverso STUN.
- **TURN.** Un servizio TURN gestito in modo indipendente e raggiungibile inoltra i dati quando ICE seleziona un percorso relay. Usa TURN autenticato su UDP, ad esempio `turn:USER:PASSWORD@turn.example:3478`, con l'host e le credenziali del tuo deployment. Per il comportamento solo relay, imposta `set_relay_only(true)` e configura un server TURN su ogni peer a cui si applica la policy.

Questo backend accetta fino a un server STUN e due server TURN. TURN su TCP e TLS non è supportato. Gli URL ICE possono avere una lunghezza massima di 2.048 byte. Il backend consente fino a 32 canali attivi per peer, inclusi i canali in ingresso in attesa di accettazione. Limita la coda dei segnali locali e la coda dei candidati remoti anticipati a 256 elementi ciascuna. L'SDP è limitato a 128 KiB, un candidato ICE a 2.048 byte e il relativo media ID a 256 byte. La dimensione massima negoziata del messaggio può ridurre il limite di invio configurato.

Leggi `path()` dopo che la connessione è stata stabilita. Il valore `1` indica un percorso diretto (incluso un percorso diretto individuato con STUN), `2` indica un percorso tramite relay e `0` indica che il percorso è sconosciuto. Per il ripristino e il controllo del flusso, consulta la [guida P2P](../../../../../../VeroScriptP2P/Resources/Docs/User/it-IT/index.md).

P2P e DataChannel sono distribuiti come pacchetti desktop, con SDK mobili opzionali per Android e iOS disponibili nella versione 0.6.1 (vedi sotto). I test dei moduli nativi e dei consumer SDK sono stati eseguiti su Windows x64, Windows x86 sotto WoW64, AlmaLinux 9.6 x64 sotto WSL e macOS x64 (Intel). I candidati Windows x64 e x86 hanno superato anche i controlli di installazione pacchetti, CLI e LSP. Windows ARM64 ha superato i controlli di cross-compilazione, collegamento SDK e archivio SDK. L'esecuzione sul target per Windows ARM64, Apple Silicon e le restanti architetture desktop è ancora in sospeso. I test STUN e TURN hanno utilizzato servizi locali; il deployment su NAT pubblico non è ancora stato verificato. I risultati si applicano alle build specifiche testate.

<a id="cpp-sdk"></a>

## SDK C++ nativo

Usa l'SDK DataChannel compatibile e le relative dipendenze P2P e Network. Rendi il prefisso SDK visibile a CMake e collegalo al target eseguibile esistente.

```cmake
find_package(VeroScriptDataChannel CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::DataChannel)
```

Passa il provider concreto al frontend P2P. Questo esempio apre un canale locale e avvia l'offerta. Mantieni vivi gli handle di peer e canale e scambia i valori `FSignal` con il lato remoto prima di inviare dati.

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

Il target CMake include la dipendenza dell'SDK P2P. Quando distribuisci l'applicazione, mantieni la libreria condivisa DataChannel installata e le relative dipendenze di runtime accessibili al processo. I componenti di binding per script sono necessari solo se l'host carica anche tali binding.

## Disponibilità dell'SDK mobile opzionale (0.6.1)

DataChannel è disponibile anche come SDK mobile opzionale per Android e iOS (`MOBILE-01`, disabilitato per impostazione predefinita negli SDK mobili di base), incluse le build ABI Android con dimensione di pagina da 16 KiB e le slice iOS per dispositivo e simulatore.

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
