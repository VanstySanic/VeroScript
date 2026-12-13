# Wartung des P2P-Frontends

`VeroScriptP2P.h` definiert den providerneutralen C++-Vertrag. Der Dienst `p2p` verwendet `veroscript.p2p.data-transport` Version `0.1.1`. Behandeln Sie diese unabhängig von der Modulversion. `CreatePeer` behält den Provider bei und serialisiert Peer-Operationen. Zurückgegebene Kanäle behalten ihren eigenen Provider-Lease bei. Konstruieren Sie bei einem Neustart den Ersatztransport, bevor Sie den alten schließen.

Aktivieren Sie `VEROSCRIPT_BUILD_P2P`, um das Frontend zu bauen. Der [DataChannel-Provider](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/Developer/de-DE/index.md) aktiviert es als Abhängigkeit und registriert den Transport separat. Bei aktiviertem `VEROSCRIPT_NETWORK_BUILD_BINDINGS` fordern Sie die CMake-Komponente `Bindings` mit dem passenden Core-Build an. Bewahren Sie `p2p.binding` und sein `{0}`-Argument in allen Sprachressourcen unter `Resources/Localization`.

Die Prüfungen für Modulpaket- und SDK-Konsumenten verwenden `Resources/Tests/PeerExchange.vs`, um automatische und explizite Backend-Auswahl, Text- und Binäraustausch sowie das Schließen von Kanälen abzudecken. Siehe den [Network-Wartungsleitfaden](../../../../../VeroScriptNetwork/Resources/Docs/Developer/de-DE/index.md) für gemeinsame Provider-Registrierung und Ressourcen.

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
