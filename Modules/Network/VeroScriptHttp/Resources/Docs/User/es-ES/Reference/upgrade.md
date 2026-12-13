# Actualización de HTTP a WebSocket

Http y WebSocket dependen únicamente de Network; el puente opcional usa una fuente opaca y una concesión de transferencia única, sin dependencia de Http para WebSocket independiente. exchange.PrepareUpgrade devuelve un FUpgradeSource propio que retiene el intercambio, con metadatos inmutables de cabecera/protocolo/backend/contrato/generación; no realiza la transferencia ni envía 101. AcceptUpgrade(context,source,options) devuelve una operación de conexión normal. El contexto y el backend deben coincidir, la transferencia ocurre una sola vez y un único plazo de envío cubre comprobaciones, cola y negociación (*handshake*). La preparación no amplía el tiempo de espera de respuesta HTTP.

Requiere HTTP/1.1 sin cuerpo de petición, sin Transfer-Encoding ni Content-Length distinto de cero, y un intercambio original compartido. Antes de la transferencia se validan opciones, contexto/contrato, cabeceras ≤64 KiB, GET/HTTP1.1/Host/Upgrade/Connection/versión 13/clave de 16 bytes/subprotocolos. Los cuerpos de petición en flujo deben haber finalizado ya. Los intercambios respondidos, en envío, obsoletos o cerrados fallan. Un fallo de comprobación previa o una cancelación previa a la transferencia deja la fuente reutilizable para una respuesta HTTP normal. Un fallo posterior a la transferencia cierra el transporte, no puede restaurar HTTP ni enviar una segunda respuesta. La cancelación puede competir con la transferencia o el 101; inspecciona IsConsumed()/consumed(), no solo el error.

La transferencia se serializa en el mismo ejecutor, reutiliza la ranura de conexión existente y los bytes de trama preleídos, y traslada el TLS de HTTPS sin reconectar. Las fuentes, concesiones, negociaciones y resultados retienen código y recursos; liberar el intercambio o la fuente antiguos no puede cerrar la nueva conexión. Http.Close/Shutdown ya no posee las conexiones transferidas, mientras que context.Shutdown sigue cerrando ambas. El almacenamiento de negociación, prelectura y resultados sigue computando cuota. Un error de asignación puede cerrar el contexto; aun así apágalo y destrúyelo con normalidad. En script, prepare_upgrade y VS::WebSocket::accept_upgrade requieren visibilidad de network/http/websocket; source.protocol/backend/request_head son inmutables y HostDriven debe seguir sondeando.

## Ejemplos

```VeroScript
VS::Http::exchange exchange = incoming.exchange();
VS::Network::upgrade_source source = exchange.prepare_upgrade();
VS::WebSocket::options options = VS::WebSocket::make_options();
options.set_timeout(10000);
VS::WebSocket::operation accepting = VS::WebSocket::accept_upgrade(source, options);
```

<!-- docs-navigation -->

---

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../../en-US/Reference/upgrade.md) · [de-DE](../../de-DE/Reference/upgrade.md) · [es-ES](upgrade.md) · [fr-FR](../../fr-FR/Reference/upgrade.md) · [it-IT](../../it-IT/Reference/upgrade.md) · [ja-JP](../../ja-JP/Reference/upgrade.md) · [ko-KR](../../ko-KR/Reference/upgrade.md) · [pt-BR](../../pt-BR/Reference/upgrade.md) · [ru-RU](../../ru-RU/Reference/upgrade.md) · [zh-CN](../../zh-CN/Reference/upgrade.md) · [zh-TW](../../zh-TW/Reference/upgrade.md)
