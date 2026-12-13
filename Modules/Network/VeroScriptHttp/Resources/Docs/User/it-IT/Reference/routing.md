# Routing HTTP

Le copie di `FRouter` condividono le registrazioni; la corrispondenza sull'immutabile `FRouteSnapshot` non acquisisce alcun lock di aggiornamento e sopravvive alle modifiche successive. Le route hanno un metodo, un pattern che inizia con `/` e un ID `uint64` univoco (`int64` non negativo negli script). Il metodo `*` corrisponde a tutti; gli altri metodi distinguono tra maiuscole e minuscole, senza fallback implicito `HEAD→GET`. Un segmento esatto prevale su `:name`, che prevale sul wildcard finale `*name`, quindi il metodo esplicito prevale a parità di struttura. ID o nomi duplicati, pattern sovrapposti di pari priorità sotto lo stesso metodo e wildcard non finali fanno fallire la registrazione.

`/files/*path` corrisponde a `/files/` ma non a `/files`. I segmenti vuoti, finali o con punti vengono preservati; il percorso viene suddiviso sugli slash grezzi e poi ciascun segmento viene decodificato una sola volta. `a%2Fb` rimane un unico segmento con parametro `a/b`; `%252F` diventa `%2F`. `RawTarget` viene preservato, mentre `Path` ricodifica i segmenti senza perdere i confini degli slash codificati. La query preserva ordine, duplicati e la distinzione tra `key` e `key=`, mentre `+` rimane `+`. L'assenza di corrispondenza è un successo con `bFound=false`, distinto dai target non validi o fuori limite. `FRouteLimits` limita conteggio, segmenti, byte del pattern, target e query. Gli errori di aggiornamento o corrispondenza preservano la tabella e l'output precedenti; `Remove` restituisce `false` per un ID assente.

Negli script, `create_router`, `add`, `remove`, `snapshot`, `snapshot.size`, `snapshot.match` ed `exchange.route` espongono `found`, `id`, `raw_target`, `path`, `parameter_count`, `parameter_name`, `parameter_value`, `query_count`, `query_name`, `query_value` e `has_equals`. Il router esegue solo la corrispondenza; esegui i gestori dal contesto di accettazione o operazione esistente.

## Esempi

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

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../../en-US/Reference/routing.md) · [de-DE](../../de-DE/Reference/routing.md) · [es-ES](../../es-ES/Reference/routing.md) · [fr-FR](../../fr-FR/Reference/routing.md) · [it-IT](routing.md) · [ja-JP](../../ja-JP/Reference/routing.md) · [ko-KR](../../ko-KR/Reference/routing.md) · [pt-BR](../../pt-BR/Reference/routing.md) · [ru-RU](../../ru-RU/Reference/routing.md) · [zh-CN](../../zh-CN/Reference/routing.md) · [zh-TW](../../zh-TW/Reference/routing.md)
