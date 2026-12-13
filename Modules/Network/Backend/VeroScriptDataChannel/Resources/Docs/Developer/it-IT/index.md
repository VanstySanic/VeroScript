# Manutenzione del backend DataChannel

`VeroScriptDataChannel` gestisce il trasporto WebRTC e la registrazione del provider `datachannel` per il [contratto P2P](../../../../../../VeroScriptP2P/Resources/Docs/Developer/it-IT/index.md). Mantieni separato il ciclo di vita del provider da quello di peer e canali. Preserva i limiti su canali attivi, segnali e code di ricezione quando modifichi callback o procedure di chiusura. Il provider legge le impostazioni ICE dalle opzioni di ciascun peer.

Abilita `VEROSCRIPT_BUILD_DATACHANNEL` per compilare la libreria condivisa nativa; questo compila anche P2P e Network. La build utilizza l'albero fissato di libdatachannel e OpenSSL 3.0 o successivo, con il supporto media e WebSocket disabilitato in libdatachannel. Mantieni l'inventario fissato, le patch e le licenze delle dipendenze all'interno del pacchetto del provider. Richiedi il componente CMake `Bindings` per la build Core corrispondente quando assembli i binding di script.

`VeroScriptP2PDirectTests` e `VeroScriptP2PTurnTests` coprono loopback e relay locale. Mantieni i controlli dei consumer dell'SDK e dei pacchetti installati nella revisione di rilascio per verificare il loader reale e il layout delle dipendenze.

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
