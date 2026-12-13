# Compressão WebSocket

CompressionSupported(service) relata a capacidade da compilação, bCompression solicita a negociação (padrão false) e CompressionInfo() relata o resultado real imutável; um peer pode recusar e mensagens comuns continuam. O resultado sobrevive ao fechamento da conexão e do contexto. As janelas de compressão têm padrão 15 em ambas as direções, no intervalo configurável de 9–15; sinalizadores no-context-takeover têm padrão false, Level=8 (0–9) e MemoryLevel=4 (1–9). Prefixos client/server referem-se à direção do protocolo, não a local/remoto. Informações não negociadas ficam desabilitadas com janelas zeradas.

Uma janela de compressor de 8 bits não é suportada e nunca é alterada silenciosamente para 9. O servidor ignora ofertas que exigem sua própria saída de 8 bits, e o cliente rejeita tais seleções. Configuração local inválida resulta em InvalidArgument. Antes da alocação do codec, a negociação verifica nomes, gramática, duplicatas, valores, restrições de oferta e capacidades; escolhas desconhecidas, duplicadas, ausentes ou não suportadas resultam em Protocol. O servidor escolhe a primeira oferta suportada na ordem de chegada, incluindo listas separadas por vírgula, múltiplos campos e números entre aspas.

Limites de payload, mensagem e fila usam bytes de aplicação, descomprimidos no recebimento; uma entrada comprimida minúscula não pode contorná-los. Excesso gera Limit, DEFLATE/quadro inválido gera Protocol, fechamento limpo gera Closed, leitura nativa gera Read e inatividade gera TimedOut. O primeiro motivo terminal é retido após a drenagem das mensagens completas enfileiradas. Cada conexão em negociação reserva 1 MiB da cota do contexto antes da alocação do codec; libera se a negociação for recusada e, caso contrário, retém durante todo o tempo de vida real do codec. Trata-se de uma reserva gerenciada conservadora, não do pico exato do processo.

Com a compressão compilada fora da build, compression_supported é false e habilitá-la retorna Unsupported; ws/wss comum permanece funcional. O descritor de dependência instalado relata websocketCompression. No script, make_compression_options expõe getters/setters de client/server_window_bits, level, memory_level e no_context_takeover; options.set_compression_options cria snapshot deles. connection.compression expõe resultados de enabled/window/takeover. A compressão não altera a semântica de texto, binário, vazio, fragmentos ou controle.

## Exemplos

```VeroScript
VS::WebSocket::compression_options compression = VS::WebSocket::make_compression_options();
compression.set_server_window_bits(12);
compression.set_client_no_context_takeover(true);
VS::WebSocket::options options = VS::WebSocket::make_options();
options.set_compression(true);
options.set_compression_options(compression);
// Query after a successful connection.
VS::WebSocket::compression_info actual = connection.compression();
```

<!-- docs-navigation -->

---

[WebSocket](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../../en-US/Reference/websocket-compression.md) · [de-DE](../../de-DE/Reference/websocket-compression.md) · [es-ES](../../es-ES/Reference/websocket-compression.md) · [fr-FR](../../fr-FR/Reference/websocket-compression.md) · [it-IT](../../it-IT/Reference/websocket-compression.md) · [ja-JP](../../ja-JP/Reference/websocket-compression.md) · [ko-KR](../../ko-KR/Reference/websocket-compression.md) · [pt-BR](websocket-compression.md) · [ru-RU](../../ru-RU/Reference/websocket-compression.md) · [zh-CN](../../zh-CN/Reference/websocket-compression.md) · [zh-TW](../../zh-TW/Reference/websocket-compression.md)
