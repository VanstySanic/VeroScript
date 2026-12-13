# Enrutamiento HTTP

Las copias de FRouter comparten los registros; la coincidencia sobre el inmutable FRouteSnapshot no mantiene ningún bloqueo de actualización y sobrevive a las ediciones. Las rutas tienen un método, un patrón que comienza por barra y un ID uint64 único (en script, int64 no negativo). El método * coincide con todos; el resto de métodos distinguen mayúsculas de minúsculas, sin conversión implícita HEAD→GET. Un segmento exacto prevalece sobre :name, que prevalece sobre un *name final; después prevalece el método explícito para formas idénticas. Los ID o nombres duplicados, los patrones solapados con igual prioridad bajo un mismo método y los comodines no finales hacen fallar el registro.

/files/*path coincide con /files/ pero no con /files. Se conservan los segmentos vacíos, finales y de punto; se divide por barra sin procesar y luego se decodifica cada segmento una vez. a%2Fb permanece como un único segmento con parámetro a/b; %252F se convierte en %2F. RawTarget se conserva y Path vuelve a codificar los segmentos sin perder los límites de barras codificadas. Query conserva orden, duplicados y la diferencia entre key y key=, y el signo más sigue siendo más. La ausencia de coincidencia es un éxito con bFound=false, distinto de objetivos no válidos o limitados. FRouteLimits acota cantidad, segmentos, bytes de patrón, objetivo y consulta. Los fallos de actualización o coincidencia conservan la tabla y la salida anteriores; Remove devuelve false para un ID ausente.

En script, create_router/add/remove/snapshot, snapshot.size/match y exchange.route exponen found/id/raw_target/path/parameter_count/name/value/query_count/name/value/has_equals. El enrutador solo realiza la coincidencia; ejecuta los manejadores desde el contexto de aceptación u operación existente.

## Ejemplos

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

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../../en-US/Reference/routing.md) · [de-DE](../../de-DE/Reference/routing.md) · [es-ES](routing.md) · [fr-FR](../../fr-FR/Reference/routing.md) · [it-IT](../../it-IT/Reference/routing.md) · [ja-JP](../../ja-JP/Reference/routing.md) · [ko-KR](../../ko-KR/Reference/routing.md) · [pt-BR](../../pt-BR/Reference/routing.md) · [ru-RU](../../ru-RU/Reference/routing.md) · [zh-CN](../../zh-CN/Reference/routing.md) · [zh-TW](../../zh-TW/Reference/routing.md)
