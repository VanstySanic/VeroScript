# Valores, callbacks y paquetes de Interop

## Valores y contenedores

La ABI expone valores escalares de ancho fijo, cadenas, enumeraciones, objetos del host, matrices, mapas, mapas ordenados, conjuntos, colas, pilas, colas dobles y canales. Los callbacks de enumeración de contenedores reciben valores prestados. Un tipo de elemento o un tipo de clave/valor debe coincidir con el contrato de tipos de VeroScript. La validación del tipo de valor de un elemento devuelve `TYPE_MISMATCH`; los fallos de ejecución pueden devolver `ENGINE_ERROR`. No se realiza ninguna conversión implícita. Los recuentos de multiconjunto suman las longitudes de los arreglos de ocurrencias sin copiar elementos ni asignar una instantánea de recorrido.

Las ranuras de objeto aceptan objetos derivados de script asignables a la clase base o interfaz declarada, usando los metadatos del módulo del valor de origen. Por ejemplo, un `Child` que implementa `IRead` y deriva de `Base` puede insertarse en `array<Base>` o `queue<IRead>`. Las declaraciones de contenedores siguen siendo invariantes; esto no convierte `array<Child>` en `array<Base>` ni añade conversiones numéricas.

Las declaraciones de claves de mapa/conjunto se validan incluso para contenedores vacíos, incluidas las variantes multimapa/multiconjunto. Los tipos integrados no admitidos (`bool`, `float`, `double`, enteros sin signo de 8 bits y enteros de 16 bits, contenedores, invocables y referencias) devuelven `INVALID_ARGUMENT` sin reemplazar el valor anterior. Las claves primitivas son `char`, `int`, `unsigned int`, `int64`, `uint64`, `string` y `wstring`, incluidos sus alias de escritura. Las identidades de enumeración y del host con nombre, incluidos los tipos del host instanciados, se resuelven mediante la sesión consumidora.

Las claves de clase de script se comparan por identidad de objeto. El tipo de clave declarado puede ser la clase base de script del objeto. Una clave de interfaz suministrada con un valor devuelve `TYPE_MISMATCH` y conserva el destino. Un contenedor vacío creado desde C con claves de objeto de script adquiere la propiedad de la sesión en su primer uso en una sesión que resuelva el tipo de clave a una clase de script. Un hilo de trabajo no puede exportar un contenedor de este tipo como valor C propietario. Para los contenedores con claves de estructura de script, C Interop admite `count` y enumeración, mientras que la búsqueda por clave (`vs_interop_value_map_get`, `vs_interop_value_set_contains`) y la creación desde C (`vs_interop_value_create_map*`, `vs_interop_value_create_set*`) devuelven explícitamente `VS_INTEROP_STATUS_UNSUPPORTED`.

La capacidad del canal se configura antes del primer uso. Las operaciones de envío, recepción, intento, temporizadas, recuento, capacidad, estado de cierre y cierre tienen comportamientos de estado separados. Cerrar un canal despierta las operaciones bloqueadas; el texto de error se devuelve en un búfer UTF-8 propio cuando la API proporciona uno.

## Contextos de callback

Las funciones nativas, las fábricas de tipos genéricos del host, los interceptores de llamadas de instancia, los callbacks de mutación y los serializadores/deserializadores externos informan los fallos mediante sus establecedores de contexto y sus valores de resultado de callback. Las excepciones de callback deben convertirse antes de retornar a través de C. Los datos de usuario, las cargas útiles de objetos del host y las raíces administradas deben permanecer vivos para toda posible entrada de callback.

Los descriptores de ApplyConfig no válidos se rechazan antes de su aplicación. Un fallo interno o de asignación durante la aplicación en Core puede dejar ajustes aplicados parcialmente; reintente una configuración completa antes de confiar en ellos. El identificador de cancelación en C sigue el control realmente instalado en la sesión tanto en caso de éxito como de fallo. Las pruebas de regresión de fallos de asignación en Linux cubren la habilitación/deshabilitación del control, la coherencia de la cancelación y la recuperación tras reintentos.

La serialización externa también puede enumerar referencias mediante el contrato de visitante de la ABI. El tipo de referencia, el orden de visita y el ciclo de vida de los valores prestados son datos orientados a máquina; un visitante no debe retener un valor prestado ni mutar la sesión propietaria de forma reentrante. Los visitantes de entradas de mapa y de elementos de conjunto siguen la misma regla de vistas prestadas y deben propagar los fallos de callback sin convertir un recorrido parcial en éxito.

La destrucción o el borrado reentrante de la sesión no es una característica general de los callbacks. Si la implementación lo rechaza, la ABI debe devolver un error del motor y conservar la sesión propietaria en lugar de borrarla parcialmente.

## Paquetes y reflexión

Las API de paquetes leen y destruyen identificadores de paquete, exponen el tipo/nombre/versión, los metadatos, los bytes canónicos firmados y las operaciones de carga/recarga/compilación. La reflexión exporta metadatos JSON para tipos cargados, campos, métodos, variables globales, enumeraciones e interfaces. Los nombres de campos JSON y los nombres de tipos son contrato de máquina y no se localizan.

`vs_interop_session_build_package_file` informa una compilación fallida mediante un diagnóstico estructurado con `message_id` `diag.failed_to_build_package`. Su primer argumento de diagnóstico es el motivo subyacente del fallo de compilación; los consumidores deben usar `vs_interop_session_format_diagnostic` para la configuración regional seleccionada en lugar de tratar `message` como sustituto del contrato de diagnóstico.
## Canales

Los valores de canal se crean con `vs_interop_value_create_channel` o `vs_interop_value_create_bounded_channel`. Una capacidad acotada de cero significa un canal no acotado. `vs_interop_value_channel_send` bloquea hasta que se acepta el valor, mientras que `vs_interop_value_channel_try_send` no bloquea y `vs_interop_value_channel_send_for` aplica un tiempo límite. La familia de recepción tiene las operaciones equivalentes bloqueantes, no bloqueantes y temporizadas. Las operaciones de recuento, capacidad, estado de cierre y cierre son llamadas independientes de la ABI. Cerrar un canal despierta las operaciones que están esperando en él; los hosts deben tratar el resultado de cierre como terminal y no deben reutilizar un valor prestado después de que finalice su ámbito de callback.

## Contexto de tipo genérico del host

Las funciones `vs_interop_generic_type_context_*` exponen el recuento de argumentos de plantilla y los argumentos a una fábrica de tipos genéricos del host. La fábrica suministra el tipo resultante, los miembros, las declaraciones de protocolo y un error a través del mismo contexto prestado. Los descriptores de acceso y establecedores de contexto son válidos únicamente durante el callback de fábrica. El callback debe finalizar el registro antes de retornar; el contexto no es un objeto constructor retenido.

## Llamadas e interceptación

`vs_interop_intercept_context_*` expone el receptor, el destino resuelto, los argumentos, `proceed` y el canal de error del callback. `proceed` es la continuación del interceptor para la llamada ya resuelta. Un host que desee un envío entrante posterior puede usar la API de llamada de sesión que omite el interceptor de entrada; las llamadas anidadas desde el cuerpo del método siguen siendo interceptables.

`vs_interop_call_context_*` expone argumentos prestados, argumentos mutables, `host_this`, la generación del programa y el canal de error. Los asistentes de invocación de funciones e invocables conservan las reglas de reentrada y ciclo de vida de la sesión. Los invocables retenidos usan `vs_interop_session_retain_callable`, `vs_interop_callable_destroy`, `vs_interop_callable_is_valid` y `vs_interop_callable_invoke`; las opciones de solo hilo propietario y `this` débil son políticas de ciclo de vida, no un mecanismo de sincronización entre hilos.

## Contextos de serialización externa

Los contextos de serializador exponen el tipo registrado, la versión de mutación y los campos prestados. Los serializadores copian los bytes de salida con `vs_interop_external_serialize_context_set_bytes`; un fallo conserva la carga útil aceptada anteriormente. Los deserializadores leen la carga útil de bytes y la versión codificada y luego añaden asignaciones de campos con nombre a una transacción temporal. Ambos informan los fallos mediante sus establecedores de error y sus resultados de callback. La enumeración de referencias es un recorrido de callback separado y no amplía el ciclo de vida de sus valores prestados. Los adaptadores de código administrado y C++ deben copiar los bytes o cadenas que deban sobrevivir al callback.

## Políticas de nombres de anotaciones

El vocabulario de anotaciones registrado con `vs_interop_session_register_annotation` usa nombres exactos de forma predeterminada. Establezca `name_flags` en `VS_INTEROP_ANNOTATION_NAME_IGNORE_CASE` para plegar las letras ASCII para esa definición de anotación. Los nombres de argumentos y las claves de metadatos siguen siendo exactos; la reflexión conserva la escritura original del código fuente. Los registros superpuestos exactos/plegados se rechazan sin modificar el catálogo. Establezca `struct_size` en `sizeof(vs_interop_annotation_desc)`; se rechazan los descriptores incompletos y los indicadores desconocidos. Recompile el host contra el encabezado y el entorno de ejecución de Interop actuales coincidentes.

## variant

Consulte [SDK de Interop — variant](../../User/es-ES/index.md#exported-value-lifetime).

`VS_INTEROP_VALUE_VARIANT = 33`; `VS_INTEROP_NATIVE_VARIANT = 29`; `VS_INTEROP_CAP_VARIANT = 0x01000000`.

```c
vs_interop_value_set_variant_empty(box);
vs_interop_value_set_variant(session, box, type_name, payload);
vs_interop_variant_has_value(box, &present);
vs_interop_variant_get_type_name(box, &type_name);
vs_interop_variant_get(box, output);
```

Un destino `variant` conocido encapsula un valor concreto de forma implícita. La lectura requiere un `cast<T>` o `try_cast<T>` explícito; `variant_is<T>` comprueba el tipo almacenado exacto y no convierte. `try_cast` requiere `core.vs` para `optional<T>`. La extracción vacía falla; una discrepancia de conversión ordinaria devuelve un `optional` vacío. Los fallos de clonación, la cancelación y los límites siguen siendo errores.
## Propiedad de sesión e instantáneas de callback

Los contenedores mutables de módulo exportados a C retienen su sesión de origen incluso cuando están vacíos. Mientras la sesión permanezca abierta, los alias y clones compartidos en C mantienen vivo el grafo subyacente; liberar un identificador no destruye objetos que siguen retenidos por otro. La limpieza pasa a ser elegible en el punto seguro de la sesión propietaria después de liberar la última referencia retenedora. Esto no añade restricciones de sesión a los valores escalares, del host o de enumeración independientes.

Los contenedores mutables creados en C que pueden albergar grafos dependientes de módulo se vinculan la primera vez que se pasan a una sesión, incluso estando vacíos. Los hilos de trabajo solo pueden exportar valores independientes a identificadores C propios; se excluyen los contenedores vacíos con ranuras `variant` o de función, y el almacenamiento externo en C con esas ranuras no puede reenviarse para mutación en hilos de trabajo.

Los grafos de objetos y contenedores dependientes de módulo conservan su sesión de origen al copiarse. Las llamadas, campos, variables globales, ganchos y serializadores rechazan el grafo de una sesión externa con `ENGINE_ERROR` antes de acceder a los metadatos o realizar mutaciones. Los escalares independientes y los valores del host conservan su semántica de transferencia normal. Los contextos prestados de llamada nativa y deserialización conservan su sesión original durante trabajo síncrono en otra sesión; su ciclo de vida sigue terminando con el callback original.

Hasta que se confirme la inicialización del módulo de reemplazo, los resultados de script dependientes de módulo no pueden retenerse en identificadores de valor C propios. Los intentos de asignación y clonación devuelven `ENGINE_ERROR`; una asignación rechazada conserva el valor anterior del destino propio. Una ranura de retorno de callback prestada puede pasar el resultado de vuelta a la misma invocación de script, incluido `vs_interop_intercept_context_proceed(context, out_return)`. Los resultados temporales se siguen retirando en los puntos seguros de su sesión propietaria.

`vs_interop_value_reset` rechaza argumentos de callback prestados y ranuras de retorno con `INVALID_ARGUMENT`. Restablecer un identificador propio, o reemplazar su valor por un escalar independiente, libera su identidad de sesión anterior para su uso independiente.

Los visitantes de mapa/conjunto pueden restablecer o destruir el identificador fuente propietario. La enumeración mantiene el grafo registrado hasta que desaparezcan todas las vistas de instantánea; las vistas de entrada prestadas siguen siendo válidas solo durante su llamada de visitante. Clone una vista para retenerla. La reentrada de ejecución y configuración de la sesión sigue estando restringida.

Aplicar una configuración completa conserva los límites numéricos, de memoria y de la biblioteca estándar establecidos mediante los establecedores dedicados. El registro de memoria externa adopta a su propietario solo después de que la publicación de salida tenga éxito; cualquier fallo deja la propiedad en manos del llamador. Las excepciones de ejecución restablecen las salidas de resultado válidas a fallo, y los fallos de asignación conservan `OUT_OF_MEMORY`.

La limpieza de un valor retirado puede fallar después de que se haya confirmado su reemplazo o restablecimiento. La operación conserva ese valor publicado e informa el error de limpieza en el canal de error de la sesión anterior; no hace fallar retroactivamente la publicación.

Los valores de función en C y los invocables retenidos usan la semántica de clausuras de Core: los clones comparten un entorno de captura mutable, las evaluaciones separadas de clausuras crean entornos independientes y las capturas por referencia pueden sobrevivir a su marco de origen. El almacenamiento estático local pertenece a su declaración en el estado del programa en ejecución y se comparte entre llamadas o instancias de clausura dentro de ese estado. Use `vs_interop_session_set_hot_reload_enabled` cuando el estado deba persistir entre llamadas C; las ejecuciones nuevas ordinarias inicializan y limpian su propio estado. Sus ranuras privadas no se exportan como variables globales reflejadas ordinarias. Estas características del lenguaje utilizan la VM/JIT seleccionada mediante la API C existente.

<!-- docs-navigation -->

---

[Documentación para desarrolladores](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/es-ES/index.md)

Idioma: [en-US](../en-US/values-and-callbacks.md) · [de-DE](../de-DE/values-and-callbacks.md) · [es-ES](values-and-callbacks.md) · [fr-FR](../fr-FR/values-and-callbacks.md) · [it-IT](../it-IT/values-and-callbacks.md) · [ja-JP](../ja-JP/values-and-callbacks.md) · [ko-KR](../ko-KR/values-and-callbacks.md) · [pt-BR](../pt-BR/values-and-callbacks.md) · [ru-RU](../ru-RU/values-and-callbacks.md) · [zh-CN](../zh-CN/values-and-callbacks.md) · [zh-TW](../zh-TW/values-and-callbacks.md)
