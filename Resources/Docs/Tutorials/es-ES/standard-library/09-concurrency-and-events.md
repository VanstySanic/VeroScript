# 09: Concurrencia y eventos

El estado compartido es el punto donde la concurrencia se vuelve difícil. Este tutorial envía un valor a través de un canal en lugar de compartir una variable local ordinaria, y después usa un delegado multidifusión (`multicast_delegate`) para notificar a varios manejadores.

## Paso 1: dejar que una tarea procese un valor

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

El primer programa imprime `42`.

La tarea recibe y envía valores mediante `channel<int>`. `std::concurrent::spawn` acepta una función de script resuelta, un método estático o un valor de función y devuelve un ID de tarea; `join_task` espera a que finalice. `spawn_task<T>` acepta las mismas formas invocables y devuelve un resultado tipado a través de `task<T>.await()`. Los argumentos de invocables y capturas de lambdas deben ser valores transferibles como escalares, cadenas o identificadores de canal; cada worker se ejecuta en una VM aislada. `send`, `recv` y `close` son funciones libres visibles ordinarias expuestas mediante la sintaxis uniforme de llamada de extensión de VeroScript. Las variables locales ordinarias no sustituyen a un canal de comunicación entre tareas. El soporte de tareas invocables depende del backend de ejecución; consulta la referencia de concurrencia para conocer sus límites.

La cancelación es cooperativa. Un worker en ejecución puede consultar `std::concurrent::cancel_requested()` después de que otra parte del programa llame a `std::concurrent::cancel_task(id)`. La solicitud no interrumpe una operación bloqueada ni fuerza la detención del worker; `task<T>.cancel()` también cierra el canal de resultado de esa tarea.

## Paso 2: difundir un resultado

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

El segundo programa imprime `log=21`, `double=42` y `listeners=2` en líneas separadas.

Un delegado multidifusión almacena varios manejadores `void`. `broadcast` los invoca en su orden actual de registro, lo cual resulta útil cuando un resultado debe desencadenar varias respuestas independientes.

## Elegir un mecanismo

- Una llamada a función: el llamador conoce la función y necesita un resultado inmediato.
- `delegate`: un único manejador sustituible.
- `multicast_delegate`: notificación para múltiples manejadores.
- `channel<T>`: intercambio de valores entre tareas.
- `spawn_task<T>`: tarea invocable que produce un resultado tipado que puedes esperar con `await`.
- `make_synchronized<T>`, mutexes y semáforos: identificadores sincronizados explícitos para estado compartido transferible.

Presta atención al orden de espera. Un emisor esperando a un receptor mientras el receptor espera al emisor es el patrón de interbloqueo (*deadlock*) más frecuente. Diseña el flujo de mensajes antes de añadir `spawn` y `join_task`.

## Ejercicios

1. Modifica `worker` para recibir dos enteros y devolver su suma.
2. Añade un manejador que solo imprima cuando el resultado sea mayor que `40`.
3. Envía una cadena de estado a través de `channel<string>` y cierra el canal en la función principal.

<a id="host-driven-coroutine-example"></a>

### Ejercicio opcional: controlar una corrutina desde C++

Prepara una `Session` de C++ nueva con un backend de VM que admita corrutinas. Sigue la [configuración de Session en C++](../../../../../Extensions/Language/Cpp/Resources/Docs/User/es-ES/embedding.md#host-driven-coroutines) y guarda este código fuente en `pause.vs`.

```veroscript
int two_steps()
{
	yield false;
	return 42;
}
```

1. En el hilo propietario de `Session`, llama a `session.SetCoroutinesEnabled(true)` y comprueba que devuelve `true`. Llama a `session.LoadFile("pause.vs")` y comprueba `bSuccess`. Esto carga la función sin ejecutarla.
2. Declara `VeroScript::FCoroutineHandle handle` y llama a `session.StartCoroutine("two_steps", {}, handle)`. Espera `Yielded` y el booleano `false` en `Value.Read()` del resultado.
3. Llama a `session.ResumeCoroutine(handle)` en el mismo hilo. Espera `Completed` y el entero `42`. Restablece o libera ambos resultados retenidos antes de reemplazar el programa o destruir la `Session`.

Ejemplos ejecutables: [`examples/concurrent_demo.vs`](../../../../../VeroScript/Resources/Scripts/examples/concurrent_demo.vs) y [`examples/delegates.vs`](../../../../../VeroScript/Resources/Scripts/examples/delegates.vs). Consulta [Concurrencia](../../../../../VeroScript/Resources/Docs/User/es-ES/standard-library/concurrent.md) y [Eventos](../../../../../VeroScript/Resources/Docs/User/es-ES/standard-library/events.md) para ver todas las reglas.

Siguiente: [Compilar paquetes y distribuir una aplicación](../toolchain/10-packages-and-distribution.md).

<!-- docs-navigation -->

---

[Tutoriales](../index.md)

Idioma: [en-US](../../en-US/standard-library/09-concurrency-and-events.md) · [de-DE](../../de-DE/standard-library/09-concurrency-and-events.md) · [es-ES](09-concurrency-and-events.md) · [fr-FR](../../fr-FR/standard-library/09-concurrency-and-events.md) · [it-IT](../../it-IT/standard-library/09-concurrency-and-events.md) · [ja-JP](../../ja-JP/standard-library/09-concurrency-and-events.md) · [ko-KR](../../ko-KR/standard-library/09-concurrency-and-events.md) · [pt-BR](../../pt-BR/standard-library/09-concurrency-and-events.md) · [ru-RU](../../ru-RU/standard-library/09-concurrency-and-events.md) · [zh-CN](../../zh-CN/standard-library/09-concurrency-and-events.md) · [zh-TW](../../zh-TW/standard-library/09-concurrency-and-events.md)
