# Configuración TLS

La disponibilidad de TLS se consulta en el contexto seleccionado: `TlsAvailable(context)`. Los servidores HTTPS y WSS usan el servicio de transporte seleccionado; HTTPS de curl sigue su propia implementación TLS. Deshabilitar el TLS del servidor Boost no deshabilita el HTTPS de curl.

FTlsOptions posee la cadena de certificados PEM, la clave privada, la contraseña opcional y la confianza; su texto de configuración combinado tiene un máximo de 4 MiB. Los hosts leen explícitamente recursos o archivos; no se realiza ninguna búsqueda en el directorio de trabajo actual. Los contextos TLS de servidor reutilizan la configuración. FServerOptions::Tls habilita HTTPS y WebSocket::FOptions::Tls habilita WSS. Los clientes usan URL wss, TrustPem opcional y bUseSystemTrust. La identidad del par y SNI siguen el nombre de host de destino (las identidades IP se comprueban como IP); se aplican los plazos de negociación y el cierre del contexto.

En script, make_tls_options proporciona set_trust_pem/use_system_trust/set_certificate_pem/set_private_key_pem/set_private_key_password. HTTP y WebSocket exponen listen_tls(context,address,port,options); WebSocket añade connect_tls(context,url,options,timeout). Los proveedores y las bibliotecas TLS suministradas deben coincidir con el destino; la disponibilidad de la plataforma requiere su propio despliegue nativo.

<!-- docs-navigation -->

---

[Network](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../../en-US/Reference/tls.md) · [de-DE](../../de-DE/Reference/tls.md) · [es-ES](tls.md) · [fr-FR](../../fr-FR/Reference/tls.md) · [it-IT](../../it-IT/Reference/tls.md) · [ja-JP](../../ja-JP/Reference/tls.md) · [ko-KR](../../ko-KR/Reference/tls.md) · [pt-BR](../../pt-BR/Reference/tls.md) · [ru-RU](../../ru-RU/Reference/tls.md) · [zh-CN](../../zh-CN/Reference/tls.md) · [zh-TW](../../zh-TW/Reference/tls.md)
