# Wartung des DataChannel-Backends

`VeroScriptDataChannel` besitzt den WebRTC-Transport und die Registrierung des Providers `datachannel` für den [P2P-Vertrag](../../../../../../VeroScriptP2P/Resources/Docs/Developer/de-DE/index.md). Halten Sie die Lebensdauer des Providers getrennt von der Lebensdauer von Peers und Kanälen. Bewahren Sie die Grenzen für aktive Kanäle, Signale und Empfangswarteschlangen bei Änderungen an Callbacks oder am Teardown. Der Provider liest die ICE-Einstellungen aus den Optionen jedes Peers.

Aktivieren Sie `VEROSCRIPT_BUILD_DATACHANNEL` für die native dynamische Bibliothek. Dadurch werden auch P2P und Network gebaut. Der Build verwendet den gepinnten libdatachannel-Quellbaum und OpenSSL 3.0 oder neuer, wobei Medien- und WebSocket-Unterstützung in libdatachannel deaktiviert sind. Belassen Sie das gepinnte Bestandsverzeichnis, die Patches und die Abhängigkeitslizenzen beim Provider-Paket. Fordern Sie die CMake-Komponente `Bindings` für den passenden Core-Build an, wenn Sie Skript-Bindings zusammenstellen.

`VeroScriptP2PDirectTests` und `VeroScriptP2PTurnTests` decken Loopback und lokales Relay ab. Behalten Sie die Prüfungen für SDK- und installierte Paketkonsumenten in der Release-Überprüfung bei, um den echten Loader und das Abhängigkeitslayout zu testen.

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
