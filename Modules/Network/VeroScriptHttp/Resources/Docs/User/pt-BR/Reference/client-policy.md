# Política do cliente HTTP

`FClient(Context, Service, FClientOptions)` congela a política de pool e cookies; cookies e novas tentativas automáticas ficam desabilitados por padrão. MaxConnections=0 usa o limite do contexto; aplicam-se os limites por host, quantidade/idade do cache ocioso e MaxPendingRequests. Pendentes incluem filas de conexão e esperas de nova tentativa, contabilizadas no prazo original; o excesso resulta em QueueFull. A herança do ambiente de proxy fica desabilitada a menos que bInheritProxyEnvironment=true, e um Proxy de requisição não vazio prevalece. O ambiente do processo não é modificado.

`Send` armazena em buffer a resposta completa: `MaxBodyBytes` deve caber tanto no orçamento de buffer do contexto quanto em `Network::FBytes::max_size()` da plataforma; caso contrário, o envio falha com `InvalidArgument`. `SendStream` mantém um limite total de corpo de 64 bits e limita a memória enfileirada separadamente com `BufferBytes`.

Os cookies são isolados por cliente. MaxCookieBytes reserva uma cota conservadora de registros no contexto; excedê-la relata Limit e limpa o armazenamento, não sendo um limite físico do heap do backend. Cookies()/ClearCookies()/ImportCookies usam registros Netscape, validam importações e retornam snapshot/contagem. A persistência é explícita, sem arquivo de cookies no cwd. Uma alocação irrecuperável no backend durante a importação não precisa reverter atualizações já aplicadas.

A nova tentativa começa com uma tentativa, até no máximo 32. Mais tentativas exigem bAllowReplay; métodos não seguros exigem adicionalmente bAllowUnsafeMethods. Uploads de uso único não podem ser reproduzidos. O UploadFactory nativo fornece uma nova fonte/comprimento para cada tentativa ou retrocesso de redirecionamento, imediatamente no executor de E/S, sem trabalho de script nem bloqueante. Fontes de retrocesso nulas, consumidas, que lançam exceção ou inconsistentes falham. Condições de status/transporte para nova tentativa, atraso exponencial com teto e Retry-After compartilham o mesmo prazo de envio; fechar/cancelar remove os temporizadores. Resolve/Connect/Read/Write/TimedOut/Allocation mapeiam falhas do curl, e outros erros de protocolo mapeiam para Protocol; SystemCode retém o código do curl e erros existentes da fonte são preservados. Uma resposta em stream só pode ser repetida antes que cabeçalhos ou corpo sejam publicados.

Attempts da resposta e o FAttemptHistory opcional retêm tentativas imutáveis, erro e bFinal/bTruncated; final não significa que todos os recursos nativos foram liberados. Não use o mesmo histórico simultaneamente. Reutilizar após bFinal inicia um novo registro sem alterar snapshots antigos. Histórico, resultados e snapshots retêm proprietários/cota; diagnósticos incompletos definem bTruncated sem alterar o erro da operação.

Os limites acumulam entre novas tentativas e redirecionamentos: MaxTotalBodyBytes é o corpo decodificado entregue, incluindo redirecionamentos; MaxTotalHeaderBytes são os cabeçalhos; MaxTotalUploadBytes é o payload de origem, excluindo o enquadramento multipart. Entrada com buffer/multipart é cobrada de forma conservadora antes de cada envio/reprodução; entrada em streaming é cobrada na aceitação. MaxBodyBytes/MaxUploadBytes também se aplicam. A cota de upload reservada não representa estatísticas de rede. set_redirect_limit(0) desabilita o acompanhamento de redirecionamentos. No script, make_client_options/make_retry_options, create_client_with_options, request.set_retry_options e os setters total_*_limit expõem essas políticas; métodos de cookie retornam operações tipadas e make_attempt_history/set_attempt_history/snapshot expõem diagnósticos.

## Exemplos

```VeroScript
VS::Http::client_options options = VS::Http::make_client_options();
options.set_cookies(true);
options.set_max_cookie_bytes(8192);
VS::Http::client client = VS::Http::create_client_with_options(context, options);

VS::Http::retry_options retry = VS::Http::make_retry_options();
retry.set_max_attempts(3);
retry.set_allow_replay(true);
retry.set_delay_ms(100);
request.set_retry_options(retry);
```

## Padrões

| API | Valor |
| --- | --- |
| `MaxConnectionsPerHost / MaxIdleConnections / MaxPendingRequests` | `8 / 64 / 128` |
| `MaxConnectionIdleTime / MaxCookieBytes` | `120 s / 1 MiB` |
| `FRetryOptions::Delay / MaxDelay` | `100 ms / 30000 ms` |
| `bHonorRetryAfter / bRetryTransportErrors` | `true / true` |
| `Statuses` | `408, 429, 500, 502, 503, 504` |

<!-- docs-navigation -->

---

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../../en-US/Reference/client-policy.md) · [de-DE](../../de-DE/Reference/client-policy.md) · [es-ES](../../es-ES/Reference/client-policy.md) · [fr-FR](../../fr-FR/Reference/client-policy.md) · [it-IT](../../it-IT/Reference/client-policy.md) · [ja-JP](../../ja-JP/Reference/client-policy.md) · [ko-KR](../../ko-KR/Reference/client-policy.md) · [pt-BR](client-policy.md) · [ru-RU](../../ru-RU/Reference/client-policy.md) · [zh-CN](../../zh-CN/Reference/client-policy.md) · [zh-TW](../../zh-TW/Reference/client-policy.md)
