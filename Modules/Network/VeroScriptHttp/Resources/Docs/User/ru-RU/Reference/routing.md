# Маршрутизация HTTP

Копии `FRouter` разделяют регистрации; сопоставление по неизменяемому `FRouteSnapshot` не удерживает блокировку обновления и переживает изменения. Маршруты содержат метод, шаблон, начинающийся со слэша, и уникальный идентификатор `uint64` (в скриптах — неотрицательный `int64`). Метод `*` соответствует всем методам; остальные методы чувствительны к регистру без неявного преобразования `HEAD→GET`. Точный сегмент имеет приоритет над `:name`, а `:name` — над конечным `*name`; при одинаковой форме побеждает явный метод. Дублирующиеся идентификаторы или имена, перекрывающиеся шаблоны равного приоритета для одного метода и неконечные подстановочные знаки не проходят регистрацию.

`/files/*path` соответствует `/files/`, но не `/files`. Пустые, завершающие и точечные сегменты сохраняются; путь разбивается по сырому слэшу, затем каждый сегмент декодируется однократно. `a%2Fb` остаётся одним сегментом с параметром `a/b`; `%252F` превращается в `%2F`. `RawTarget` сохраняется, `Path` повторно кодирует сегменты без потери границ закодированных слэшей. Строка запроса сохраняет порядок, дубликаты и различие между `key` и `key=`, а плюс остаётся плюсом. Отсутствие совпадения является успехом с `bFound=false`, что отличается от некорректных или превысивших лимиты целей. `FRouteLimits` ограничивает число маршрутов, сегментов, байтов шаблона, цели и запроса. Сбои обновления или сопоставления сохраняют старую таблицу и выходное значение; `Remove` возвращает `false` для отсутствующего идентификатора.

В скриптах `create_router`/`add`/`remove`/`snapshot`, `snapshot.size`/`match` и `exchange.route` предоставляют `found`/`id`/`raw_target`/`path`/`parameter_count`/`name`/`value`/`query_count`/`name`/`value`/`has_equals`. Маршрутизатор только выполняет сопоставление; запускайте обработчики в существующем контексте приёма или операции.

## Примеры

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

[Http](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/ru-RU/index.md)

[en-US](../../en-US/Reference/routing.md) · [de-DE](../../de-DE/Reference/routing.md) · [es-ES](../../es-ES/Reference/routing.md) · [fr-FR](../../fr-FR/Reference/routing.md) · [it-IT](../../it-IT/Reference/routing.md) · [ja-JP](../../ja-JP/Reference/routing.md) · [ko-KR](../../ko-KR/Reference/routing.md) · [pt-BR](../../pt-BR/Reference/routing.md) · [ru-RU](routing.md) · [zh-CN](../../zh-CN/Reference/routing.md) · [zh-TW](../../zh-TW/Reference/routing.md)
