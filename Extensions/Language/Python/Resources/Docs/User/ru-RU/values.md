# Значения и контейнеры Python

`Value` — это граница Python для явно типизированного значения VeroScript. Используйте
его, когда API скрипта требует фиксированной числовой разрядности, контейнерного типа,
изменяемого ссылочного аргумента, дескриптора объекта или значения, которое не должно
выводиться из типа времени выполнения Python.

Каждый объект `Value` владеет своим нативным дескриптором. Операции сеанса и
удерживаемые вызываемые объекты также зависят от времени жизни сеанса. Владеющие
значения объектов хоста и их протоколы остаются пригодными для использования после
закрытия исходного сеанса; см. [привязки хоста](host-bindings.md).

## Скаляры

```Python
from veroscript import Value

count = Value(4, "int32")
count.value = 5
assert count.value == 5

wide = Value(2.5, "double")
text = Value("hello", "string")
```

Свойства `kind`, `type_name` и `value` предоставляют текущее представление значения.
Используйте `clone()`, чтобы получить ещё один владеющий дескриптор `Value`. Он следует
семантике клонирования среды выполнения и не гарантирует глубокого копирования.
Числовые типы, такие как `int8`, `uint16`, `int64`, `float` и `double`, остаются
различными на границе Interop.

`Value(None)` создаёт значение `null` VeroScript, а присваивание `None` значению, чей
объявленный тип не допускает `null`, вызывает `TypeError`. Значение `null` не
эквивалентно недопустимому или пустому дескриптору.

## Типизированные контейнеры

Фабрики контейнеров требуют указания типов элементов или ключей/значений. Это делает
пустые контейнеры однозначными и исключает угадывание типов на стороне Python:

```Python
numbers = Value.array("int", [1, 2, 3])
lookup = Value.map("string", "int", {"one": 1})
ordered = Value.map("string", "int", {"first": 1}, ordered=True)
unique = Value.set("int", [1, 1, 2])
pending = Value.queue("string", ["a"])
urgent = Value.priority_queue("int", [3, 1, 2])
history = Value.stack("int", [1, 2])
window = Value.deque("double", [1.0, 2.0])
channel = Value.channel("int")
```

Поддерживаются фабрики `array`, `map`, `set`, `queue`, `priority_queue`, `stack`,
`deque` и `channel`. `len`, итерация, индексация, `get`, `contains`, `keys`, `values` и
`items` обеспечивают поведение контейнера Python только для чтения. Обычные фабрики
`map` и `set` используют семантику уникальных ключей и уникальных элементов;
используйте среду выполнения VeroScript или привязку хоста, когда требуются
мультиотображение или мультимножество. `to_python()` преобразует значение в обычные
данные Python там, где тип поддерживает такое преобразование.

Итерация по отображениям и множествам возвращает владеющие снимки. Скаляры становятся
обычными значениями Python; остальные элементы имеют независимые владеющие дескрипторы
`Value`. Порядок обычного отображения или множества не специфицирован; упорядоченное
отображение сохраняет порядок первой вставки. Текущая поверхность значений Python
намеренно не предоставляет сквозного изменения элементов контейнера; изменяйте их через
функцию VeroScript или обратный вызов хоста.

Каналы используют `send(value)`, `try_send(value)`, `send_for(value, timeout_ms)`,
`receive()`, `try_receive()`, `receive_for(timeout_ms)` и `close_channel()`.
`try_send` и `send_for` возвращают `bool`; неблокирующий и ограниченный по времени
методы приёма возвращают значение или `None`. `count` сообщает текущее число ожидающих
элементов, `channel_capacity` сообщает настроенную ёмкость, а `channel_closed` сообщает,
закрыт ли канал. Блокирующий приём освобождает GIL. Тип элемента должен поддерживаться
контрактом канала среды выполнения.

## Изменяемые ссылки

Объявите параметр хоста с помощью `HostParameter`:

```Python
from veroscript import HostParameter, Session, Value

with Session() as session:
	session.register_function(
		"bump",
		lambda value: setattr(value, "value", value.value + 1),
		parameters=(HostParameter("int", by_ref=True),),
	)
	session.load_source("int main() { int x = 4; bump(x); print(x); return 0; }", "ref.vs")
	value = Value(4, "int32")
	session.call("bump", value)
	assert value.value == 5
```

`by_ref=True` помечает изменяемую ссылку скрипта; `const_ref=True` помечает ссылку
только для чтения. Параметр не может задавать оба флага одновременно. Обратная запись
по ссылке следует контракту базовой среды выполнения и не выполняется после неудачного
вызова или явного выхода.

## Объекты и вызываемые объекты

`Session.construct` возвращает `Value`, содержащее объект скрипта или хоста.
`get_field`, `set_field` и `call_method` работают с этим значением. Функциональное
значение скрипта можно удерживать, пока его владеющий сеанс остаётся открытым:

```Python
from veroscript import Session

with Session() as session:
	session.load_source("""
int add(int left, int right) { return left + right; }
function(int, int)->int make_callback() { return add; }
void main() {}
""", "callback.vs")
	function_value = session.call("make_callback")
	with session.retain_callable(function_value) as callback:
		result = callback(20, 22)
		assert result == 42
```

Удерживаемые вызываемые объекты предоставляют `closed` и `is_valid`, чтобы хост мог
отличить явно закрытую обёртку от вызываемого объекта, чья скриптовая цель больше не
действительна. По умолчанию они привязаны к потоку-создателю. `weak_this=True`
позволяет не удерживать получатель, когда вызываемый объект является методом, но тогда
вызывающий код должен обрабатывать истёкший получатель согласно результату среды
выполнения.

## Время жизни и ошибки

Экземпляры `Value` владеют своими нативными дескрипторами значений, которые
освобождаются при уничтожении объектов Python. Менеджер контекста доступен для сеансов
и удерживаемых вызываемых объектов; у `Value` нет отдельного публичного метода
`close()`. Значение, возвращённое операцией сеанса, принадлежит вызывающему коду.
`TypeMismatchError` указывает, что значение Python или объявленный тип не соответствуют
контракту значений VeroScript.

Владеющие значения хоста Python удерживают свои обратные вызовы клонирования/равенства/хеширования, пока остаются живыми, даже если обратные вызовы образуют цикл ссылок или исходный сеанс закрыт. Автоматическая очистка сеанса в его потоке-создателе сохраняет эти живые протоколы. Используйте менеджер контекста сеанса для детерминированной очистки; закрывайте сеанс в его потоке-создателе до передачи итогового значения другому потоку.

`count`, `channel_capacity` и `channel_closed` — это свойства только для чтения без скобок. Следующий полный пример завершается успешно без вывода.

```Python
from veroscript import Value

channel = Value.channel("int", 1)
assert channel.channel_capacity == 1 and not channel.channel_closed
assert channel.try_send(42)
assert channel.count == 1
assert channel.receive() == 42
channel.close_channel()
assert channel.channel_closed
```

## Точная арифметика

`RuntimeCapabilities.NUMERICS` указывает на поддержку `bigint`/`rational` ядра Core.
Эти значения остаются непрозрачными экземплярами `Value` с `kind == "host_object"`;
`NumericKind(value.numeric_kind)` проверяет `BIGINT`, `RATIONAL` или `NONE`. Они
передаются скриптам и обратным вызовам хоста как `Value`, без автоматического
преобразования в целые числа или числа с плавающей запятой Python.

`session.numerics.bigint(text)`, `rational(text)` и `parse(text, NumericKind.BIGINT)`
разбирают явный текст. `to_text(value)` возвращает канонический текст.
`convert(value, type_name, exact_float=False)` возвращает `Value`, сохраняющее
запрошенный тип фиксированного целого, `float` или `double`; переполнение и неточное
преобразование при `exact_float=True` вызывают ошибку.

```Python
from veroscript import Backend, NumericKind, Session

with Session(backend=Backend.VM) as session:
	numerics = session.numerics
	integer = numerics.bigint("18446744073709551615")
	assert integer.numeric_kind == NumericKind.BIGINT
	assert numerics.convert(integer, "uint64").value == 18446744073709551615
	assert numerics.to_text(numerics.rational("6/18")) == "1/3"
```

`Session.set_numeric_limits` принимает именованные аргументы `max_value_bits`,
`max_input_bytes`, `max_output_bytes`, `max_scratch_bytes` и `max_work_units`. Ноль
выбирает конечные значения Core по умолчанию. Эти бюджеты операций не ограничивают
общую память процесса. Числовые операции сеанса требуют простаивающего сеанса в его
потоке-создателе. Внутри обратного вызова хоста используйте `current_numerics()` для
заимствованного активного контекста; его методы завершаются ошибкой вне активного
обратного вызова. Нативные числовые операции освобождают GIL. Автономный вывод Python
AOT не поддерживает `bigint`/`rational`.

## Модулезависимое владение значениями

См. [Interop SDK — Модулезависимое владение значениями](../../../../../../../VeroScriptInterop/Resources/Docs/User/ru-RU/index.md#value-domain-confinement).

<!-- docs-navigation -->

---

[Документация пользователя](index.md) · [VeroScript](../../../../../../../Resources/Docs/User/ru-RU/index.md)

Язык: [en-US](../en-US/values.md) · [de-DE](../de-DE/values.md) · [es-ES](../es-ES/values.md) · [fr-FR](../fr-FR/values.md) · [it-IT](../it-IT/values.md) · [ja-JP](../ja-JP/values.md) · [ko-KR](../ko-KR/values.md) · [pt-BR](../pt-BR/values.md) · [ru-RU](values.md) · [zh-CN](../zh-CN/values.md) · [zh-TW](../zh-TW/values.md)
