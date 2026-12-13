# Модуль событий

Файл модуля: `delegate.vs`

Импортируйте его следующим образом:

```VeroScript
import "delegate.vs";
```

Используйте `std::delegate` и `std::multicast_delegate` в публичных скриптах. Их неквалифицированные написания обозначают те же типы; импорт `delegate.vs` требуется для обоих. Все члены имеют имена в нижнем регистре.

## Одноадресные делегаты

`delegate` хранит один обработчик с числом аргументов до трёх. Его первый параметр типа — это тип возвращаемого значения, за которым следуют типы аргументов вызова:

```VeroScript
std::delegate<int, int> mitigate = std::delegate<int, int>();
mitigate.bind(function(int value) -> int => value / 2);
int result = mitigate.execute(10);
```

Модуль предоставляет `delegate<R>`, `delegate<R, A>`, `delegate<R, A, B>` и `delegate<R, A, B, C>`. Члены включают:

| Член | Описание |
| --- | --- |
| `bind(handler)` | Привязывает или заменяет обработчик. |
| `unbind()` | Удаляет текущий обработчик. |
| `is_bound()` | Проверяет, привязан ли обработчик. |
| `execute(...)` | Вызывает обработчик; срабатывает утверждение (`assert`), если обработчик не привязан. |
| `execute_if_bound(...)` | Выполняет вызов только при наличии привязки и возвращает, был ли он выполнен. |

`execute_if_bound` сообщает, состоялось ли выполнение; он не возвращает результат обработчика.

Поле обработчика является закрытым. `unbind()` очищает сохранённую в делегате ссылку на обработчик; используйте `is_bound()` для проверки состояния.

## Многоадресные делегаты

`multicast_delegate` хранит список обработчиков с возвращаемым типом `void` и поддерживает от нуля до трёх аргументов:

```VeroScript
std::multicast_delegate<int> on_score = std::multicast_delegate<int>();
on_score.add(function(int value) -> void => print(value));
on_score.broadcast(42);
```

Члены включают:

| Член | Описание |
| --- | --- |
| `add(handler)` | Добавляет обработчик. |
| `remove(handler)` | Удаляет совпадающий обработчик. |
| `broadcast(...)` | Вызывает все обработчики в порядке регистрации. |
| `count()` | Возвращает количество обработчиков как неотрицательное `int64`. |
| `clear()` | Удаляет все обработчики. |

При рассылке (`broadcast`) сначала создаётся снимок списка обработчиков, поэтому изменения, внесённые во время рассылки, не влияют на набор вызовов этой рассылки.

Поле `handlers` в `multicast_delegate` является открытым в исходном модуле. Предпочитайте `add`, `remove` и `clear`, когда важно сохранить порядок регистрации и семантику снимка.

<!-- docs-navigation -->

---

[Документация пользователя](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/ru-RU/index.md)

Язык: [en-US](../../en-US/standard-library/events.md) · [de-DE](../../de-DE/standard-library/events.md) · [es-ES](../../es-ES/standard-library/events.md) · [fr-FR](../../fr-FR/standard-library/events.md) · [it-IT](../../it-IT/standard-library/events.md) · [ja-JP](../../ja-JP/standard-library/events.md) · [ko-KR](../../ko-KR/standard-library/events.md) · [pt-BR](../../pt-BR/standard-library/events.md) · [ru-RU](events.md) · [zh-CN](../../zh-CN/standard-library/events.md) · [zh-TW](../../zh-TW/standard-library/events.md)
