# WebSocket — Referência de rede

As regras compartilhadas de instalação de frontend e seleção de backend são especificadas em [Network](../../../../../../VeroScriptNetwork/Resources/Docs/User/pt-BR/index.md#backend-selection).

`vs-websocket` fixa o `vs-network` correspondente; o ID nativo é websocket, o namespace de script é `VS::WebSocket`, o alvo CMake é VeroScript::WebSocket e o opcional VeroScript::WebSocketBindings exige o Core correspondente. Carregue network antes de websocket e declare as dependências. O WebSocket independente não exige Http/curl/Json. A composição opcional de Json em C++ usa COMPONENTS Json.

FConnection oferece suporte a clientes/servidores ws/wss, texto/binário, compressão opcional, Pong automático e filas limitadas. Leituras nativas continuam sem um receive pendente de script, de modo que Ping e fechamento possam progredir. Aplicam-se as regras de operação, despacho, prazo, tempo de vida e cota do contexto. No script, connect/listen e as variantes TLS/with_options retornam operações específicas do protocolo; acesso a resultado com tipo incorreto, inacabado ou com falha falha. Opções são snapshots por valor. Mantenha o BoostRuntime compartilhado junto aos provedores nativos implantados; todos os componentes nativos devem corresponder em Core/compilação/plataforma/toolchain.

- [Conclusão e tempo de vida do programa](completion.md)
- [Diagnósticos e localização](diagnostics.md)
- [Adaptadores JSON](json-adapters.md)
- [Configuração TLS](tls.md)
- [Compressão WebSocket](websocket-compression.md)
- [Proxy CONNECT WebSocket](websocket-proxy.md)
- [Reconexão WebSocket limitada](websocket-reconnect.md)
- [Mensagens e quadros de controle WebSocket](websocket.md)

<!-- docs-navigation -->

---

[WebSocket](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../../en-US/Reference/README.md) · [de-DE](../../de-DE/Reference/README.md) · [es-ES](../../es-ES/Reference/README.md) · [fr-FR](../../fr-FR/Reference/README.md) · [it-IT](../../it-IT/Reference/README.md) · [ja-JP](../../ja-JP/Reference/README.md) · [ko-KR](../../ko-KR/Reference/README.md) · [pt-BR](README.md) · [ru-RU](../../ru-RU/Reference/README.md) · [zh-CN](../../zh-CN/Reference/README.md) · [zh-TW](../../zh-TW/Reference/README.md)
