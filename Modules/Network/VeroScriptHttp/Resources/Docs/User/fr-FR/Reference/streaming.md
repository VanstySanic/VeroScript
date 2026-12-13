# Flux d’octets bornés

SendStream donne Operation/Body/TryHead, attente de tête false sans erreur, tête immuable sans duplication dans response.Body ; fin donne BodyBytes/trailers. Tampon ≥16 Kio et ≤limite contexte, distinct du total. Videz pendant le transfert. Les blocs curl se suspendent/rejouent sans duplication ; directions indépendantes, autres connexions continuent. Annuler/abandonner reader annule ; octets déjà possédés lus avant erreur terminale. Pas de cap sur toutes les allocations TLS/curl/HTTP2/OS.

Le lecteur d’envoi a un seul consommateur. Lorsque `UploadLength` est inconnue, le backend choisit le découpage des messages HTTP/1.1. `MaxUploadBytes` vaut 64 Mio par défaut. L’envoi échoue si la source se termine avant la longueur déclarée. `WouldBlock` suspend le transfert jusqu’à l’arrivée de nouvelles données ou à la fermeture de la source par son producteur. Un envoi unique au niveau de la requête ne peut être réutilisé, combiné avec un corps tamponné ou multipart, envoyé avec `HEAD` ni redirigé automatiquement. La fabrique native `UploadFactory` permet un rejeu explicite. Un corps multipart peut contenir des parties tamponnées et des parties lues dans un flux. Le backend fixe `Content-Length` et `Transfer-Encoding` et refuse les conflits. Dans un script, fournissez les deux arguments de `request.set_upload(reader, length)`. Passez `-1` pour une longueur inconnue. `request.set_upload_limit(bytes)` définit la limite d’envoi. L’opération renvoyée par `send_stream` expose `operation()`, `body()`, `head_ready()` et `head()`. La réponse finale expose `body_bytes()`. Le travail de la VM reste limité. Cédez l’exécution sur `WouldBlock` et continuez de traiter les E/S en mode `HostDriven`.

ReplyStream fige têtes/trailers et consomme un BodySource exclusif d’un Body non vide. États 0 Uncommitted/1 HeadersSent/2 BodyStreaming/3 Finished/4 Aborted ; BodyBytes compte blocs entièrement écrits. Fin = acceptation locale, pas traitement distant, pas de rollback envoyé. HTTP1.1 chunked si inconnu/trailers sinon longueur ; HTTP1.0 inconnu ferme, pas de trailers ; HEAD seulement têtes, 204/304 sans corps et source annulée. Longueur erronée Protocol, plafond Limit. Framing reconstruit, trailers sans champs de framing/connexion/routage. Arguments invalides précommit ne consomment pas exchange. Blocs ≤16 Kio distincts de pipe ; échec/cancel/délai ferme. ResponseTimeout inactivité, options.Timeout total ; SSE peut désactiver total, pas quota. reply_stream prend longueur/total -1, pipe même contexte, fournit operation/state/body_bytes ; trailers fixés avant soumission.

bStreamRequests=false par défaut. Activé : Accept après têtes, Request.Body vide, BodyStream/BodyOperation mono-consommateur ; résultat final body_bytes/trailers, tête précoce inchangée, 100-continue avant lecture. Tampon défaut 64 Kio, total MaxStreamBodyBytes, blocs ≤16 Kio/capacité. Videz ou annulez ; requête suivante après corps ET réponse, ancien exchange inutilisable pour elle. Options script valeur pour stream_requests/tampon/totaux/têtes/attentes/délais/TLS ; accès flux interdit en mode tamponné. Entrée/sortie progressent indépendamment.

Shutdown arrête admission/Accepts et connexions non livrées/inactives ; exchanges livrés finissent dans grace, sans requête suivante. Expiration force bForced, ClosedConnections compte les actifs initiaux, pas leur libération physique. Grace 0–365 jours et délai total restent actifs ; Cancel/timeout/Close conservent leur erreur. Deuxième shutdown actif : State, déjà fermé : succès/0. Gardez le handle, destruction=Close. Script shutdown(grace_ms,total_timeout_ms), shutdown_forced/shutdown_connections et requêtes header/trailer insensibles à la casse suivent les résultats typés.

## Exemples

```VeroScript
VS::Network::byte_pipe output = VS::Network::create_byte_pipe(context, 65536);
VS::Http::response_builder response = VS::Http::create_response(200, "");
response.set_header("Content-Type", "text/event-stream");
VS::Http::response_stream_operation sending = exchange.reply_stream(response, output.reader(), -1, -1);
VS::Network::writable_stream writer = output.writer();
writer.write(VS::Http::encode_sse("hello", "", ""));
// On WouldBlock yield; retry the unaccepted suffix on a later tick.
writer.finish();
```

<!-- docs-navigation -->

---

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/fr-FR/index.md)

[en-US](../../en-US/Reference/streaming.md) · [de-DE](../../de-DE/Reference/streaming.md) · [es-ES](../../es-ES/Reference/streaming.md) · [fr-FR](streaming.md) · [it-IT](../../it-IT/Reference/streaming.md) · [ja-JP](../../ja-JP/Reference/streaming.md) · [ko-KR](../../ko-KR/Reference/streaming.md) · [pt-BR](../../pt-BR/Reference/streaming.md) · [ru-RU](../../ru-RU/Reference/streaming.md) · [zh-CN](../../zh-CN/Reference/streaming.md) · [zh-TW](../../zh-TW/Reference/streaming.md)
