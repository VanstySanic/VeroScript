# Configuração TLS

A disponibilidade de TLS é consultada no contexto selecionado: `TlsAvailable(context)`. Servidores HTTPS e WSS usam o serviço de transporte selecionado; HTTPS do curl segue sua própria implementação TLS. Desabilitar o TLS de servidor do Boost não desabilita o HTTPS do curl.

FTlsOptions possui cadeia de certificados PEM, chave privada, senha opcional e confiança; seu texto combinado de configuração tem no máximo 4 MiB. Hosts leem explicitamente recursos/arquivos; nenhuma busca no cwd é realizada. Contextos TLS de servidor reutilizam a configuração. FServerOptions::Tls habilita HTTPS, e WebSocket::FOptions::Tls habilita WSS. Clientes usam URL wss, TrustPem opcional e bUseSystemTrust. Identidade do peer e SNI seguem o hostname de destino (identidades IP são verificadas como IP); prazos de handshake e fechamento do contexto se aplicam.

No script, make_tls_options fornece set_trust_pem/use_system_trust/set_certificate_pem/set_private_key_pem/set_private_key_password. HTTP e WebSocket expõem listen_tls(context,address,port,options); WebSocket adiciona connect_tls(context,url,options,timeout). Provedores e bibliotecas TLS fornecidas devem corresponder ao destino; a disponibilidade na plataforma exige sua própria implantação nativa.

<!-- docs-navigation -->

---

[Network](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../../en-US/Reference/tls.md) · [de-DE](../../de-DE/Reference/tls.md) · [es-ES](../../es-ES/Reference/tls.md) · [fr-FR](../../fr-FR/Reference/tls.md) · [it-IT](../../it-IT/Reference/tls.md) · [ja-JP](../../ja-JP/Reference/tls.md) · [ko-KR](../../ko-KR/Reference/tls.md) · [pt-BR](tls.md) · [ru-RU](../../ru-RU/Reference/tls.md) · [zh-CN](../../zh-CN/Reference/tls.md) · [zh-TW](../../zh-TW/Reference/tls.md)
