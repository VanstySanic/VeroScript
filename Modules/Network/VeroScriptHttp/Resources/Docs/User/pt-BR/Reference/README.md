# Http — Referência de rede

As regras compartilhadas de instalação de frontend e seleção de backend são especificadas em [Network](../../../../../../VeroScriptNetwork/Resources/Docs/User/pt-BR/index.md#backend-selection).

`vs-http` depende do `vs-network` correspondente, e não de WebSocket ou JSON. O ID de registro nativo é http, o namespace de script é `VS::Http`, o alvo CMake é VeroScript::Http; o componente opcional Bindings fornece VeroScript::HttpBindings com o Core correspondente. Carregue network primeiro, depois http, e declare as dependências visíveis. Os cabeçalhos públicos nativos não expõem tipos curl/Boost.

A API fornece clientes e servidores com buffer/streaming, rotas, multipart, SSE e arquivos. Os pontos de entrada de script incluem create_client, create_request, listen, create_response e acesso tipado ao resultado da operação. Strings preservam NUL binário. Opções são cópias por valor e recebem snapshot no envio. Prazos de operação, despacho de conclusão na thread criadora, contabilização de memória retida e cancelamento seguem Network. Status HTTP 4xx/5xx não constitui, por si só, um erro de transporte.

Formulários e setters comuns de corpo substituem modos de corpo conflitantes. Formulários codificados em URL usam explicitamente codificação percentual de formulário, incluindo sinal de mais/espaço; multipart preserva campos repetidos e bytes binários. Respostas de servidor com buffer usam response_builder e exchange.reply_response; add_header/set_header preservam sua semântica documentada de duplicação/substituição. O leitor/codificador SSE opera sobre dados de evento sem adicionar um loop de reconexão; use o tópico do cliente SSE para reconexão. A composição opcional de JSON em C++ exige COMPONENTS Json e não força JSON no pacote base.

- [Política do cliente HTTP](client-policy.md)
- [Conclusão e tempo de vida do programa](completion.md)
- [Diagnósticos e localização](diagnostics.md)
- [Arquivos e saída atômica](files.md)
- [Cadeias de respostas e estatísticas HTTP](http-trace.md)
- [Adaptadores JSON](json-adapters.md)
- [Envio e análise multipart](multipart.md)
- [Roteamento HTTP](routing.md)
- [Cliente SSE](sse-client.md)
- [Fluxos de bytes limitados](streaming.md)
- [Configuração TLS](tls.md)
- [Upgrade de HTTP para WebSocket](upgrade.md)

<!-- docs-navigation -->

---

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../../en-US/Reference/README.md) · [de-DE](../../de-DE/Reference/README.md) · [es-ES](../../es-ES/Reference/README.md) · [fr-FR](../../fr-FR/Reference/README.md) · [it-IT](../../it-IT/Reference/README.md) · [ja-JP](../../ja-JP/Reference/README.md) · [ko-KR](../../ko-KR/Reference/README.md) · [pt-BR](README.md) · [ru-RU](../../ru-RU/Reference/README.md) · [zh-CN](../../zh-CN/Reference/README.md) · [zh-TW](../../zh-TW/Reference/README.md)
