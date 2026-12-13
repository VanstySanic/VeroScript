# Tiempo de ejecución y herramientas estáticas de Python

## Estadística de bucles tipados

`native_typed_loop_executions` cuenta las invocaciones de kernels nativos de bucles tipados, incluida cualquier invocación que termine tras notificar un fallo en tiempo de ejecución visible en el código fuente. Es un contador de observabilidad de ejecución, no un contador de éxitos.

## Adaptador de tiempo de ejecución

`VeroScriptPython` expone `Session`, `Value`, `Package`, invocables retenidos, `HostParameter`, funciones del host y clases del host sobre `VeroScriptInterop`. Las sesiones y los invocables retenidos están confinados al hilo creador según lo documentado y deben cerrarse explícitamente. Las operaciones nativas liberan el GIL cuando está permitido; los callbacks lo vuelven a adquirir y pueden entrar de forma concurrente a lo largo del tiempo, por lo que el estado propiedad de callbacks necesita sincronización externa.

La superficie pública del tiempo de ejecución también incluye `ExternalReference` y su tipo de referencia, `GenericHostClass`, `available_languages`, `get_language`, `set_language` y `merge_catalog_directory`. El descubrimiento de idiomas se devuelve desde el árbol de catálogos desplegado. La fusión de catálogos valida la línea base y preserva la distinción entre diagnósticos del tiempo de ejecución y texto de interfaz del producto host; los contenedores de Python no deben traducir nombres de API, claves de catálogo ni valores de tipo de referencia.

`Value` usa tipos de elementos explícitos para arreglos, mapas, mapas ordenados, conjuntos, colas, pilas y colas dobles. La enumeración devuelve instantáneas propietarias. Las excepciones de callbacks de mutación se notifican después de la mutación nativa y no la revierten. `char`/`int8` con signo se representa como un `int` de Python en `-128..127`. Las claves de mapa y elementos de conjunto de tipo carácter conservan esa representación en instantáneas, búsquedas y `to_python()`; las entradas fuera de rango se rechazan, no se truncan.

## Frontend estático

`VeroScriptPythonFrontend` analiza declaraciones tipadas de Python sin importar ni ejecutar los módulos de entrada. Registra rangos de origen, funciones, clases, enumeraciones, campos, parámetros, decoradores, documentación, importaciones y anotaciones de tipo normalizadas. La ejecución de nivel superior no admitida y las sentencias anidadas no admitidas fallan con diagnósticos estructurados.

`VeroScriptPythonBindGen` consume este AST y emite metadatos de Binding Catalog, una referencia de API por entrada y un manifiesto de proyecto. `VeroScriptPythonTranspiler` reduce el subconjunto tipado admitido a VeroScript, resuelve las importaciones relativas del proyecto suministradas, emite mapas de origen y valida el árbol generado completo.

BindGen y el transpilador también rechazan los nombres generados que no sean identificadores ASCII de VeroScript o que sean palabras clave del lenguaje como `do`. Esta comprobación sigue aplicándose cuando la validación del compilador está deshabilitada. El transpilador aplica asimismo el límite de anidamiento de sentencias de 32 niveles del núcleo y emite `pass` de Python como un bloque vacío válido de VeroScript. Las clases y funciones de nivel superior cuyos nombres comiencen por `_` no se exportan y no pueden ser referenciadas por contratos públicos generados. Las constantes numéricas emitidas por el transpilador deben ser finitas y caber en el rango de literales enteros con signo de 32 bits sin sufijo del núcleo. Los literales de lista, conjunto y diccionario de Python solo se aceptan como inicializadores de declaraciones tipadas, coincidiendo con la gramática de inicializadores entre llaves del núcleo. Las anotaciones opcionales y las comparaciones de identidad de Python se rechazan hasta que el subconjunto tipado cuente con un contrato de tipos anulables. `None` solo se emite como un retorno vacío desde una función o constructor que devuelve `None`. `break` y `continue` requieren un bucle `while` emitido que los contenga. Las expresiones enteras admitidas de `IntEnum` e `IntFlag` se pliegan de forma segura a los literales con signo de 64 bits requeridos por la gramática de enumeraciones del núcleo. `self` se reescribe como `this` únicamente cuando es receptor de un método de instancia; los identificadores ordinarios de nivel superior y de métodos estáticos llamados `self` permanecen sin cambios. Las funciones no `void` deben devolver un valor en toda ruta admitida estáticamente. Las variables locales anotadas deben declararse directamente en el cuerpo de la función; las declaraciones dentro de bloques `if` o `while` se rechazan para evitar divergencias de ámbito entre Python y VeroScript. Los proyectos de varios archivos rechazan las colisiones de variables de módulo exportadas con otra variable de módulo o tipo antes de la emisión, coincidiendo con el espacio de nombres de símbolos del núcleo.

## Contrato de ejecución de sesión

La superficie `Session` de Python refleja el ciclo de vida de la sesión nativa. Los puntos de entrada en tiempo de ejecución son `load_source`, `load_file`, `load_package`, `reload_package`, `build_package_file`, `run`, `reload`, `diagnostics` y `set_input`. `set_hot_reload_enabled` controla la recarga con preservación de estado, mientras que `request_cancellation` solicita la cancelación cooperativa desde otro hilo; no interrumpe forzosamente un callback activo del host. `set_jit_policy` y `jit_stats` exponen la misma política adaptativa de backend y estadísticas de última ejecución que la VM del núcleo. `CAPABILITIES` describe los servicios de Core y se decodifica con `RuntimeCapabilities`. Consulta `session.get_jit_backend_info()` para el módulo seleccionado: `native_code` informa de la emisión nativa y `capabilities` es una máscara `JitBackendCapabilities`. Sus indicadores `NATIVE_CODE`, `PORTABLE_EXECUTION`, `NATIVE_TYPED_LOOPS` y `DIRECT_SCALAR_CALLS` describen el backend seleccionado independientemente de `HOST_PLATFORM`. `cost_model_vm_fallbacks` y `native_typed_loop_executions` informan de las decisiones y ejecuciones correspondientes de la última ejecución.

El adaptador de Python reenvía `reuse_session_code`, `enable_controlled_mixed`, los límites de caché y las estadísticas a la `Session` nativa. Mantén la elegibilidad y la contabilidad de generaciones en [Sesión de C++](../../../../../Cpp/Resources/Docs/Developer/es-ES/session.md#session-jit-cache); la API orientada a Python, los valores predeterminados y el significado de las cuotas se mantienen en [Sesión de Python](../../User/es-ES/session.md#session-jit-cache). No impongas un requisito separado de recuento distinto de cero ni deshabilites la reutilización controlada en el adaptador.

## Valores, llamadas y canales

`Value.channel` crea un canal ilimitado o acotado. `send`, `try_send` y `send_for` son las formas de envío bloqueante, no bloqueante y temporizada; `receive`, `try_receive` y `receive_for` son las formas de recepción correspondientes, y `close_channel` cierra el extremo de sincronización. Los valores de canal son el mecanismo explícito de compartición entre trabajadores; las variables globales ordinarias de script permanecen locales al trabajador.

La superficie de llamadas de la sesión incluye `has_function`, `has_method`, `call`, `call_method`, `call_method_bypassing_interceptor`, `construct_object`, `retain_callable`, `get_field`, `set_field`, `get_global`, `set_global` y `apply_class_defaults`. Omitir un interceptor de entrada no deshabilita los interceptores para llamadas anidadas realizadas por el cuerpo del método.

## Enlaces del host, reflexión y persistencia

Los puntos de entrada de registro incluyen `register_function`, `register_annotation`, `register_type_alias`, `register_generic_host_type`, `instantiate_generic_host_type`, `register_host_class`, `register_host_enum`, `register_host_protocol` y `register_host_member`. Las exportaciones de reflexión y de enlaces están disponibles mediante `export_reflection_json` y `export_bindings_json`.

`register_serializer`, `serialize_object`, `deserialize_object` y `enumerate_object_references` comparten las reglas de serialización externa y referencias prestadas de Interop. `set_mutation_callback` informa de mutaciones de campos y contenedores, y `set_instance_call_interceptor` recibe el destino resuelto y puede continuar o gestionarlo. Los nombres de API, claves JSON, nombres de tipos y diagnósticos permanecen exactos y no se localizan.

## Frontera de concurrencia de Python

Las operaciones bloqueantes, temporizadas y no bloqueantes de canales liberan el GIL de Python mientras la operación nativa de canal está en curso. Esto evita que un canal en espera bloquee otros hilos Python no relacionados, pero no hace que una `Session` o un `Value` sean seguros para subprocesos en general. Las operaciones de sesión conservan sus reglas nativas de hilo propietario.

`request_cancellation` es la única operación de `Session` explícitamente segura desde otro hilo de Python. El llamador debe retener el objeto `Session` hasta que regrese la solicitud nativa. Las excepciones de callbacks nativos se registran y se convierten de nuevo a Python tras cruzar la frontera de llamada. El mapeo de estadísticas JIT incluye `direct_native_calls` como contador independiente.

<!-- docs-navigation -->

---

[Documentación para desarrolladores](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/es-ES/index.md)

Idioma: [en-US](../en-US/runtime-and-tools.md) · [de-DE](../de-DE/runtime-and-tools.md) · [es-ES](runtime-and-tools.md) · [fr-FR](../fr-FR/runtime-and-tools.md) · [it-IT](../it-IT/runtime-and-tools.md) · [ja-JP](../ja-JP/runtime-and-tools.md) · [ko-KR](../ko-KR/runtime-and-tools.md) · [pt-BR](../pt-BR/runtime-and-tools.md) · [ru-RU](../ru-RU/runtime-and-tools.md) · [zh-CN](../zh-CN/runtime-and-tools.md) · [zh-TW](../zh-TW/runtime-and-tools.md)
