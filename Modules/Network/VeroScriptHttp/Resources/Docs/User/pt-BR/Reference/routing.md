# Roteamento HTTP

Cópias de FRouter compartilham registros; a correspondência em FRouteSnapshot imutável não mantém bloqueio de atualização e sobrevive a edições. As rotas possuem um método, um padrão iniciado por barra e um ID uint64 único (int64 não negativo em script). O método * corresponde a todos; os demais métodos diferenciam maiúsculas de minúsculas, sem conversão implícita HEAD→GET. Segmento exato vence :name, que vence *name final; em seguida, método explícito vence para formatos idênticos. IDs/nomes duplicados, padrões sobrepostos de igual prioridade sob o mesmo método e curingas não finais falham no registro.

/files/*path corresponde a /files/, mas não a /files. Segmentos vazios, finais e de ponto permanecem; a divisão ocorre pela barra bruta e cada segmento é decodificado uma vez. a%2Fb permanece um único segmento com parâmetro a/b; %252F torna-se %2F. RawTarget é preservado, e Path recodifica os segmentos sem perder os limites de barras codificadas. Query preserva ordem, duplicatas e a diferença entre key e key=, e o sinal de mais permanece sinal de mais. Nenhuma correspondência é sucesso com bFound=false, distinto de alvos inválidos ou acima do limite. FRouteLimits limita quantidade, segmentos, bytes do padrão, alvo e query. Falhas de atualização ou correspondência preservam a tabela/saída anterior; Remove relata false para ID ausente.

No script, create_router/add/remove/snapshot, snapshot.size/match e exchange.route expõem found/id/raw_target/path/parameter_count/name/value/query_count/name/value/has_equals. O roteador apenas faz a correspondência; execute os manipuladores a partir do contexto de aceitação/operação existente.

## Exemplos

```cpp
Http::FRouter router;
Network::FError error;
router.TryAdd({1, "GET", "/users/:id"}, error);
const auto routes = router.Snapshot();
Http::FRouteMatch match;
if (routes.TryMatch(exchange->Request().Method, exchange->Request().Target, match, error) && match.bFound)
{
	// Select by match.Id; match.Parameters retains ordered path parameters.
}
```

```VeroScript
VS::Http::router router = VS::Http::create_router();
router.add("GET", "/users/:id", 1);
VS::Http::route_match match = exchange.route(router);
if (match.found())
{
	print(match.parameter_value(0));
}
```

<!-- docs-navigation -->

---

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../../en-US/Reference/routing.md) · [de-DE](../../de-DE/Reference/routing.md) · [es-ES](../../es-ES/Reference/routing.md) · [fr-FR](../../fr-FR/Reference/routing.md) · [it-IT](../../it-IT/Reference/routing.md) · [ja-JP](../../ja-JP/Reference/routing.md) · [ko-KR](../../ko-KR/Reference/routing.md) · [pt-BR](routing.md) · [ru-RU](../../ru-RU/Reference/routing.md) · [zh-CN](../../zh-CN/Reference/routing.md) · [zh-TW](../../zh-TW/Reference/routing.md)
