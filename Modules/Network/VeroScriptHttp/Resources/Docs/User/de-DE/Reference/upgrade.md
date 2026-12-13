# HTTP-zu-WebSocket-Upgrade

Http und WebSocket hängen ausschließlich von Network ab; die optionale Brücke verwendet eine opake Quelle und einen eindeutigen Transfer-Lease, ohne Http-Abhängigkeit für eigenständiges WebSocket. `exchange.PrepareUpgrade` gibt eine besessene `FUpgradeSource` zurück, die den Exchange mit unveränderlichen Kopf-, Protokoll-, Backend-, Vertrags- und Generationsmetadaten festhält; sie überträgt weder noch sendet sie 101. `AcceptUpgrade(context, source, options)` liefert eine reguläre Verbindungsoperation zurück. Kontext und Backend müssen übereinstimmen, die Übertragung erfolgt genau einmal, und eine einzige Einreichungsfrist deckt Prüfungen, Warteschlange und Handshake ab. Die Vorbereitung verlängert kein HTTP-Antwort-Timeout.

Erforderlich sind HTTP/1.1 ohne Anfrage-Body, ohne `Transfer-Encoding` bzw. nicht-null `Content-Length` sowie ein geteilter ursprünglicher Exchange. Vor der Übertragung werden Optionen, Kontext/Vertrag, ≤64 KiB Header, `GET`/`HTTP/1.1`/`Host`/`Upgrade`/`Connection`/Version 13/16-Byte-Schlüssel/Subprotokolle validiert. Gestreamte Anfrage-Bodys müssen bereits abgeschlossen sein. Beantwortete, sendende, veraltete oder geschlossene Exchanges schlagen fehl. Ein Fehlschlag in der Vorprüfung oder ein Abbruch vor der Übertragung lässt die Quelle für eine reguläre HTTP-Antwort wiederverwendbar. Ein Fehlschlag nach der Übertragung schließt den Transport und kann weder HTTP wiederherstellen noch eine zweite Antwort senden. Ein Abbruch kann mit der Übertragung oder 101 konkurrieren; prüfen Sie `IsConsumed()`/`consumed()`, nicht nur den Fehler.

Die Übertragung wird auf demselben Executor serialisiert, verwendet den bestehenden Verbindungsslot und bereits vorab gelesene Frame-Bytes weiter und verschiebt HTTPS-TLS ohne Neuverbindung. Quellen, Leases, Handshakes und Ergebnisse behalten Code und Ressourcen bei; das Freigeben des alten Exchanges oder der Quelle kann die neue Verbindung nicht schließen. `Http.Close`/`Shutdown` besitzt übertragene Verbindungen nicht mehr, `context.Shutdown` schließt weiterhin beide. Speicher für Handshake, Vorauslesen und Ergebnisse bleibt angerechnet. Eine Allokation kann den Kontext schließen; fahren Sie dennoch normal herunter und zerstören Sie ihn. Im Skript erfordern `prepare_upgrade` und `VS::WebSocket::accept_upgrade` Sichtbarkeit von `network`, `http` und `websocket`; `source.protocol`/`backend`/`request_head` sind unveränderlich, und `HostDriven` muss weiterhin pollen.

## Beispiele

```VeroScript
VS::Http::exchange exchange = incoming.exchange();
VS::Network::upgrade_source source = exchange.prepare_upgrade();
VS::WebSocket::options options = VS::WebSocket::make_options();
options.set_timeout(10000);
VS::WebSocket::operation accepting = VS::WebSocket::accept_upgrade(source, options);
```

<!-- docs-navigation -->

---

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../../en-US/Reference/upgrade.md) · [de-DE](upgrade.md) · [es-ES](../../es-ES/Reference/upgrade.md) · [fr-FR](../../fr-FR/Reference/upgrade.md) · [it-IT](../../it-IT/Reference/upgrade.md) · [ja-JP](../../ja-JP/Reference/upgrade.md) · [ko-KR](../../ko-KR/Reference/upgrade.md) · [pt-BR](../../pt-BR/Reference/upgrade.md) · [ru-RU](../../ru-RU/Reference/upgrade.md) · [zh-CN](../../zh-CN/Reference/upgrade.md) · [zh-TW](../../zh-TW/Reference/upgrade.md)
