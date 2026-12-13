# Configurazione TLS

La disponibilità di TLS si interroga sul contesto selezionato: `TlsAvailable(context)`. I server HTTPS e WSS utilizzano il servizio di trasporto selezionato; HTTPS di curl segue la propria implementazione TLS. Disabilitare il TLS server di Boost non disabilita HTTPS di curl.

`FTlsOptions` possiede catena di certificati PEM, chiave privata, password opzionale e certificati di fiducia; il loro testo di configurazione combinato è al massimo di 4 MiB. Gli host leggono esplicitamente risorse o file; non viene effettuata alcuna ricerca nella directory corrente. I contesti TLS server riutilizzano la configurazione. `FServerOptions::Tls` abilita HTTPS, `WebSocket::FOptions::Tls` abilita WSS. I client usano URL `wss`, `TrustPem` opzionale e `bUseSystemTrust`. Identità del peer e SNI seguono l'hostname di destinazione (le identità IP vengono verificate come IP); si applicano le scadenze di handshake e la chiusura del contesto.

Negli script, `make_tls_options` fornisce `set_trust_pem`, `use_system_trust`, `set_certificate_pem`, `set_private_key_pem` e `set_private_key_password`. HTTP e WebSocket espongono `listen_tls(context, address, port, options)`; WebSocket aggiunge `connect_tls(context, url, options, timeout)`. Provider e librerie TLS forniti devono corrispondere al target; la disponibilità sulla piattaforma richiede la propria distribuzione nativa.

<!-- docs-navigation -->

---

[Network](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../../en-US/Reference/tls.md) · [de-DE](../../de-DE/Reference/tls.md) · [es-ES](../../es-ES/Reference/tls.md) · [fr-FR](../../fr-FR/Reference/tls.md) · [it-IT](tls.md) · [ja-JP](../../ja-JP/Reference/tls.md) · [ko-KR](../../ko-KR/Reference/tls.md) · [pt-BR](../../pt-BR/Reference/tls.md) · [ru-RU](../../ru-RU/Reference/tls.md) · [zh-CN](../../zh-CN/Reference/tls.md) · [zh-TW](../../zh-TW/Reference/tls.md)
