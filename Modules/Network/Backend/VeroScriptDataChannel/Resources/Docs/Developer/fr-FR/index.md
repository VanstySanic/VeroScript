# Maintenance du fournisseur DataChannel

`VeroScriptDataChannel` possède le transport WebRTC et l’enregistrement de `datachannel` pour le [contrat P2P](../../../../../../VeroScriptP2P/Resources/Docs/Developer/fr-FR/index.md). Gérez la durée de vie du fournisseur indépendamment de celle des pairs et canaux. Préservez les limites de canaux actifs, de signaux et de files de réception en modifiant les rappels ou la fermeture. Les options ICE sont lues sur chaque pair.

Activez `VEROSCRIPT_BUILD_DATACHANNEL` pour construire la bibliothèque partagée native. Ce choix construit également P2P et Network. La compilation utilise la révision fixée de libdatachannel et OpenSSL 3.0 ou ultérieur. Les fonctions média et WebSocket de libdatachannel sont désactivées. Conservez l’inventaire, les correctifs et les licences des dépendances dans le paquet. Pour les liaisons de script, demandez le composant CMake `Bindings` du build Core correspondant.

`VeroScriptP2PDirectTests` et `VeroScriptP2PTurnTests` couvrent la boucle locale et le relais local. Gardez les vérifications du SDK et du paquet installé dans la revue de publication pour tester le chargeur et l’arborescence réels.

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
