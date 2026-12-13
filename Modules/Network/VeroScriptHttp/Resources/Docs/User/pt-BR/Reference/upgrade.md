# Upgrade de HTTP para WebSocket

Http e WebSocket dependem apenas de Network; a ponte opcional usa uma fonte opaca e um lease de transferência único, sem dependência de Http para o WebSocket independente. exchange.PrepareUpgrade retorna um FUpgradeSource de propriedade própria que retém a exchange, com metadados imutáveis de cabeçalho, protocolo, backend, contrato e geração; ele não transfere nem envia 101. AcceptUpgrade(context,source,options) retorna uma operação normal de conexão. Contexto e backend devem corresponder, a transferência ocorre apenas uma vez e um único prazo de envio cobre verificações, fila e handshake. A preparação não estende o tempo limite de resposta HTTP.

Exige HTTP/1.1 sem corpo de requisição, sem Transfer-Encoding nem Content-Length diferente de zero e uma exchange original compartilhada. Antes da transferência, valide opções, contexto/contrato, cabeçalhos ≤64 KiB, GET/HTTP1.1/Host/Upgrade/Connection/versão 13/chave de 16 bytes/subprotocolos. Corpos de requisição em stream já devem ter terminado. Exchanges respondidas, enviando, obsoletas ou fechadas falham. Falha de pré-verificação ou cancelamento pré-transferência deixa a fonte reutilizável para uma resposta HTTP normal. Falha pós-transferência fecha o transporte e não pode restaurar HTTP nem enviar uma segunda resposta. O cancelamento pode disputar corrida com a transferência/101; inspecione IsConsumed()/consumed(), não apenas o erro.

A transferência é serializada no mesmo executor, reutiliza o slot de conexão existente e os bytes de quadro pré-lidos e move o TLS HTTPS sem reconectar. Fontes, leases, handshakes e resultados retêm código e recursos; liberar a exchange ou a fonte antiga não pode fechar a nova conexão. Http.Close/Shutdown não possui mais conexões transferidas, enquanto context.Shutdown ainda fecha ambas. O armazenamento de handshake, pré-leitura e resultado permanece contabilizado. Falha de alocação pode fechar o contexto; ainda assim faça shutdown/destruição normalmente. No script, prepare_upgrade e VS::WebSocket::accept_upgrade exigem visibilidade de network/http/websocket; source.protocol/backend/request_head são imutáveis e HostDriven deve continuar fazendo polling.

## Exemplos

```VeroScript
VS::Http::exchange exchange = incoming.exchange();
VS::Network::upgrade_source source = exchange.prepare_upgrade();
VS::WebSocket::options options = VS::WebSocket::make_options();
options.set_timeout(10000);
VS::WebSocket::operation accepting = VS::WebSocket::accept_upgrade(source, options);
```

<!-- docs-navigation -->

---

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../../en-US/Reference/upgrade.md) · [de-DE](../../de-DE/Reference/upgrade.md) · [es-ES](../../es-ES/Reference/upgrade.md) · [fr-FR](../../fr-FR/Reference/upgrade.md) · [it-IT](../../it-IT/Reference/upgrade.md) · [ja-JP](../../ja-JP/Reference/upgrade.md) · [ko-KR](../../ko-KR/Reference/upgrade.md) · [pt-BR](upgrade.md) · [ru-RU](../../ru-RU/Reference/upgrade.md) · [zh-CN](../../zh-CN/Reference/upgrade.md) · [zh-TW](../../zh-TW/Reference/upgrade.md)
