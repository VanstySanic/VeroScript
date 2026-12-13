# HTTP-Routing

Kopien von `FRouter` teilen Registrierungen; der Abgleich auf einer unveränderlichen `FRouteSnapshot` hält kein Update-Lock und überlebt Änderungen. Routen besitzen eine Methode, ein mit Schrägstrich beginnendes Muster und eine eindeutige `uint64`-ID (im Skript nicht-negatives `int64`). Methode `*` passt auf alle; andere Methoden unterscheiden Groß- und Kleinschreibung, ohne implizites `HEAD`→`GET`. Ein exaktes Segment gewinnt vor `:name` vor abschließendem `*name`, und bei identischer Form gewinnt die explizite Methode. Doppelte IDs/Namen, überlappende Muster gleicher Priorität unter derselben Methode und nicht-abschließende Platzhalter schlagen bei der Registrierung fehl.

`/files/*path` passt auf `/files/`, aber nicht auf `/files`. Leere, abschließende und Punkt-Segmente bleiben erhalten; zunächst wird am rohen Schrägstrich getrennt und dann jedes Segment einmal dekodiert. `a%2Fb` bleibt ein einzelnes Segment mit Parameter `a/b`; `%252F` wird zu `%2F`. `RawTarget` bleibt erhalten, `Path` kodiert Segmente erneut, ohne Grenzen kodierter Schrägstriche zu verlieren. `Query` bewahrt Reihenfolge, Duplikate sowie `key` gegenüber `key=`, und Plus bleibt Plus. Kein Treffer ist ein Erfolg mit `bFound=false`, im Unterschied zu ungültigen oder limitierten Zielen. `FRouteLimits` begrenzt Anzahl, Segmente, Musterbytes, Ziel und Query. Fehlgeschlagene Aktualisierungen oder Abgleiche bewahren alte Tabelle bzw. Ausgabe; `Remove` meldet `false` für eine nicht vorhandene ID.

Im Skript legen `create_router`/`add`/`remove`/`snapshot`, `snapshot.size`/`match` und `exchange.route` die Felder `found`/`id`/`raw_target`/`path`/`parameter_count`/`name`/`value`/`query_count`/`name`/`value`/`has_equals` offen. Der Router führt nur den Abgleich durch; führen Sie Handler im bestehenden Accept-/Operationskontext aus.

## Beispiele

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

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../../en-US/Reference/routing.md) · [de-DE](routing.md) · [es-ES](../../es-ES/Reference/routing.md) · [fr-FR](../../fr-FR/Reference/routing.md) · [it-IT](../../it-IT/Reference/routing.md) · [ja-JP](../../ja-JP/Reference/routing.md) · [ko-KR](../../ko-KR/Reference/routing.md) · [pt-BR](../../pt-BR/Reference/routing.md) · [ru-RU](../../ru-RU/Reference/routing.md) · [zh-CN](../../zh-CN/Reference/routing.md) · [zh-TW](../../zh-TW/Reference/routing.md)
