# Http

Les règles communes d’installation des interfaces et de sélection des fournisseurs sont définies dans [Network](../../../../../VeroScriptNetwork/Resources/Docs/User/fr-FR/index.md#backend-selection).

`vs-http` · `VeroScript::Http`

- [Politique du client HTTP](Reference/client-policy.md)
- [Achèvement et durée de vie du programme](Reference/completion.md)
- [Diagnostics et localisation](Reference/diagnostics.md)
- [Fichiers et sortie atomique](Reference/files.md)
- [Chaînes de réponses et statistiques HTTP](Reference/http-trace.md)
- [Adaptateurs JSON](Reference/json-adapters.md)
- [Envoi et analyse multipart](Reference/multipart.md)
- [Référence réseau](Reference/README.md)
- [Routage HTTP](Reference/routing.md)
- [Client SSE](Reference/sse-client.md)
- [Flux d’octets bornés](Reference/streaming.md)
- [Configuration TLS](Reference/tls.md)
- [Passage de HTTP à WebSocket](Reference/upgrade.md)

[Network](../../../../../VeroScriptNetwork/Resources/Docs/User/fr-FR/index.md)

[Boost](../../../../../Backend/VeroScriptBoost/Resources/Docs/User/fr-FR/index.md) · [Curl](../../../../../Backend/VeroScriptCurl/Resources/Docs/User/fr-FR/index.md)

En 0.6.1 (`NET-01`), les appels de script serveur HTTP, client HTTP et SSE utilisant `set_backend("auto")` résolvent `"auto"` vers l’identifiant réel du descripteur du fournisseur sélectionné dans la copie des options de l’appel, tout en conservant la correspondance d’ID explicite et la désactivation `"none"`.

<!-- docs-navigation -->

---

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
