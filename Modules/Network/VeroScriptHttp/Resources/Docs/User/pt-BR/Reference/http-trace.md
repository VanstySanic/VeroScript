# Cadeias de respostas e estatísticas HTTP

FAttemptDetails é imutável. Uma resposta bem-sucedida compartilha os detalhes de sua tentativa final; FAttemptHistory também expõe cabeçalhos concluídos após falha de transporte, cancelamento, tempo limite ou fechamento. Snapshots retêm dados e código após o fechamento do contexto; cópias compartilham detalhes, mas novo armazenamento de histórico/cadeia continua contabilizado.

Responses registra cabeçalhos informativos, de redirecionamento e finais completos na ordem de chegada, excluindo cabeçalhos parciais e cabeçalhos de proxy CONNECT. Status/Url/Method descrevem a resposta real; Locations preserva duplicatas, valores vazios e ordem. bRedirectFollowed indica que o backend realmente seguiu o redirecionamento, e RedirectUrl indica o destino resolvido; RedirectMethod só é conhecido quando um próximo cabeçalho completo o comprova, caso contrário fica vazio. Redirecionamentos ficam desabilitados por padrão. 301/302 podem alterar POST para GET, 303 altera para GET exceto HEAD, e 307/308 preservam método/corpo. Streams precisam de fábricas de reprodução; todos os saltos compartilham prazo e limites cumulativos. Falha ao seguir um redirecionamento é uma falha de transporte visível no histórico, não um sucesso fabricado.

Cabeçalhos personalizados de requisição seguem as regras fixadas de encaminhamento do curl, incluindo cabeçalhos comuns entre destinos; Authorization/Cookie/Host usam os padrões especiais do curl. Esta API de rastreamento não controla o encaminhamento. O cabeçalho antecipado de SendStream possui detalhes independentes com Statistics.bFinal=false; ele nunca muda à medida que chegam o corpo posterior ou os detalhes finais.

Estatísticas opcionais uint64 nativas do backend mapeiam para int64 no script, com -1 indicando indisponível; estouro falha e zero permanece válido. Os tempos estão em microssegundos: TotalTimeUs corresponde apenas a esta tentativa, QueueTimeUs é a espera no curl após a admissão no módulo, NameLookup/Connect/AppConnect/PreTransfer/StartTransfer são marcos cumulativos e RedirectTimeUs totaliza os redirecionamentos antes da transferência final. AppConnect reutilizado ou sem TLS pode ser zero. Marcos redirecionados não podem ser tratados como estágios isolados de conexão. NewConnections/FollowedRedirects contam eventos reais.

LastTransferDownloadedBytes/UploadedBytes correspondem ao payload final do curl, sem cabeçalhos, com o download medido antes da decodificação de conteúdo. ReceivedHeaderBytes inclui todas as linhas de cabeçalho entregues, respostas informativas e trailers, excluindo CONNECT suprimido. AcceptedBodyBytes inclui o corpo de redirecionamento entregue, não a reprodução pausada duplicada. Attempt DownloadedBytes é o corpo aceito e UploadedBytes é o payload final do backend; limites de upload pré-pagos não são medições de tráfego. Nenhuma retransmissão TCP, enquadramento TLS, buffer completo do backend ou total físico na rede é relatado. No script, response/attempt.details expõe response_count/response/statistics, o cabeçalho expõe status/url/method/location_count/location/redirect_followed/redirect_url/redirect_method, estatísticas em snake_case e is_final. Respostas construídas manualmente não têm detalhes do cliente.

## Exemplos

```cpp
request.follow_redirects(true);
request.set_redirect_limit(4);
VS::Http::transfer_details details = response.details();
VS::Http::response_head first = details.response(0);
VS::Http::transfer_statistics stats = details.statistics();
print(first.url());
print(to_string(stats.total_time_us()));
```

<!-- docs-navigation -->

---

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../../en-US/Reference/http-trace.md) · [de-DE](../../de-DE/Reference/http-trace.md) · [es-ES](../../es-ES/Reference/http-trace.md) · [fr-FR](../../fr-FR/Reference/http-trace.md) · [it-IT](../../it-IT/Reference/http-trace.md) · [ja-JP](../../ja-JP/Reference/http-trace.md) · [ko-KR](../../ko-KR/Reference/http-trace.md) · [pt-BR](http-trace.md) · [ru-RU](../../ru-RU/Reference/http-trace.md) · [zh-CN](../../zh-CN/Reference/http-trace.md) · [zh-TW](../../zh-TW/Reference/http-trace.md)
