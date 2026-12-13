# Fluxos de bytes limitados

VeroScriptNetworkStream.h fornece um buffer circular limitado de propriedade própria com extremidades de leitor e escritor e sem estado emprestado de VM. Cópias compartilham um único cursor por consumidor/produtor lógico. TryCreateBytePipe(context,capacity,...) contabiliza toda a capacidade do anel nos limites do contexto; sem contexto, chamadores nativos gerenciam os totais. Quantidades de Read/Write são int64 verificados; capacity também deve caber em size_t.

Estados: Progress=0 (requisições não vazias nunca alegam progresso com zero bytes), WouldBlock=1 (zero consumido; ceda o controle), End=2 (produtor finalizado e buffer drenado), Failed=3 (erro estruturado). Requisições vazias não sondam EOF. Write pode aceitar parcialmente; WriteAll é tudo ou nada, e um bloco maior que a capacidade total falha em vez de esperar indefinidamente. Finish encerra a produção; Fail drena os bytes enfileirados antes do erro. Cancelamento ou liberação final do leitor descarta bytes e notifica o produtor; liberação final de um escritor inacabado coloca o leitor em Closed. O Owner permanece ativo por meio de ambas as extremidades e do armazenamento.

No script, VS::Network::create_byte_pipe(context,capacity) permite de 1 byte a 16 MiB. pipe.reader/writer compartilham extremidades. read(count)/write(bytes) transferem no máximo 64 KiB por chamada, preservando NUL; inspecione state/error_code/error em vez de tratar uma string vazia como EOF. buffered/capacity são int64. writer.finish/fail e reader.close controlam o encerramento. Em WouldBlock ceda o controle e, em HostDriven, conduza context.poll no seu proprietário.

<!-- docs-navigation -->

---

[Network](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../../en-US/Reference/streaming.md) · [de-DE](../../de-DE/Reference/streaming.md) · [es-ES](../../es-ES/Reference/streaming.md) · [fr-FR](../../fr-FR/Reference/streaming.md) · [it-IT](../../it-IT/Reference/streaming.md) · [ja-JP](../../ja-JP/Reference/streaming.md) · [ko-KR](../../ko-KR/Reference/streaming.md) · [pt-BR](streaming.md) · [ru-RU](../../ru-RU/Reference/streaming.md) · [zh-CN](../../zh-CN/Reference/streaming.md) · [zh-TW](../../zh-TW/Reference/streaming.md)
