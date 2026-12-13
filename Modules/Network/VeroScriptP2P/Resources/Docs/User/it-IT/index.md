# Messaggistica peer-to-peer

Installa pacchetti compatibili `vs-p2p` e `vs-datachannel` per il tuo Runtime e il tuo target nello stesso progetto. Le loro dipendenze includono `vs-network`. Consulta [installazione dei pacchetti](../../../../../../../VeroScriptPackageManager/Resources/Docs/User/it-IT/index.md) per l'installazione di progetto e offline. Il binding nativo espone `VS::P2P` agli script in quel progetto. `VS::P2P::create_peer("", options)` segue la [selezione dei servizi di progetto](../../../../../VeroScriptNetwork/Resources/Docs/User/it-IT/index.md#backend-selection) per `p2p`. Senza un valore predefinito configurato, seleziona automaticamente un backend compatibile abilitato. Usa `VS::P2P::create_peer("datachannel", options)` per richiedere esplicitamente il [backend DataChannel](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/User/it-IT/index.md).

Per l'installazione offline, elenca i percorsi dei file `.vspkg` corrispondenti di `vs-network`, `vs-p2p` e `vs-datachannel` in `p2p-packages.txt`, uno per riga. Dalla directory del progetto esegui `veroscript install -r p2p-packages.txt --offline`.

## Connessione e scambio di messaggi

1. Crea entrambi i peer. Sul lato offerente, apri un canale locale prima di chiamare `start_offer()`. Solo un lato avvia l'offerta; l'altro lato genera la risposta quando applica l'offerta.
2. Su ciascun peer, drena `next_signal()` finché non restituisce `nullptr`. Invia tipo, testo e media ID all'altro peer tramite il servizio di segnalazione della tua applicazione e passali invariati a `apply_signal(kind, text, mid)`. I tipi sono `0` (offerta SDP), `1` (risposta SDP) e `2` (candidato ICE). Il media ID è vuoto per SDP e obbligatorio per un candidato. Associa ogni segnale al tentativo di connessione corretto.
3. Esegui il polling di `accept_channel()` sul peer ricevente finché non restituisce un canale. Attendi `is_open()` prima di inviare. `open_channel(label, protocol, true, -1, -1)` richiede consegna ordinata e affidabile. Usa `false` per consegna non ordinata. È possibile impostare uno dei due limiti di affidabilità parziale da 0 a 65.535 (ritrasmissioni o millisecondi), lasciando l'altro a `-1`.
4. Usa `send(data, false)` per testo e `send(data, true)` per byte binari in una stringa. `receive()` restituisce `nullptr` quando la coda è vuota. Leggi `data()` e `is_binary()` su un messaggio ricevuto. Usa `label()` e `protocol()` per identificare i canali.

Salva questo esempio loopback in singolo processo come `main.vs` nel progetto ed esegui `veroscript main.vs` nella stessa directory. L'esempio inoltra la segnalazione in memoria e termina con codice 0 dopo aver ricevuto `"hello"`. Per processi separati, sostituisci l'inoltro in memoria con il tuo trasporto di segnalazione.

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

## Limiti e ripristino

`make_peer_options()` parte senza server ICE, con modalità solo-relay disattivata, scadenza di negoziazione di 30 secondi, limite messaggio di 64 KiB, limite buffer per canale di 1 MiB e 256 messaggi in ingresso in coda per canale. `set_timeout_ms(ms)` accetta valori da 1 a 3.600.000. `set_limits(message_bytes, buffer_bytes, pending_messages)` accetta fino a 16 MiB, 64 MiB e 4.096 rispettivamente. Ciascun valore deve essere positivo e il buffer deve contenere almeno un messaggio di dimensione massima. `add_ice_server(url)` e `set_relay_only(bool)` configurano ICE entro i [limiti del backend](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/User/it-IT/index.md).

`send()` restituisce `true` quando il messaggio è accettato localmente per la trasmissione. Se restituisce `false`, la capacità locale era esaurita e il messaggio non è stato accodato. Controlla `buffered_bytes()` e riprova mentre il canale è aperto. Inviare su un canale non aperto o chiuso, o superare il limite effettivo della dimensione del messaggio, genera una diagnostica. Il limite effettivo del messaggio può essere inferiore a quello configurato. DataChannel chiude un canale in caso di overflow della coda di ricezione e segnala il motivo in `failure()`.

`state()` restituisce `0` iniziale, `1` in connessione, `2` connesso, `3` disconnesso, `4` fallito, `5` chiuso o `6` scaduto. `path()` restituisce `0` sconosciuto, `1` diretto o `2` tramite relay. Esegui il polling di `state()` durante la negoziazione e usa `failure()` del peer o del canale per i dettagli sugli errori. Il timeout copre la negoziazione, a partire dall'offerta o dall'elaborazione di un'offerta remota. I canali stabiliti rimangono aperti indipendentemente da tale scadenza.

Usa `close()` del canale per chiudere un singolo canale oppure `close()` del peer per terminare la connessione e chiuderne i canali. Per riconnetterti, coordina entrambi i lati nell'applicazione. Chiama `restart()` o crea nuovi peer, quindi apri un nuovo canale e scambia nuovi segnali. Un riavvio riuscito mantiene le opzioni, chiude i vecchi canali e scarta i vecchi segnali. Scarta i segnali obsoleti anche nel servizio di segnalazione. Reinvia esplicitamente i dati applicativi se necessario.

## SDK C++

Includi `<VeroScriptP2P.h>` e collega `VeroScript::P2P` da `find_package(VeroScriptP2P CONFIG REQUIRED)`. Passa uno `std::shared_ptr<const VeroScript::P2P::IService>` compatibile a `VeroScript::P2P::CreatePeer` con `FPeerOptions` opzionale. Segui la stessa sequenza di offerta, segnali e canali con `IPeer`, `FSignal` e `IChannel`. `NextSignal()` e `Receive()` restituiscono optional vuoti quando le rispettive code sono vuote. `AcceptChannel()` restituisce un puntatore nullo quando non vi sono canali in sospeso. `TrySend()` utilizza lo stesso risultato di capacità. Consulta l'[esempio dell'SDK DataChannel](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/User/it-IT/index.md#cpp-sdk) per un provider concreto.

## Disponibilità dell'SDK mobile opzionale (0.6.1)

Oltre ai target desktop, P2P è disponibile come SDK mobile opzionale per Android e iOS (`MOBILE-01`). Rimane disabilitato per impostazione predefinita negli SDK mobili di base e viene abilitato separatamente insieme al corrispondente SDK mobile DataChannel.

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
