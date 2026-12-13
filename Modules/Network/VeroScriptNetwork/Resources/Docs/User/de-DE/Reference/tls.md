# TLS-Konfiguration

Die TLS-Verfügbarkeit wird auf dem ausgewählten Kontext abgefragt: `TlsAvailable(context)`. HTTPS-Server und WSS verwenden den ausgewählten Transportdienst; curl-HTTPS folgt seiner eigenen TLS-Implementierung. Das Deaktivieren von Boost-Server-TLS deaktiviert curl-HTTPS nicht.

`FTlsOptions` besitzt PEM-Zertifikatskette, privaten Schlüssel, optionales Passwort und Vertrauensmaterial; ihr kombinierter Konfigurationstext beträgt höchstens 4 MiB. Hosts lesen Ressourcen und Dateien explizit; es erfolgt keine Suche im aktuellen Arbeitsverzeichnis. Server-TLS-Kontexte verwenden Konfigurationen wieder. `FServerOptions::Tls` aktiviert HTTPS, `WebSocket::FOptions::Tls` aktiviert WSS. Clients verwenden eine `wss`-URL, optionales `TrustPem` und `bUseSystemTrust`. Peer-Identität und SNI folgen dem Ziel-Hostnamen (IP-Identitäten werden als IP geprüft); Handshake-Fristen und das Schließen des Kontexts gelten.

Im Skript stellt `make_tls_options` die Methoden `set_trust_pem`/`use_system_trust`/`set_certificate_pem`/`set_private_key_pem`/`set_private_key_password` bereit. HTTP und WebSocket bieten `listen_tls(context, address, port, options)`; WebSocket ergänzt `connect_tls(context, url, options, timeout)`. Provider und mitgelieferte TLS-Bibliotheken müssen zum Ziel passen; die Plattformverfügbarkeit erfordert ein eigenes natives Deployment.

<!-- docs-navigation -->

---

[Network](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../../en-US/Reference/tls.md) · [de-DE](tls.md) · [es-ES](../../es-ES/Reference/tls.md) · [fr-FR](../../fr-FR/Reference/tls.md) · [it-IT](../../it-IT/Reference/tls.md) · [ja-JP](../../ja-JP/Reference/tls.md) · [ko-KR](../../ko-KR/Reference/tls.md) · [pt-BR](../../pt-BR/Reference/tls.md) · [ru-RU](../../ru-RU/Reference/tls.md) · [zh-CN](../../zh-CN/Reference/tls.md) · [zh-TW](../../zh-TW/Reference/tls.md)
