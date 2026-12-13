# Funciones integradas

Consulte [Fundamentos de la biblioteca estándar](foundation.md#foundation-imports).

La separación entre las funciones integradas y los [módulos de la biblioteca estándar](index.md) es intencionada: utilice las funciones integradas para las primitivas más pequeñas en tiempo de ejecución y prefiera los módulos correspondientes para la funcionalidad de alto nivel de cadenas, archivos, rutas, concurrencia y eventos.

## Salida

| Función | Descripción |
| --- | --- |
| `print(value)` | Escribe un valor en la salida estándar. Con una cadena de formato y argumentos adicionales, usa formateo con llaves; `{{` y `}}` emiten llaves literales. |
| `printf(format, ...)` | Escribe la salida formateada con conversiones al estilo printf; su sintaxis de formato es distinta de la de `print`. |
| `eprint(value)` | Escribe un valor en el flujo de errores. |

```VeroScript
int main()
{
	int score = 97;
	print("score={}", score);
	printf("score=%03d", score);
	eprint("diagnostic");
	return 0;
}
```

Utilice las funciones `format` o `formatf` de la biblioteca estándar cuando el resultado formateado deba almacenarse en una variable. Consulte [Comportamiento de cadenas en el lenguaje](../language-basics/strings.md#formatting) y el [módulo string](string.md) para ver campos, conversiones, ancho, precisión y límites de error.

## Flujos de consola

Las funciones `std::console` las proporciona el tiempo de ejecución y no requieren una
importación. Solo existen dentro de su espacio de nombres para que su semántica de flujos y terminal interactivo
permanezca explícita:

| Función | Descripción |
| --- | --- |
| `std::console::write(value)` | Escribe un valor en la salida estándar sin añadir un salto de línea. |
| `std::console::error(value)` | Escribe un valor en el flujo de errores sin añadir un salto de línea. |
| `std::console::flush()` | Vacía la salida estándar pendiente. |
| `std::console::clear()` | Limpia la salida interactiva cuando el anfitrión lo admite; devuelve si la operación se realizó. |
| `std::console::is_interactive()` | Devuelve si tanto la entrada estándar como la salida estándar son interactivas. |

Utilice `std::console::flush()` cuando un fragmento de progreso deba ser visible antes del
siguiente salto de línea o antes de que el script ceda el control a una herramienta anfitrión. Los adaptadores de depuración
reenvían la salida estándar y la salida de errores vaciadas como eventos de salida independientes.

### Controles de terminal

| API | |
| --- | --- |
| `supports_color()`, `supports_cursor()`, `supports_clear()`, `is_output_terminal()` | Sondas de capacidad: color, cursor, borrado de pantalla/línea y terminal de salida. |
| `set_color(string foreground, string background)`, `reset_style()` | Establece primer plano/fondo; restablece el estilo. |
| `clear_line(string mode)` | Borra `all`, `before` o `after` respecto al cursor, incluida su celda actual; el cursor permanece en su sitio. |
| `move_cursor(int column, int row)`, `set_cursor_visible(bool visible)` | Mueve a `(column, row)` basado en cero; muestra u oculta el cursor. |
| `width()`, `height()` | Columnas/filas visibles; `0` cuando se desconoce. |

Los controles devuelven `bool`: `false` significa no compatible o fallido. La salida redirigida nunca recibe secuencias de escape de terminal automáticas. No es necesario que la entrada sea interactiva para los controles de salida. `clear()` limpia la pantalla visible y se mueve a su origen; no elimina el historial de desplazamiento. Las coordenadas deben ser enteros en `0..32766`; las posiciones fuera de una ventana visible conocida devuelven `false`. Los tipos, nombres de color y modos de línea no válidos son errores, incluso en un flujo simple. Todas las mutaciones requieren permiso de salida de consola; las consultas son de solo lectura.

Los colores son `black`, `red`, `green`, `yellow`, `blue`, `magenta`, `cyan`, `white`, sus variantes `bright_` y `default`. Proporcione tanto primer plano como fondo. En el límite exterior de ejecución, el estilo modificado y la visibilidad del cursor se restauran incluso después de errores, cancelación o agotamiento de instrucciones. La restauración es de máximo esfuerzo cuando falla la propia salida. Los anfitriones POSIX y personalizados restauran el estilo predeterminado y un cursor visible. La VM de Windows y los tres destinos AOT restauran el estado nativo original.

Los receptores incrustados de registro/interfaz de usuario no exponen controles de terminal por defecto. Los anfitriones de C++ pueden sobrescribir `QueryConsole`/`ExecuteConsole`; las opciones de sesión de la ABI de C y las opciones de C#/Python ofrecen devoluciones de llamada equivalentes de consulta/control. Las devoluciones de llamada opcionales de texto exacto reciben el texto de `write()` de inmediato sin salto de línea añadido. Mantenga vivas las devoluciones de llamada hasta la eliminación de la sesión; las devoluciones de llamada de trabajadores pueden ejecutarse de forma concurrente. Los receptores de captura móviles y de navegador permanecen simples por defecto. Consulte `console_demo.vs` en los ejemplos.

```VeroScript
if (std::console::supports_color())
{
	std::console::set_color("bright_green", "default");
}
std::console::write("Ready\n");
std::console::flush();
std::console::reset_style();
```

<a id="conversions"></a>

## Conversiones

| Función | Descripción |
| --- | --- |
| `to_int(value)` | Convierte a `int`. Los valores de punto flotante se truncan hacia cero; los valores fuera de rango y no finitos son errores. |
| `to_double(value)` | Convierte a `double`. |
| `to_float(value)` | Convierte a `float`; el resultado se almacena como binary32. |
| `to_unsigned(value)` | Convierte a `unsigned int`, rechazando valores negativos, fuera de rango y no válidos. Los valores de punto flotante se truncan hacia cero. |
| `to_int64(value)` | Convierte a `int64` con comprobación de rango. |
| `to_uint64(value)` | Convierte a `uint64` con comprobación de rango. |
| `to_string(value)` | Convierte un valor a cadena. |
| `to_wstring(value)` | Convierte explícitamente un valor `string` o `wstring` a una cadena ancha. |

```VeroScript
int main()
{
	int count = to_int(12.75);
	double ratio = to_double(3);
	unsigned int flags = to_unsigned(true);
	string text = to_string(count);
	wstring wide = to_wstring(text);
	print("count={}, ratio={}, flags={}", count, ratio, flags);
	print(wide);
	return 0;
}
```

Las funciones de conversión no analizan texto arbitrario como números. Utilice `std::io::read_int` o `std::io::read_double` para entrada numérica; para texto de archivos o protocolos, defina explícitamente las reglas de análisis en el script.

## Auxiliares numéricos y de colecciones

| Función | Descripción |
| --- | --- |
| `abs(value)` | Devuelve el valor absoluto de un valor numérico. |
| `min(a, b)` | Devuelve el menor de dos valores numéricos. |
| `max(a, b)` | Devuelve el mayor de dos valores numéricos. |
| `len(value)` | Devuelve el recuento de elementos de una cadena, arreglo o contenedor estándar. Para un multiconjunto, devuelve el número total de apariciones. |
| `range(int64 count)` | Acepta un recuento `int64` y devuelve un `array<int>` que contiene de `0` a `count - 1`. Un recuento negativo produce un arreglo vacío; un recuento mayor que `1000000` es un error en tiempo de ejecución. |

```VeroScript
int main()
{
	array<int> values = range(4);
	print("size={}", len(values));
	print("low={}, high={}, distance={}", min(-2, 5), max(-2, 5), abs(-9));
	return 0;
}
```

`len(value)` devuelve un `int64` no negativo (de `0` a `9223372036854775807`). Los valores nulos, tipos no admitidos y longitudes no representables notifican un error en tiempo de ejecución. Las consultas existentes de `size`, `capacity` y recuento de elementos de contenedores también devuelven `int64`. Utilice `int64` para longitudes e índices lineales. Asignar un resultado a `int` realiza la conversión numérica comprobada ordinaria y falla si el valor no cabe; un tipo más ancho no elimina los límites de asignación nativa ni de contenedores del backend.

## Entorno, tiempo y flujo de control

| Función | Descripción |
| --- | --- |
| `std::environment::getenv(name)` | Lee una variable de entorno del proceso anfitrión; una variable ausente devuelve una cadena vacía. El nombre no debe estar vacío. |
| `std::environment::setenv(name, value)` | `setenv(name, "")` almacena un valor vacío existente. Utilice `unsetenv` para eliminar; eliminar una variable ausente tiene éxito. `try_getenv` distingue ausente de vacío. Los nombres deben ser no vacíos, sin `=` ni NUL; los valores no deben contener NUL. Los nombres de entorno de Windows conservan la semántica sin distinción entre mayúsculas y minúsculas de la plataforma; los nombres POSIX siguen distinguiendo mayúsculas de minúsculas. |
| `std::chrono::now()` | Devuelve el número de segundos, como `double`, desde la época Unix según el reloj del sistema. |
| `std::chrono::steady_now()` | Devuelve un valor de reloj monótono en segundos. Utilice diferencias entre lecturas para mediciones de tiempo transcurrido; no es una marca temporal de reloj de pared. |
| `std::this_thread::sleep(milliseconds)` | Suspende el hilo de script actual durante el número especificado de milisegundos. El argumento debe ser no negativo. |
| `assert(condition[, message])` | Requiere una condición `bool` y un mensaje `string` opcional. Una condición `false` notifica un error en tiempo de ejecución; una condición `true` no produce salida. |
| `exit(code)` | Solicita la terminación del script con el código de salida entero especificado. |

```VeroScript
int main()
{
	std::environment::setenv("VERO_MODE", "docs");
	print(std::environment::getenv("VERO_MODE"));

	double started = std::chrono::steady_now();
	std::this_thread::sleep(1);
	assert(std::chrono::steady_now() >= started);
	exit(0);
	return 0;
}
```

`assert` acepta uno o dos argumentos. El primer argumento debe ser `bool`; cuando
está presente, el segundo argumento debe ser `string`. En caso de fallo, un mensaje no vacío
se incluye en el diagnóstico. Un mensaje vacío utiliza el diagnóstico de aserción
predeterminado. El fallo es un error en tiempo de ejecución, no una excepción de script, por lo que no es
capturado por `catch (...)` ni por otro controlador tipado.

Las variables de entorno pertenecen al proceso anfitrión. Que un cambio afecte a la lógica posterior del anfitrión depende de la plataforma anfitrión y del modo de incrustación.

## Entrada estándar

| Función | Descripción |
| --- | --- |
| `std::io::read_token()` | Lee el siguiente token delimitado por espacios en blanco desde la entrada estándar. |
| `std::io::read_string()` | Lee el siguiente token de cadena. |
| `std::io::read_int()` | Lee y analiza el siguiente token entero. |
| `std::io::read_double()` | Lee y analiza el siguiente token de punto flotante. |
| `std::io::read_bool()` | Lee y analiza `true` o `false`. |

El fin de entrada o un token no válido produce un diagnóstico. Estas funciones están pensadas para entrada simple de línea de comandos; los protocolos de entrada más complejos corresponden al anfitrión o a las API orientadas a archivos de la biblioteca estándar.

## Nombres exclusivos de implementación

Los nombres que comienzan por `__` (por ejemplo, `__read_file` y `__format`) están reservados para el compilador, el tiempo de ejecución y la implementación de la biblioteca estándar. Los módulos de script ordinarios no pueden llamarlos; utilice las funciones públicas listadas en la [referencia de la biblioteca estándar](index.md).

- [Fundamentos de la biblioteca estándar](foundation.md)

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/standard-library/builtins.md) · [de-DE](../../de-DE/standard-library/builtins.md) · [es-ES](builtins.md) · [fr-FR](../../fr-FR/standard-library/builtins.md) · [it-IT](../../it-IT/standard-library/builtins.md) · [ja-JP](../../ja-JP/standard-library/builtins.md) · [ko-KR](../../ko-KR/standard-library/builtins.md) · [pt-BR](../../pt-BR/standard-library/builtins.md) · [ru-RU](../../ru-RU/standard-library/builtins.md) · [zh-CN](../../zh-CN/standard-library/builtins.md) · [zh-TW](../../zh-TW/standard-library/builtins.md)
