# Конфигурация TLS

Доступность TLS запрашивается у выбранного контекста: `TlsAvailable(context)`. HTTPS-серверы и WSS используют выбранный транспортный сервис; HTTPS в curl следует собственной реализации TLS. Отключение серверного TLS в Boost не отключает HTTPS в curl.

`FTlsOptions` владеет PEM-цепочкой сертификатов, закрытым ключом, необязательным паролем и корневыми сертификатами доверия; суммарный текст их конфигурации не превышает 4 МиБ. Хосты явно считывают ресурсы или файлы; поиск относительно `cwd` не выполняется. Серверные контексты TLS переиспользуют конфигурацию. `FServerOptions::Tls` включает HTTPS, `WebSocket::FOptions::Tls` — WSS. Клиенты используют URL `wss`, необязательный `TrustPem` и `bUseSystemTrust`. Идентификация удалённой стороны и SNI следуют целевому имени хоста (IP-идентификаторы проверяются как IP); применяются сроки рукопожатия и закрытие контекста.

В скриптах `make_tls_options` предоставляет `set_trust_pem`/`use_system_trust`/`set_certificate_pem`/`set_private_key_pem`/`set_private_key_password`. HTTP и WebSocket предоставляют `listen_tls(context,address,port,options)`; WebSocket добавляет `connect_tls(context,url,options,timeout)`. Провайдеры и поставляемые библиотеки TLS должны соответствовать целевой платформе; доступность на платформе требует соответствующего нативного развёртывания.

<!-- docs-navigation -->

---

[Network](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/ru-RU/index.md)

[en-US](../../en-US/Reference/tls.md) · [de-DE](../../de-DE/Reference/tls.md) · [es-ES](../../es-ES/Reference/tls.md) · [fr-FR](../../fr-FR/Reference/tls.md) · [it-IT](../../it-IT/Reference/tls.md) · [ja-JP](../../ja-JP/Reference/tls.md) · [ko-KR](../../ko-KR/Reference/tls.md) · [pt-BR](../../pt-BR/Reference/tls.md) · [ru-RU](tls.md) · [zh-CN](../../zh-CN/Reference/tls.md) · [zh-TW](../../zh-TW/Reference/tls.md)
