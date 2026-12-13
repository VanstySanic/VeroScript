# Módulo de concurrencia

Archivo de módulo: `concurrent.vs`

Impórtelo con:

```VeroScript
import "concurrent.vs";
```

## Canales

`channel<T>` es un contenedor compartido que se utiliza para la comunicación entre tareas. La biblioteca estándar expone operaciones genéricas para cada tipo de elemento de canal transferible:

| Función | Descripción |
| --- | --- |
| `std::concurrent::channel_send<T>(channel<T> ch, T value)` | Envía un valor a un canal. |
| `std::concurrent::channel_recv<T>(channel<T> ch)` | Recibe un valor de un canal. |
| `std::concurrent::channel_close<T>(channel<T> ch)` | Cierra un canal. |
| `std::concurrent::make_channel<T>(int64 capacity = 0)` | Crea un canal sin límite (`0`) o un canal acotado. |
| `ch.try_send(value)` / `ch.send_for(value, timeout_ms)` | Envía sin bloquear o con un tiempo de espera; devuelve `false` cuando no puede enviar. |
| `ch.try_recv()` / `ch.recv_for(timeout_ms)` | Devuelve `optional<T>`; vacío significa vacío, tiempo de espera agotado o cerrado. |
| `ch.pending()` / `ch.capacity()` / `ch.is_closed()` | La profundidad de cola y la capacidad devuelven `int64` no negativo (`0` de capacidad es sin límite); el estado cerrado devuelve `bool`. |

Las formas más breves `send`, `recv` y `close` admiten tanto llamadas de espacio de nombres como sintaxis de extensión: `ch.send(value)`, `ch.recv()` y `ch.close()`. `T` puede ser cualquier escalar compatible con canales (anchos de enteros con signo/sin signo, `float`, `double`, `bool`, `string` o `wstring`) u otro `channel<U>`. Los canales anidados pasan de forma segura capacidades sincronizadas entre trabajadores aislados sin compartir objetos mutables ordinarios. Recibir desde un canal abierto puede esperar; no continúe operaciones que requieran un envío o recepción válidos tras cerrar un canal.

Los valores de canal utilizan semántica de identificador compartido.

## Tareas aisladas

<a id="task-initialization"></a>

Durante el código `--eval` de nivel superior y durante la inicialización global de una VM trabajadora, `spawn` y `spawn_task<T>` notifican un diagnóstico antes de iniciar otro hilo. Esto se aplica a destinos con nombre e invocables, incluidos los lanzamientos realizados desde funciones llamadas por un inicializador. Los trabajadores siguen inicializando sus propias variables globales. Lance tareas desde `main` o código que este llame después de la inicialización para evitar reentrar en un inicializador global dentro de un trabajador.

`std::concurrent::spawn` inicia una tarea aislada y devuelve un ID de tarea. El punto de entrada del trabajador debe coincidir con el tipo del canal:

```VeroScript
import "concurrent.vs";

void worker(channel<int> ch)
{
	int value = ch.recv();
	ch.send(value + 1);
}

int main()
{
	channel<int> ch = channel<int>();
	int task_id = std::concurrent::spawn("worker", ch);
	ch.send(41);
	std::concurrent::join_task(task_id);
	int result = ch.recv();
	print(result);
	return 0;
}
```

`std::concurrent::join_task` espera a que finalice una tarea. Las tareas deben intercambiar valores compatibles a través de canales en lugar de compartir directamente variables locales de script ordinarias.

`std::concurrent::spawn<T>` acepta cualquier `channel<T>` compatible cuando el trabajador con nombre tiene exactamente la firma de entrada coincidente:

```text
int std::concurrent::spawn<T>(string name, channel<T> ch);
```

## Resultados tipados de tareas

`std::concurrent::spawn_task<T>` devuelve un `task<T>` para trabajadores que publican un resultado a través de un canal de resultados:

```VeroScript
import "concurrent.vs";

void compute(channel<int> output)
{
	output.send(42);
}

int main()
{
	std::task<int> result = std::concurrent::spawn_task<int>("compute");
	int value = result.await();
	print(value);
	return 0;
}
```

Una entrada de cadena nombra un trabajador con la firma exacta `void compute(channel<T> output)`. Envíe exactamente un resultado antes de regresar. Los resultados faltantes o adicionales son errores tras la finalización; un trabajador bloqueado antes de finalizar sigue necesitando cancelación cooperativa.

`task<T>` proporciona estos miembros para cada tipo de canal transferible compatible:

| Miembro | Descripción |
| --- | --- |
| `valid()` | Comprueba si la tarea sigue activa. |
| `done()` | Comprueba la finalización sin esperar. |
| `await()` | Espera a la tarea, recibe un resultado y la marca como inactiva. |
| `await_for(timeout_ms)` | Solo un tiempo de espera de finalización agotado devuelve un opcional vacío y mantiene la tarea activa. La finalización debe proporcionar exactamente un resultado; un fallo es un error. |
| `cancel()` | Cancela cooperativamente la tarea y cierra su canal de resultados. La VM retiene al trabajador hasta que salga. |

La cancelación cooperativa no termina ni desconecta forzosamente un hilo. Un trabajador usado con `std::concurrent::spawn_task<T>` debe observar el cierre del canal y salir; el desmontaje de la VM/sesión espera a los trabajadores que ignoran la cancelación para que los ciclos de vida de las devoluciones de llamada del anfitrión permanezcan seguros.

`task_group<T>` agrupa tareas homogéneas y proporciona `add`, `await_all` y
`cancel_all`. Los auxiliares libres equivalentes son `std::concurrent::when_all` y
`std::concurrent::cancel_all`.

La ejecución ordinaria de la VM utiliza una VM trabajadora aislada por tarea. No hace que una
sesión ni objetos arbitrarios de script sean mutables de forma concurrente. Los canales aceptan
intencionadamente solo valores escalares transferibles e identificadores de canal. El backend AOT de C++ preserva la
API pública utilizando hilos nativos y canales sincronizados.

## Entradas de tareas invocables

Después de importar `concurrent.vs`, una función de script resuelta, un método estático o un
valor de función (incluida una lambda) puede pasarse directamente a `std::concurrent::spawn` o
`std::concurrent::spawn_task<T>`. Los argumentos pueden tener tipos diferentes y se evalúan una vez,
de izquierda a derecha. Los parámetros fijos del invocable y el resultado `T` deben coincidir
exactamente tras la conversión normal de argumentos. `std::concurrent::spawn` requiere un resultado `void`;
`std::concurrent::spawn_task<T>` requiere un resultado `T` transferible.

```VeroScript
import "concurrent.vs";

int twice(int value)
{
	return value * 2;
}

int main()
{
	std::task<int> work = std::concurrent::spawn_task<int>(twice, 21);
	int factor = 3;
	std::task<int> captured = std::concurrent::spawn_task<int>(
		[factor](int value) -> int => value * factor, 7);
	print(work.await());
	print(captured.await());
	return 0;
}
```

Los argumentos y capturas de lambdas pueden ser escalares transferibles, cadenas o identificadores de
canal. Las capturas por referencia y de `this`, los métodos de instancia, los objetos mutables,
los arreglos, los parámetros `ref` y los retornos por referencia no pueden cruzar el límite del trabajador.
El trabajador recibe una VM aislada y una instantánea de entrada. `await()` sigue siendo una
espera bloqueante; no es una palabra clave `async` del lenguaje. Un trabajador invocable puede
sondear `std::concurrent::cancel_requested()` después de `std::concurrent::cancel_task(id)` o `task<T>.cancel()`.
La cancelación nunca detiene forzosamente al trabajador. Los transpiladores AOT de C++, Python y C#
rechazan actualmente las entradas invocables en tiempo de compilación; las entradas de cadena
siguen estando disponibles según la compatibilidad existente de cada backend.

## Capacidades de sincronización

`std::concurrent::mutex` y `std::concurrent::counting_semaphore` son alias explícitos
de identificadores de canales sincronizados. Por tanto, pueden enviarse a través de un
canal anidado y utilizarse por múltiples VM trabajadoras aisladas.

| Función | Descripción |
| --- | --- |
| `std::concurrent::make_mutex()` | Crea un mutex desbloqueado y no recursivo. |
| `std::concurrent::mutex_lock`, `std::concurrent::mutex_try_lock`, `std::concurrent::mutex_lock_for`, `std::concurrent::mutex_unlock` | Adquiere o libera un mutex. Un doble desbloqueo es un error en tiempo de ejecución. |
| `std::concurrent::make_semaphore(initial, maximum)` | Crea un semáforo contador acotado. |
| `std::concurrent::semaphore_acquire`, `std::concurrent::semaphore_try_acquire`, `std::concurrent::semaphore_acquire_for` | Adquiere un permiso. |
| `std::concurrent::semaphore_release(value)` | Libera un permiso; superar el máximo es un error en tiempo de ejecución. |

Para estado transferible compartido, `std::concurrent::make_synchronized<T>(initial)` crea una celda de canal
de capacidad uno. `std::concurrent::synchronized_load`, `std::concurrent::synchronized_store`,
`std::concurrent::synchronized_exchange` y `std::concurrent::synchronized_fetch_add` realizan operaciones
serializadas sobre ella. Son operaciones portables basadas en bloqueos; no afirman ofrecer
las garantías sin bloqueos de un `atomic<T>` de hardware.

## Solicitudes de cancelación de tareas

`std::concurrent::cancel_task(int id)` solicita la cancelación cooperativa de un ID de tarea válido sin consumirlo; `std::concurrent::join_task(id)` puede seguir esperando después. Un ID no válido es un error en tiempo de ejecución. `std::concurrent::cancel_requested()` es `true` dentro de ese trabajador tras la solicitud y `false` fuera de un trabajador. Un trabajador debe sondearlo alrededor de esperas acotadas; no interrumpe una operación bloqueada ni termina el hilo. `task<T>.cancel()` también cierra su canal de resultados.

`pending(ch)`, `capacity(ch)` y `task_group<T>.size()` devuelven `int64` no negativo. `std::concurrent::make_channel<T>` acepta una capacidad `int64`: `0` es sin límite y los valores positivos seleccionan un canal acotado. Las capacidades negativas o no representables son errores; la asignación real sigue sujeta a los límites del anfitrión. Los ID de tarea conservan el tipo `int`.

- [Fundamentos de la biblioteca estándar](foundation.md)

<a id="concurrency-aot-boundary"></a>

Límite de AOT independiente: `task<T>`, `task_group`, `when_all` y `mutex`/`semaphore`/`synchronized` ahora requieren identidad de capacidad de Core, propiedad y comprobaciones de consumo, incluido `spawn_task` con una entrada de cadena. AOT independiente de C++/Python/C# rechaza estas operaciones antes de generar salida; ejecútelas mediante Core VM/Mixed/JIT. Las rutas existentes ordinarias de canal, `spawn` con cadena y `join` siguen estando disponibles en C++/Python.

Cuando una VM Core propietaria finaliza, interrumpe las esperas en canales Core de sus trabajadores propios antes de esperarlos. El cierre existente de canales pasados como argumento directo sigue aplicándose; la notificación de apagado no cierra otros canales. La cancelación explícita sigue siendo cooperativa, los trabajadores desconectados permanecen independientes y las devoluciones de llamada bloqueantes del anfitrión requieren cooperación del anfitrión.

<a id="host-driven-coroutines"></a>

## Suspensión de una corrutina controlada por el anfitrión

En una sesión de C++ con corrutinas habilitadas, `yield;` suspende la invocación sin valor y `yield expression;` la suspende con el valor evaluado. `await taskExpression` evalúa un `task<T>` de `concurrent.vs` una sola vez. Si la tarea sigue pendiente, el control regresa al anfitrión. Tras la reanudación, `await` produce su resultado. El método ordinario `task.await()` espera de forma síncrona. Utilice un anfitrión reanudable. Los inicializadores globales, de campos y estáticos locales, los constructores, destructores, bloques `finally` y funciones `constexpr` no pueden suspenderse.

[Configuración de sesión de C++](../../../../../../Extensions/Language/Cpp/Resources/Docs/User/es-ES/embedding.md#host-driven-coroutines)

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/standard-library/concurrent.md) · [de-DE](../../de-DE/standard-library/concurrent.md) · [es-ES](concurrent.md) · [fr-FR](../../fr-FR/standard-library/concurrent.md) · [it-IT](../../it-IT/standard-library/concurrent.md) · [ja-JP](../../ja-JP/standard-library/concurrent.md) · [ko-KR](../../ko-KR/standard-library/concurrent.md) · [pt-BR](../../pt-BR/standard-library/concurrent.md) · [ru-RU](../../ru-RU/standard-library/concurrent.md) · [zh-CN](../../zh-CN/standard-library/concurrent.md) · [zh-TW](../../zh-TW/standard-library/concurrent.md)
