# 09: Конкурентность и события

Общее состояние — источник большинства сложностей в конкурентном программировании. В этом пособии значение передаётся через канал вместо разделения обычной локальной переменной, а затем используется многоадресный делегат для уведомления нескольких обработчиков.

## Шаг 1: передайте обработку значения задаче

```VeroScript
import "concurrent.vs";

void worker(channel<int> input)
{
	int value = input.recv();
	input.send(value + 1);
}

int twice(int value)
{
	return value * 2;
}

int main()
{
	channel<int> pipe = channel<int>();
	int task_id = std::concurrent::spawn(worker, pipe);

	pipe.send(41);
	std::concurrent::join_task(task_id);

	int result = pipe.recv();
	assert(result == 42);
	task<int> doubled = std::concurrent::spawn_task<int>(twice, 21);
	assert(doubled.await() == 42);
	print(result);
	return 0;
}
```

Первая программа выводит `42`.

Задача принимает и отправляет значения через `channel<int>`. `std::concurrent::spawn` принимает разрешённую скриптовую функцию, статический метод или функциональное значение и возвращает идентификатор задачи; `join_task` ожидает завершения. `spawn_task<T>` принимает те же вызываемые формы и возвращает типизированный результат через `task<T>.await()`. Аргументы вызываемого объекта и захваты лямбды должны быть передаваемыми значениями, такими как скаляры, строки или дескрипторы каналов; каждый рабочий поток выполняется в изолированной VM. `send`, `recv` и `close` — обычные видимые свободные функции, доступные через единый синтаксис вызовов-расширений VeroScript. Обычные локальные переменные не заменяют канал обмена между задачами. Поддержка вызываемых задач зависит от бэкенда выполнения; ограничения см. в справочнике по конкурентности.

Отмена является кооперативной. Выполняющийся рабочий поток может опрашивать `std::concurrent::cancel_requested()` после того, как другая часть программы вызвала `std::concurrent::cancel_task(id)`. Запрос не прерывает заблокированную операцию и не останавливает рабочий поток принудительно; `task<T>.cancel()` также закрывает канал результата этой задачи.

## Шаг 2: разошлите результат нескольким обработчикам

```VeroScript
import "delegate.vs";

int main()
{
	multicast_delegate<int> on_result = multicast_delegate<int>();
	on_result.add(function(int value) -> void => print("log={}", value));
	on_result.add(function(int value) -> void => print("double={}", value * 2));

	on_result.broadcast(21);
	print("listeners={}", on_result.count());
	return 0;
}
```

Вторая программа выводит `log=21`, `double=42` и `listeners=2` на отдельных строках.

Многоадресный делегат (`multicast_delegate`) хранит несколько обработчиков с возвратом `void`. `broadcast` вызывает их в текущем порядке регистрации, что удобно, когда один результат должен запускать несколько независимых реакций.

## Выбор механизма

- Вызов функции: вызывающий код знает функцию и требует немедленного результата.
- `delegate`: один заменяемый обработчик.
- `multicast_delegate`: уведомление нескольких обработчиков.
- `channel<T>`: обмен значениями между задачами.
- `spawn_task<T>`: вызываемая задача, возвращающая типизированный результат, который можно ожидать.
- `make_synchronized<T>`, мьютексы и семафоры: явные синхронизированные дескрипторы для передаваемого общего состояния.

Обращайте внимание на порядок ожидания. Отправитель, ожидающий получателя, в то время как получатель ждёт отправителя — самый частый сценарий взаимной блокировки (deadlock). Продумайте поток сообщений до добавления `spawn` и `join_task`.

## Упражнения

1. Измените `worker` так, чтобы он принимал два целых числа и возвращал их сумму.
2. Добавьте обработчик, который выводит значение, только если оно больше `40`.
3. Передайте строку статуса через `channel<string>` и закройте канал в функции `main`.

<a id="host-driven-coroutine-example"></a>

### Необязательное упражнение: управление сопрограммой из C++

Подготовьте новую сессию C++ с бэкендом VM, поддерживающим сопрограммы. Следуйте [настройке C++ Session](../../../../../Extensions/Language/Cpp/Resources/Docs/User/ru-RU/embedding.md#host-driven-coroutines) и сохраните этот исходный код в `pause.vs`.

```veroscript
int two_steps()
{
	yield false;
	return 42;
}
```

1. В потоке-владельце сессии вызовите `session.SetCoroutinesEnabled(true)` и убедитесь, что он вернул `true`. Вызовите `session.LoadFile("pause.vs")` и проверьте `bSuccess`. Это загрузит функцию без её вызова.
2. Объявите `VeroScript::FCoroutineHandle handle` и вызовите `session.StartCoroutine("two_steps", {}, handle)`. Ожидайте `Yielded` и логическое значение `false` из `Value.Read()` результата.
3. Вызовите `session.ResumeCoroutine(handle)` в том же потоке. Ожидайте `Completed` и целое число `42`. Сбросьте или освободите оба удерживаемых результата перед заменой программы или уничтожением сессии.

Исполняемые примеры: [`examples/concurrent_demo.vs`](../../../../../VeroScript/Resources/Scripts/examples/concurrent_demo.vs) и [`examples/delegates.vs`](../../../../../VeroScript/Resources/Scripts/examples/delegates.vs). Полные правила см. в [Конкурентности](../../../../../VeroScript/Resources/Docs/User/ru-RU/standard-library/concurrent.md) и [Событиях](../../../../../VeroScript/Resources/Docs/User/ru-RU/standard-library/events.md).

Далее: [Сборка пакетов и распространение приложения](../toolchain/10-packages-and-distribution.md).

<!-- docs-navigation -->

---

[Учебные пособия](../index.md)

Язык: [en-US](../../en-US/standard-library/09-concurrency-and-events.md) · [de-DE](../../de-DE/standard-library/09-concurrency-and-events.md) · [es-ES](../../es-ES/standard-library/09-concurrency-and-events.md) · [fr-FR](../../fr-FR/standard-library/09-concurrency-and-events.md) · [it-IT](../../it-IT/standard-library/09-concurrency-and-events.md) · [ja-JP](../../ja-JP/standard-library/09-concurrency-and-events.md) · [ko-KR](../../ko-KR/standard-library/09-concurrency-and-events.md) · [pt-BR](../../pt-BR/standard-library/09-concurrency-and-events.md) · [ru-RU](09-concurrency-and-events.md) · [zh-CN](../../zh-CN/standard-library/09-concurrency-and-events.md) · [zh-TW](../../zh-TW/standard-library/09-concurrency-and-events.md)
