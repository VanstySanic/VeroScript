# Mensagens e quadros de controle WebSocket

Send(FMessage) é uma mensagem completa e exige bFinal=true. SendFragment inicia ou continua uma mensagem; o primeiro fragmento define texto/binário e o final marca a conclusão. Enquanto fragmentada, outra mensagem completa de negócio falha com State; Ping e fechamento continuam possíveis. Cancelar um fragmento enfileirado não altera o estado da mensagem; cancelar uma escrita ativa fecha a conexão. A validação UTF-8 abrange toda a mensagem de texto e pode cruzar limites de fragmentos; todos os fragmentos compartilham MaxMessageBytes. Um fragmento rejeitado não consome o estado de fragmento concluído.

Receive retorna mensagens completas por padrão. bReceiveFragments retorna blocos de bytes limitados com bFirst/bFinal, sem garantia de limites de quadro ou UTF-8. Um bloco só é uma mensagem completa se AMBOS os sinalizadores forem true; não analise seu bloco final isoladamente como JSON. Snapshots imutáveis de resultado retêm a cota de payload enquanto a operação ou os resultados viverem.

Ping permite ≤125 bytes pela fila serial de escrita; o backend lida com Pong automático. TryTakeControl não é bloqueante, preserva a saída se não houver evento e a fila limitada deve ser drenada. Estouro fecha com Limit; mensagens completas enfileiradas continuam legíveis, receives posteriores relatam Limit, enquanto receives já cancelados permanecem Cancelled. IdleTimeout tem padrão de 60 s e bKeepAlivePings é true; nullopt desabilita o tempo limite de inatividade. Keepalive não substitui prazos totais por operação.

Subprotocolos são ofertas ordenadas do cliente e preferências do servidor, tokens HTTP não vazios com diferenciação de maiúsculas/minúsculas sem duplicatas, ≤128 entradas e ≤16 KiB serializados. O servidor escolhe sua primeira interseção preferida; bRequireSubprotocol tem padrão false, e true exige um protocolo negociado configurado. Clientes rejeitam seleções duplicadas, múltiplas ou não ofertadas. Subprotocol() é imutável. Bytes pré-lidos do servidor sobrevivem ao handshake, com reserva conservadora de 64 KiB de handshake quando preferências de protocolo são usadas. Close cancela temporizadores mesmo que os handles permaneçam retidos.

No script, make_options oferece suporte a set_receive_fragments/set_compression/set_limits/set_timeout/set_idle_timeout/set_tls e configuração copiada. send_text_fragment/send_binary_fragment/ping/try_control expõem dados; a operação receive tem is_text/is_first/is_final/data, e control tem has_value/is_ping/payload. add_subprotocol/clear_subprotocols/set_require_subprotocol e connection.subprotocol expõem a negociação. Nenhum evento de controle significa payload vazio com has_value=false.

## Padrões

| API | Valor |
| --- | --- |
| `FOptions::MaxMessageBytes` | `16 MiB` |
| `MaxQueuedBytes / MaxQueuedMessages` | `32 MiB / 128` |
| `Close(Code)` | `1000` |

<!-- docs-navigation -->

---

[WebSocket](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../../en-US/Reference/websocket.md) · [de-DE](../../de-DE/Reference/websocket.md) · [es-ES](../../es-ES/Reference/websocket.md) · [fr-FR](../../fr-FR/Reference/websocket.md) · [it-IT](../../it-IT/Reference/websocket.md) · [ja-JP](../../ja-JP/Reference/websocket.md) · [ko-KR](../../ko-KR/Reference/websocket.md) · [pt-BR](websocket.md) · [ru-RU](../../ru-RU/Reference/websocket.md) · [zh-CN](../../zh-CN/Reference/websocket.md) · [zh-TW](../../zh-TW/Reference/websocket.md)
