# WebRTC-DataChannel-Backend

Das optionale Paket `vs-datachannel` stellt das Backend `datachannel` für [P2P](../../../../../../VeroScriptP2P/Resources/Docs/User/de-DE/index.md) bereit. Verwenden Sie es für WebRTC-Text- und Binärdatenkanäle. Installieren oder aktivieren Sie es im selben Projekt wie `vs-p2p` und dessen Abhängigkeiten. Wenn Sie beim Erstellen von Peers explizit `"datachannel"` angeben, muss im Projekt ein kompatibler Provider aktiviert sein.

## Signalisierung und Verbindungspfade

Die Anwendung stellt ihren eigenen Signalisierungsdienst bereit, um SDP-Offers, SDP-Answers und ICE-Kandidaten auszutauschen. Dieser Dienst ist vom Datenkanal und von ICE-Servern getrennt. Konfigurieren Sie jeden Peer vor dem Erstellen mit `add_ice_server(url)` entsprechend dem Netzwerk auf dieser Seite.

Legen Sie ICE-URLs und Relay-Richtlinie in den Optionen jedes Peers fest. Der Provider lehnt eine nicht-leere Projektdienst-Konfiguration ab.

- **Direkt.** Ohne ICE-Server kann das Backend versuchen, eine direkte Verbindung über lokal verfügbare Adressen herzustellen. Ob die Verbindung zustande kommt, hängt von den Netzwerken und Firewalls der Peers ab.
- **STUN.** Ein Server wie `stun:stun.example:3478` hilft einem Peer, seine öffentlich sichtbare Adresse für einen möglichen direkten ICE-Pfad zu ermitteln. Anwendungsnachrichten laufen nicht über STUN.
- **TURN.** Ein unabhängig betriebener und erreichbarer TURN-Dienst leitet Daten weiter, wenn ICE einen Relay-Pfad wählt. Verwenden Sie authentifiziertes TURN über UDP, zum Beispiel `turn:USER:PASSWORD@turn.example:3478`. Verwenden Sie Host und Zugangsdaten Ihres Deployments. Für reines Relay-Verhalten setzen Sie `set_relay_only(true)` und konfigurieren Sie auf jedem Peer, für den die Richtlinie gilt, einen TURN-Server.

Dieses Backend akzeptiert bis zu einen STUN- und zwei TURN-Server. TURN über TCP und TLS wird nicht unterstützt. ICE-URLs dürfen bis zu 2.048 Bytes lang sein. Das Backend erlaubt bis zu 32 aktive Kanäle pro Peer, einschließlich eingehender Kanäle, die auf Annahme warten. Es begrenzt die lokale Signalwarteschlange und die Warteschlange für frühe Remote-Kandidaten auf jeweils 256 Einträge. SDP ist auf 128 KiB, ein ICE-Kandidat auf 2.048 Bytes und seine Media-ID auf 256 Bytes begrenzt. Die ausgehandelte maximale Nachrichtengröße kann das konfigurierte Sendelimit verringern.

Lesen Sie `path()` aus, nachdem die Verbindung hergestellt wurde. Der Wert `1` bedeutet direkt (einschließlich eines mit STUN gefundenen direkten Pfads), `2` bedeutet weitergeleitet (Relay), und `0` bedeutet, dass der Pfad unbekannt ist. Für Wiederherstellung und Flusskontrolle folgen Sie dem [P2P-Leitfaden](../../../../../../VeroScriptP2P/Resources/Docs/User/de-DE/index.md).

P2P und DataChannel werden als Desktop-Pakete ausgeliefert; seit 0.6.1 sind optionale mobile SDKs für Android und iOS verfügbar (siehe unten). Tests für native Module und SDK-Konsumenten liefen auf Windows x64, Windows x86 unter WoW64, AlmaLinux 9.6 x64 unter WSL und macOS x64 (Intel). Die Kandidaten für Windows x64 und x86 bestanden zudem Paketinstallations-, CLI- und LSP-Prüfungen. Windows ARM64 bestand Cross-Build-, SDK-Link- und SDK-Archiv-Prüfungen. Die Zielausführung auf Windows ARM64, Apple Silicon und den übrigen Desktop-Architekturen steht noch aus. STUN- und TURN-Tests verwendeten lokale Dienste. Ein Deployment hinter öffentlichem NAT ist noch nicht verifiziert. Die Ergebnisse gelten für die konkret getesteten Builds.

<a id="cpp-sdk"></a>

## Natives C++-SDK

Verwenden Sie das kompatible DataChannel-SDK sowie dessen P2P- und Network-Abhängigkeiten. Machen Sie das SDK-Präfix für CMake sichtbar und linken Sie Ihr bestehendes Executable-Target.

```cmake
find_package(VeroScriptDataChannel CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::DataChannel)
```

Übergeben Sie den konkreten Provider an das P2P-Frontend. Dieses Beispiel öffnet einen lokalen Kanal und startet das Offer. Behalten Sie die Peer- und Kanal-Handles und tauschen Sie `FSignal`-Werte mit der Gegenseite aus, bevor Sie senden.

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

Das CMake-Target trägt die P2P-SDK-Abhängigkeit mit. Stellen Sie beim Deployment der Anwendung sicher, dass die installierte dynamische DataChannel-Bibliothek und ihre Laufzeitabhängigkeiten für den Prozess verfügbar sind. Die Skript-Binding-Komponenten werden nur benötigt, wenn der Host diese Bindings ebenfalls lädt.

## Verfügbarkeit optionaler mobiler SDKs (0.6.1)

DataChannel ist außerdem als optionales mobiles SDK für Android und iOS verfügbar (`MOBILE-01`, in Basis-Mobile-SDKs standardmäßig deaktiviert), einschließlich Android-ABI-Builds mit 16-KiB-Seitengröße sowie iOS-Geräte- und Simulator-Slices.

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
