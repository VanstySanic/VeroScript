# Maintenance de l’interface P2P

`VeroScriptP2P.h` définit le contrat C++ indépendant du fournisseur. Le service `p2p` utilise `veroscript.p2p.data-transport` version `0.1.1`, distincte de celle du module. `CreatePeer` maintient le fournisseur en vie et sérialise les opérations du pair. Les canaux retournés conservent leur propre référence au fournisseur. Lors d’un redémarrage, créez le nouveau transport avant de fermer l’ancien.

Activez `VEROSCRIPT_BUILD_P2P` pour construire l’interface. Le [fournisseur DataChannel](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/Developer/fr-FR/index.md) l’active comme dépendance et enregistre le transport séparément. Avec `VEROSCRIPT_NETWORK_BUILD_BINDINGS`, demandez le composant CMake `Bindings` correspondant au même build de Core. Conservez `p2p.binding` et son argument `{0}` dans toutes les ressources de `Resources/Localization`.

Les vérifications des consommateurs SDK et paquet utilisent `Resources/Tests/PeerExchange.vs` pour tester la sélection automatique et explicite du fournisseur, l’échange de texte et de données binaires et la fermeture des canaux. Le [guide de maintenance Network](../../../../../VeroScriptNetwork/Resources/Docs/Developer/fr-FR/index.md) décrit l’enregistrement et les ressources communs.

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
