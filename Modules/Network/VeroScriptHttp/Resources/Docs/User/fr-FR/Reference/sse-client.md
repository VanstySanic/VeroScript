# Client SSE

`FSseClient` lit les événements dans un flux HTTP de taille limitée. Le même appelant logique utilise `Poll`, les accesseurs et `Close`, sans appels simultanés sur le client. Un contexte en arrière-plan utilise ses propres threads d’E/S. Avec un contexte `HostDriven`, l’hôte continue d’appeler `PollIo`. Le client SSE n’ajoute aucun thread par connexion et n’exécute aucun script sur les threads d’E/S.

## Requête et événements

`FSseClient::Connect(context, options, error)` lance la première requête vers `options.Request.Url`. Utilisez `GET` et laissez le corps, le lecteur d’envoi, la fabrique de rejeu, la longueur d’envoi et les données multipart non définis. Le client fixe `Accept: text/event-stream` et gère `Last-Event-ID` d’une reconnexion à l’autre. La requête conserve son autorité de certification, son proxy et ses autres limites explicites.

Par défaut, la requête n’a ni délai total ni limite totale de taille du corps. Le délai d’inactivité de 60 secondes s’applique pendant l’attente des en-têtes et des données du corps. Si vous remplacez `Request`, les délais et limites de cette requête s’appliquent. Les valeurs par défaut sont de 256 Kio pour le tampon circulaire, 64 Kio par ligne, 1 Mio par événement et 64 Kio analysés par appel à `Poll`. Le contexte comptabilise la mémoire du canal et de l’analyseur. L’appelant est propriétaire des copies d’événements qu’il reçoit.

Le rappel facultatif `FSseWork` est emprunté pendant un appel à `Poll`. Il teste l’annulation avec zéro unité au début de l’appel et avant chaque bloc, puis comptabilise uniquement les octets consommés, par blocs d’au plus 8 Kio. Les octets restants sont comptabilisés lors de leur lecture. Une valeur `false` signale `Cancelled`. Les exceptions ordinaires du rappel signalent `Callback`. Une annulation du script ou l’épuisement de son budget entraîne un échec de l’appel à la VM.

| Résultat de `Poll` | Signification |
| --- | --- |
| `0 / Pending` | Attente d’E/S ou d’un nouveau budget d’analyse. |
| `1 / EventReady` | Un événement complet est disponible et `Out` est mis à jour. |
| `2 / Reconnecting` | Attente avant la reconnexion. |
| `3 / Closed` | Fermeture explicite, fermeture du contexte, réponse HTTP 204 ou fin de flux sans nouvel essai. |
| `4 / Failed` | Une erreur définitive est disponible via `Error`. |

Seul `EventReady` modifie `Out`. Le serveur doit renvoyer HTTP 200 avec le type de média `text/event-stream`. HTTP 204 arrête les reconnexions. Si le statut ou le type est invalide, `ResponseHead` conserve le statut et les en-têtes reçus. Une fin de flux ne termine pas un événement incomplet.

## Reconnexion

Les délais initial et maximal sont de 3 et 60 secondes par défaut. `MaxReconnects` compte les tentatives sur toute la durée de vie du client. Il vaut `UINT32_MAX` par défaut et `0` désactive la reconnexion automatique. Une fin de flux ou une erreur de résolution DNS, de connexion, de lecture, d’écriture ou de délai peut déclencher un nouvel essai. Les erreurs de protocole, de configuration, de limite d’analyse et d’allocation sont définitives. Lorsque les essais sont épuisés, une fin de flux normale donne `Closed` et une erreur réseau donne `Failed`.

Le délai `retry` du serveur est conservé entre les connexions et plafonné par `MaxReconnectDelay`. Une ligne vide complète valide l’identifiant de l’événement, y compris pour une mise à jour qui ne contient qu’un identifiant. Les événements suivants sans nouvel identifiant en héritent. Une requête de reconnexion démarre dans `Poll` une fois le délai écoulé. `Close` est idempotente. Le client envoie le dernier identifiant d’événement non vide à la reconnexion. Le serveur détermine les événements à envoyer.

## API de script

Créez un `VS::Http::sse_options` avec `VS::Http::make_sse_options()`. Utilisez `set_limits(line_bytes, event_bytes, buffer_bytes, poll_bytes)`, `set_reconnect(initial_ms, maximum_ms, maximum_reconnects)`, `set_idle_timeout(milliseconds)` (`-1` désactive le délai d’inactivité), `set_request(request)` et `set_backend(id)`.

`VS::Http::connect_sse(context, url)` et `VS::Http::connect_sse_with_options(context, url, options)` renvoient un `VS::Http::sse_client`. L’argument URL remplace l’URL de la requête fournie. Appelez `poll()` pour faire progresser le client et `close()` pour l’arrêter. Lisez `event_data()`, `event_type()` et `event_id()` après un résultat `1` de `poll()`. Les autres accesseurs sont `last_event_id()`, `response_status()`, `reconnect_count()`, `reconnect_remaining()` (en millisecondes), `error_code()`, `error()` et `message_id()` pour l’identifiant du diagnostic.

Sur le serveur, utilisez [`reply_stream`](streaming.md) avec `text/event-stream` pour une réponse SSE continue. Pour une réponse mise en mémoire tampon, utilisez `create_response` et `reply_response`.

<!-- docs-navigation -->

---

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/fr-FR/index.md)

[en-US](../../en-US/Reference/sse-client.md) · [de-DE](../../de-DE/Reference/sse-client.md) · [es-ES](../../es-ES/Reference/sse-client.md) · [fr-FR](sse-client.md) · [it-IT](../../it-IT/Reference/sse-client.md) · [ja-JP](../../ja-JP/Reference/sse-client.md) · [ko-KR](../../ko-KR/Reference/sse-client.md) · [pt-BR](../../pt-BR/Reference/sse-client.md) · [ru-RU](../../ru-RU/Reference/sse-client.md) · [zh-CN](../../zh-CN/Reference/sse-client.md) · [zh-TW](../../zh-TW/Reference/sse-client.md)
