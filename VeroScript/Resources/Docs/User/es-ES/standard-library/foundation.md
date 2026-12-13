# Fundamentos de la biblioteca estándar

<a id="foundation-imports"></a>

Importe `core.vs` o los módulos individuales para cadenas, E/S, rutas, agregados numéricos y concurrencia. `std::io::read_*` requiere `io.vs`; las funciones de entorno, reloj y consola siguen siendo proporcionadas por el tiempo de ejecución. Los nombres calificados no sustituyen a las importaciones.

El análisis acepta enteros primitivos de ancho fijo, `float`, `double` y `bool`, incluidos los alias. Recorta los espacios en blanco ASCII exteriores y exige coincidencia con toda la cadena. Solo se permite un signo; los valores sin signo rechazan el signo menos, incluido `-0`. Una base explícita (solo enteros, `2..36`) no elimina prefijos. Los flotantes decimales rechazan `NaN`, `Infinity`, texto hexadecimal y valores fuera de rango. `bool` acepta únicamente `true`/`false`. Un fallo normal de análisis hace que `try_parse` devuelva `false` sin modificar su salida. Los argumentos no válidos, los límites y la cancelación son errores.

Las posiciones de cadena siguen siendo desplazamientos en bytes UTF-8. `replace` utiliza coincidencias no superpuestas; un patrón vacío devuelve la entrada. `split` conserva las partes vacías. `trim` y la conversión de mayúsculas y minúsculas utilizan reglas ASCII. La validación UTF-8 rechaza codificaciones mal formadas; `encode`/`decode` preservan NUL, BOM y saltos de línea y no realizan reemplazos. `region` más abajo significa una sobrecarga real para `buffer`, `view` o `readonly_view`.

<a id="io-contract"></a>

Solo un EOF normal produce un opcional vacío. Una línea en blanco es una cadena vacía con valor; una última línea sin terminador sigue devolviéndose. Se eliminan LF y un CR final. `MaxTextBytes` cuenta el contenido restante de la línea; un CR interior sigue contando. Las lecturas de tokens dejan el delimitador de terminación. `read_line` heredado devuelve una cadena vacía en EOF; las lecturas estrictas de tokens informan EOF como error. `read_bytes` con un máximo explícito rechaza el desbordamiento en lugar de truncar; cero permite únicamente un archivo vacío. La E/S de bytes utiliza concesiones de memoria comprobadas. Las escrituras de archivos pueden haber modificado ya el archivo cuando ocurre un error; `flush` no es una garantía de durabilidad.

Las consultas de rutas son léxicas y no acceden al sistema de archivos. `native` utiliza la sintaxis del anfitrión; `posix`/`windows` seleccionan sintaxis explícitas portables. `C:a` y `/a` no son rutas absolutas de Windows; las rutas UNC completas sí son absolutas. La salida de Windows utiliza `/`. Se rechazan NUL, UNC incompletas y prefijos de dispositivo/literales. La normalización no demuestra contención en un entorno aislado. `sum_as` convierte cada elemento a `R` antes de la suma comprobada. `sum_as` rechaza arreglos vacíos; `accumulate_as` devuelve su valor inicial. `R` debe ser un tipo numérico primitivo explícito no booleano. `clamp` infiere un tipo común, rechaza tipos implícitos mezclados y límites invertidos o NaN, y preserva una entrada NaN.

Las fábricas de sincronización crean roles de canal privados. Los cambios genéricos de envío/recepción/capacidad los rechazan; el cierre y las consultas de solo lectura siguen disponibles. Los mutex son no recursivos y pertenecen al ejecutor lógico; un desbloqueo ajeno es un error, un bloqueo propio con intento/tiempo devuelve `false` y la salida del propietario cierra los bloqueos retenidos. Los semáforos almacenan un recuento de permisos y rechazan liberaciones en exceso. `load`/`store`/`exchange`/`fetch_add` sincronizados utilizan instantáneas y confirmaciones preparadas; la aritmética fallida no vacía la celda. Estas operaciones no prometen ausencia de bloqueos en hardware.

Los alias de tareas comparten el estado de Core. `await` consume exactamente un resultado tras la finalización del trabajador; un fallo del trabajador o resultados ausentes/adicionales son un error, no una recepción interminable. `await_for` devuelve un opcional vacío solo cuando se agota el tiempo de espera y mantiene activa la tarea. Un fallo de preparación o de límite antes del consumo preserva el resultado. Un grupo prevalida capacidades nulas, no válidas y duplicadas. Las tareas consumidas previamente permanecen consumidas tras un fallo parcial; `size` informa el rango restante y un elemento terminal fallido se elimina de ese rango. `when_all` deja el arreglo de entrada sin cambios mientras consume el estado de las tareas. `cancel_all` solicita todas las cancelaciones antes de la limpieza; los trabajadores permanecen bajo propiedad hasta que salgan realmente. La cancelación no puede forzar la detención de una llamada bloqueante del anfitrión.

Los límites del anfitrión son por operación: `MaxTextBytes`, `MaxReadBytes` y `MaxSplitParts` son `uint64`; cero no añade límite. Los límites de la plataforma y de la VM siguen aplicándose. Los trabajadores heredan esta configuración. El trabajo nativo en bloques utiliza el presupuesto de ejecución y la cancelación actuales. `reverse`/`rotate`/`shuffle` preservan el multiconjunto de elementos ante interrupción; las rutas con observadores preparan una reordenación privada y publican una sola vez sin invocar `clone`. `shuffle` rechaza un arreglo usado como su propio motor aleatorio y no revierte la aleatoriedad consumida. AOT independiente rechaza explícitamente las operaciones que requieren estos servicios de Core antes de producir salida; las importaciones no utilizadas de la biblioteca estándar siguen estando permitidas.

Consulte [Módulo de cadenas — campos de `format`](string.md#integer-formatting).

`setenv(name, "")` almacena un valor vacío existente. Utilice `unsetenv` para eliminar; eliminar una variable ausente tiene éxito. `try_getenv` distingue ausente de vacío. Los nombres deben ser no vacíos, sin `=` ni NUL; los valores no deben contener NUL. Los nombres de entorno de Windows conservan la semántica sin distinción entre mayúsculas y minúsculas de la plataforma; los nombres POSIX siguen distinguiendo mayúsculas de minúsculas.

## API

```text
// string.vs
T std::strings::parse<T>(string text);
T std::strings::parse<T>(string text, int base);
bool std::strings::try_parse<T>(string text, T& output);
bool std::strings::try_parse<T>(string text, T& output, int base);
std::memory::buffer std::strings::encode_utf8(string text);
string std::strings::decode_utf8(region bytes);
bool std::strings::is_valid_utf8(string text);
bool std::strings::is_valid_utf8(region bytes);
// io.vs
optional<string> std::io::try_read_line();
optional<string> std::io::try_read_token();
std::memory::buffer std::io::read_bytes(string path);
std::memory::buffer std::io::read_bytes(string path, int64 max_bytes);
void std::io::write_bytes(string path, region source);
void std::io::append_bytes(string path, region source);
// path.vs: each query has both one- and two-argument overloads
bool std::filesystem::is_absolute(string path);
bool std::filesystem::is_absolute(string path, std::filesystem::path_style style);
string std::filesystem::root_path(string path);
string std::filesystem::root_path(string path, std::filesystem::path_style style);
string std::filesystem::lexically_normal(string path);
string std::filesystem::lexically_normal(string path, std::filesystem::path_style style);
// path_style: native, posix, windows
// numeric.vs / math.vs: R explicit, T inferred
R std::numeric::accumulate_as<R, T>(array<T> values, R initial);
R std::numeric::sum_as<R, T>(array<T> values);
T std::clamp<T>(T value, T low, T high);
// runtime-provided
optional<string> std::environment::try_getenv(string name);
void std::environment::unsetenv(string name);
```

## SDK

```text
C++: FEngineConfig.StandardLibraryLimits;
     VeroScriptSession::SetStandardLibraryLimits(FStandardLibraryLimits);
     VeroScriptVm::SetStandardLibraryLimits(FStandardLibraryLimits);
C:   vs_interop_session_set_stdlib_limits(session, &limits);
     vs_interop_stdlib_limits { struct_size, reserved=0, max_text_bytes,
                                max_read_bytes, max_split_parts };
C#:  VeroScriptSession.SetStandardLibraryLimits(VeroScriptStandardLibraryLimits);
Python: Session.set_stdlib_limits(max_text_bytes=0, max_read_bytes=0, max_split_parts=0);
WebAssembly: runtime.setStandardLibraryLimits(maxTextBytes, maxReadBytes, maxSplitParts);
```

Consulte [Módulo de concurrencia — Solicitudes de cancelación de tareas](concurrent.md#concurrency-aot-boundary).

<!-- docs-navigation -->

---

[Documentación de usuario](../index.md) · [VeroScript](../../../../../../Resources/Docs/User/es-ES/index.md)

Idioma: [en-US](../../en-US/standard-library/foundation.md) · [de-DE](../../de-DE/standard-library/foundation.md) · [es-ES](foundation.md) · [fr-FR](../../fr-FR/standard-library/foundation.md) · [it-IT](../../it-IT/standard-library/foundation.md) · [ja-JP](../../ja-JP/standard-library/foundation.md) · [ko-KR](../../ko-KR/standard-library/foundation.md) · [pt-BR](../../pt-BR/standard-library/foundation.md) · [ru-RU](../../ru-RU/standard-library/foundation.md) · [zh-CN](../../zh-CN/standard-library/foundation.md) · [zh-TW](../../zh-TW/standard-library/foundation.md)
