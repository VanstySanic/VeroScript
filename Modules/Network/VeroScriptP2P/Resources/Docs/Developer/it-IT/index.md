# Manutenzione del frontend P2P

`VeroScriptP2P.h` definisce il contratto C++ indipendente dal provider. Il servizio `p2p` utilizza `veroscript.p2p.data-transport` versione `0.1.1`. Tratta questa versione indipendentemente dalla versione del modulo. `CreatePeer` trattiene il provider e serializza le operazioni del peer. I canali restituiti trattengono il proprio lease del provider. Costruisci il trasporto sostitutivo prima di chiudere quello precedente durante un riavvio.

Abilita `VEROSCRIPT_BUILD_P2P` per compilare il frontend. Il [provider DataChannel](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/Developer/it-IT/index.md) lo abilita come dipendenza e registra il trasporto separatamente. Con `VEROSCRIPT_NETWORK_BUILD_BINDINGS` abilitato, richiedi il componente CMake `Bindings` con la build Core corrispondente. Mantieni `p2p.binding` e il relativo argomento `{0}` in tutte le risorse di localizzazione sotto `Resources/Localization`.

I controlli dei pacchetti modulo e dei consumer SDK utilizzano `Resources/Tests/PeerExchange.vs` per coprire la selezione automatica ed esplicita del backend, lo scambio di testo e dati binari e la chiusura dei canali. Consulta la [guida alla manutenzione di Network](../../../../../VeroScriptNetwork/Resources/Docs/Developer/it-IT/index.md) per la registrazione condivisa dei provider e le risorse.

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
