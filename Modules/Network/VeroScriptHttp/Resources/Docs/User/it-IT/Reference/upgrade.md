# Upgrade da HTTP a WebSocket

Http e WebSocket dipendono esclusivamente da Network; il bridge opzionale usa una sorgente opaca e un lease di trasferimento univoco, senza introdurre alcuna dipendenza da Http per WebSocket standalone. `exchange.PrepareUpgrade` restituisce un `FUpgradeSource` di proprietà che trattiene l'exchange, con metadati immutabili di intestazione, protocollo, backend, contratto e generazione; non esegue il trasferimento né invia `101`. `AcceptUpgrade(context, source, options)` restituisce una normale operazione di connessione. Contesto e backend devono coincidere, il trasferimento avviene una sola volta e un'unica scadenza di invio copre controlli, coda e handshake. La preparazione non estende il timeout di risposta HTTP.

È richiesto HTTP/1.1 senza corpo di richiesta, senza `Transfer-Encoding` né `Content-Length` diverso da zero, e un exchange originale condiviso. Prima del trasferimento vengono convalidati opzioni, contesto/contratto, header ≤64 KiB, `GET`, HTTP/1.1, `Host`, `Upgrade`, `Connection`, versione 13, chiave a 16 byte e subprotocolli. I corpi di richiesta in streaming devono essere già terminati. Gli exchange a cui è già stata inviata una risposta, in corso di invio, obsoleti o chiusi falliscono. Un errore nei controlli preliminari o un annullamento prima del trasferimento lascia la sorgente riutilizzabile per una normale risposta HTTP. Un errore successivo al trasferimento chiude il trasporto e non può ripristinare HTTP né inviare una seconda risposta. L'annullamento può entrare in corsa con il trasferimento o con `101`; ispeziona `IsConsumed()`/`consumed()`, non soltanto l'errore.

Il trasferimento viene serializzato sullo stesso esecutore, riutilizza lo slot di connessione esistente e i byte di frame già preletti, e sposta il contesto TLS di HTTPS senza riconnettersi. Sorgenti, lease, handshake e risultati trattengono codice e risorse; il rilascio del vecchio exchange o della sorgente non può chiudere la nuova connessione. `Http.Close`/`Shutdown` non possiedono più le connessioni trasferite, mentre `context.Shutdown` chiude comunque entrambe. Lo storage di handshake, prelettura e risultati rimane addebitato. Un errore di allocazione può chiudere il contesto; esegui comunque shutdown e distruzione normalmente. Negli script, `prepare_upgrade` e `VS::WebSocket::accept_upgrade` richiedono la visibilità di `network`, `http` e `websocket`; `source.protocol`, `source.backend` e `source.request_head` sono immutabili e la modalità `HostDriven` deve continuare a eseguire il polling.

## Esempi

```VeroScript
VS::Http::exchange exchange = incoming.exchange();
VS::Network::upgrade_source source = exchange.prepare_upgrade();
VS::WebSocket::options options = VS::WebSocket::make_options();
options.set_timeout(10000);
VS::WebSocket::operation accepting = VS::WebSocket::accept_upgrade(source, options);
```

<!-- docs-navigation -->

---

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../../en-US/Reference/upgrade.md) · [de-DE](../../de-DE/Reference/upgrade.md) · [es-ES](../../es-ES/Reference/upgrade.md) · [fr-FR](../../fr-FR/Reference/upgrade.md) · [it-IT](upgrade.md) · [ja-JP](../../ja-JP/Reference/upgrade.md) · [ko-KR](../../ko-KR/Reference/upgrade.md) · [pt-BR](../../pt-BR/Reference/upgrade.md) · [ru-RU](../../ru-RU/Reference/upgrade.md) · [zh-CN](../../zh-CN/Reference/upgrade.md) · [zh-TW](../../zh-TW/Reference/upgrade.md)
