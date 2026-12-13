# Peer-to-Peer-Nachrichtenaustausch

Installieren Sie kompatible Pakete `vs-p2p` und `vs-datachannel` für Ihre Runtime und Ihr Ziel im selben Projekt. Zu ihren Abhängigkeiten gehört `vs-network`. Siehe [Paketinstallation](../../../../../../../VeroScriptPackageManager/Resources/Docs/User/de-DE/index.md) für Projekt- und Offline-Installation. Das native Binding stellt Skripten in diesem Projekt `VS::P2P` bereit. `VS::P2P::create_peer("", options)` folgt der [Projektdienstauswahl](../../../../../VeroScriptNetwork/Resources/Docs/User/de-DE/index.md#backend-selection) für `p2p`. Ohne konfigurierten Standard wählt es automatisch ein aktiviertes kompatibles Backend. Verwenden Sie `VS::P2P::create_peer("datachannel", options)`, um das [DataChannel-Backend](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/User/de-DE/index.md) explizit anzufordern.

Für eine Offline-Installation listen Sie die Pfade zu den passenden `.vspkg`-Dateien von `vs-network`, `vs-p2p` und `vs-datachannel` in `p2p-packages.txt` auf, einen pro Zeile. Führen Sie im Projektverzeichnis `veroscript install -r p2p-packages.txt --offline` aus.

## Verbinden und Nachrichten austauschen

1. Erstellen Sie beide Peers. Öffnen Sie auf dem Offerer einen lokalen Kanal, bevor Sie `start_offer()` aufrufen. Nur eine Seite startet das Offer. Die andere Seite erzeugt die Answer, sobald sie das Offer anwendet.
2. Leeren Sie auf jedem Peer `next_signal()`, bis `nullptr` zurückgegeben wird. Senden Sie Art (`kind`), Text und Media-ID über den Signalisierungsdienst Ihrer Anwendung an den anderen Peer und übergeben Sie sie unverändert an `apply_signal(kind, text, mid)`. Die Arten sind `0` (SDP-Offer), `1` (SDP-Answer) und `2` (ICE-Kandidat). Die Media-ID ist bei SDP leer und bei einem Kandidaten erforderlich. Ordnen Sie jedes Signal dem richtigen Verbindungsversuch zu.
3. Pollen Sie `accept_channel()` auf dem empfangenden Peer, bis ein Kanal zurückgegeben wird. Warten Sie vor dem Senden auf `is_open()`. `open_channel(label, protocol, true, -1, -1)` fordert geordnete, zuverlässige Zustellung an. Verwenden Sie `false` für ungeordnete Zustellung. Eines der beiden Limits für teilweise Zuverlässigkeit kann von 0 bis 65.535 gesetzt werden (Wiederholungen oder Millisekunden). Belassen Sie das andere bei `-1`.
4. Verwenden Sie `send(data, false)` für Text und `send(data, true)` für Binärbytes in einer Zeichenkette. `receive()` gibt `nullptr` zurück, wenn die Warteschlange leer ist. Lesen Sie `data()` und `is_binary()` auf einer empfangenen Nachricht. Verwenden Sie `label()` und `protocol()`, um Kanäle zu identifizieren.

Speichern Sie dieses Loopback-Beispiel für einen einzelnen Prozess als `main.vs` im Projekt und führen Sie dort `veroscript main.vs` aus. Es leitet die Signalisierung im Speicher weiter und beendet sich nach dem Empfang von `"hello"` mit Code 0. Für getrennte Prozesse ersetzen Sie die Weiterleitung im Speicher durch Ihren Signalisierungstransport.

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

## Limits und Wiederherstellung

`make_peer_options()` startet ohne ICE-Server, mit deaktiviertem reinem Relay-Modus, einer Aushandlungsfrist von 30 Sekunden, einem Nachrichtenlimit von 64 KiB, einem Pufferlimit von 1 MiB pro Kanal und 256 eingereihten eingehenden Nachrichten pro Kanal. `set_timeout_ms(ms)` akzeptiert 1 bis 3.600.000. `set_limits(message_bytes, buffer_bytes, pending_messages)` akzeptiert bis zu 16 MiB, 64 MiB bzw. 4.096. Jeder Wert muss positiv sein, und der Puffer muss mindestens eine Nachricht maximaler Größe fassen. `add_ice_server(url)` und `set_relay_only(bool)` konfigurieren ICE innerhalb der [Limits des Backends](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/User/de-DE/index.md).

`send()` gibt `true` zurück, wenn die Nachricht lokal zur Übertragung angenommen wurde. Gibt es `false` zurück, war die lokale Kapazität erschöpft und die Nachricht wurde nicht eingereiht. Prüfen Sie `buffered_bytes()` und versuchen Sie es erneut, solange der Kanal geöffnet ist. Das Senden auf einem ungeöffneten oder geschlossenen Kanal oder das Überschreiten des effektiven Nachrichtengrößenlimits löst eine Diagnose aus. Das tatsächliche Nachrichtenlimit kann kleiner als das konfigurierte Limit sein. DataChannel schließt einen Kanal bei Überlauf der Empfangswarteschlange und meldet die Ursache in `failure()`.

`state()` gibt `0` neu, `1` verbindend, `2` verbunden, `3` getrennt, `4` fehlgeschlagen, `5` geschlossen oder `6` Zeitüberschreitung zurück. `path()` gibt `0` unbekannt, `1` direkt oder `2` weitergeleitet zurück. Pollen Sie `state()` während der Aushandlung und nutzen Sie `failure()` des Peers oder Kanals für Fehlerdetails. Das Timeout gilt für die Aushandlung und beginnt beim Offer oder beim Verarbeiten eines Remote-Offers. Hergestellte Kanäle bleiben unabhängig von dieser Frist geöffnet.

Verwenden Sie `close()` des Kanals, um einen einzelnen Kanal zu schließen, oder `close()` des Peers, um die Verbindung zu beenden und seine Kanäle zu schließen. Für eine Wiederverbindung muss die Anwendung beide Seiten koordinieren. Rufen Sie `restart()` auf oder erstellen Sie neue Peers, öffnen Sie dann einen neuen Kanal und tauschen Sie neue Signale aus. Ein erfolgreicher Neustart behält die Optionen bei, schließt alte Kanäle und verwirft alte Signale. Verwerfen Sie veraltete Signale auch in Ihrem Signalisierungsdienst. Senden Sie Anwendungsdaten bei Bedarf explizit erneut.

## C++-SDK

Binden Sie `<VeroScriptP2P.h>` ein und linken Sie `VeroScript::P2P` aus `find_package(VeroScriptP2P CONFIG REQUIRED)`. Übergeben Sie ein kompatibles `std::shared_ptr<const VeroScript::P2P::IService>` zusammen mit optionalen `FPeerOptions` an `VeroScript::P2P::CreatePeer`. Folgen Sie derselben Offer-, Signal- und Kanalsequenz mit `IPeer`, `FSignal` und `IChannel`. `NextSignal()` und `Receive()` geben leere Optionals zurück, wenn ihre Warteschlangen leer sind. `AcceptChannel()` gibt einen Nullzeiger zurück, wenn kein Kanal aussteht. `TrySend()` nutzt dasselbe Kapazitätsergebnis. Siehe das [DataChannel-SDK-Beispiel](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/User/de-DE/index.md#cpp-sdk) für einen konkreten Provider.

## Verfügbarkeit optionaler mobiler SDKs (0.6.1)

Zusätzlich zu Desktop-Targets ist P2P als optionales mobiles SDK für Android und iOS verfügbar (`MOBILE-01`). Es bleibt in Basis-Mobile-SDKs standardmäßig deaktiviert und wird zusammen mit dem passenden mobilen DataChannel-SDK separat aktiviert.

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
