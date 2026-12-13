# Módulo de eventos

Archivo de módulo: `delegate.vs`

Impórtelo con:

```VeroScript
import "delegate.vs";
```

Utilice `std::delegate` y `std::multicast_delegate` en scripts públicos. Sus grafías sin calificar nombran los mismos tipos; importar `delegate.vs` es obligatorio para ambos. Todos los miembros utilizan nombres en minúsculas.

## Delegados unidifusión

`delegate` almacena un controlador con hasta tres argumentos. Su primer parámetro de tipo es el tipo de retorno, seguido de los tipos de argumentos de llamada:

```VeroScript
std::delegate<int, int> mitigate = std::delegate<int, int>();
mitigate.bind(function(int value) -> int => value / 2);
int result = mitigate.execute(10);
```

El módulo proporciona `delegate<R>`, `delegate<R, A>`, `delegate<R, A, B>` y `delegate<R, A, B, C>`. Los miembros incluyen:

| Miembro | Descripción |
| --- | --- |
| `bind(handler)` | Enlaza o reemplaza el controlador. |
| `unbind()` | Elimina el controlador actual. |
| `is_bound()` | Comprueba si hay un controlador enlazado. |
| `execute(...)` | Ejecuta el controlador; falla por aserción si no está enlazado. |
| `execute_if_bound(...)` | Ejecuta únicamente si está enlazado y devuelve si se ejecutó. |

`execute_if_bound` informa si se produjo la ejecución; no devuelve el resultado del controlador.

La ranura del controlador es privada. `unbind()` borra la referencia al controlador almacenada en el delegado; utilice `is_bound()` para inspeccionar el estado.

## Delegados multidifusión

`multicast_delegate` almacena una lista de controladores `void` y admite de cero a tres argumentos:

```VeroScript
std::multicast_delegate<int> on_score = std::multicast_delegate<int>();
on_score.add(function(int value) -> void => print(value));
on_score.broadcast(42);
```

Los miembros incluyen:

| Miembro | Descripción |
| --- | --- |
| `add(handler)` | Añade un controlador. |
| `remove(handler)` | Elimina un controlador coincidente. |
| `broadcast(...)` | Llama a todos los controladores en orden de registro. |
| `count()` | Devuelve el número de controladores como `int64` no negativo. |
| `clear()` | Elimina todos los controladores. |

La difusión toma primero una instantánea de la lista de controladores, por lo que los cambios realizados durante una difusión no alteran el conjunto de llamadas de esa difusión.

El campo `handlers` de `multicast_delegate` es público en el módulo fuente. Prefiera `add`, `remove` y `clear` cuando deban preservarse el orden de registro y la semántica de instantánea.

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/standard-library/events.md) · [de-DE](../../de-DE/standard-library/events.md) · [es-ES](events.md) · [fr-FR](../../fr-FR/standard-library/events.md) · [it-IT](../../it-IT/standard-library/events.md) · [ja-JP](../../ja-JP/standard-library/events.md) · [ko-KR](../../ko-KR/standard-library/events.md) · [pt-BR](../../pt-BR/standard-library/events.md) · [ru-RU](../../ru-RU/standard-library/events.md) · [zh-CN](../../zh-CN/standard-library/events.md) · [zh-TW](../../zh-TW/standard-library/events.md)
