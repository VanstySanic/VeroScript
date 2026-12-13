# ABI y ciclo de vida de Interop

`VeroScriptInterop` es una ABI de proceso compatible con C11. El encabezado público define identificadores opacos para sesiones, valores, invocables, paquetes, búferes, contextos de llamada, interceptación, tipos genéricos del host y serialización externa.

## Selección de backend de VM

`VS_INTEROP_CAP_VM_BACKEND_SELECTION` descubre `vs_interop_session_set_vm_backend` y `vs_interop_session_get_vm_backend_info`. El producto estándar Interop ensambla explícitamente la VM de bytecode estática; las compilaciones personalizadas pueden usar `VEROSCRIPT_INTEROP_DEFAULT_VM=OFF` y seleccionar una VM externa compatible. Esta selección es independiente de la política VM/Mixed/JIT. Establézcala en el hilo creador inactivo antes de la ejecución; una ruta vacía la borra. Un cambio fallido conserva la selección anterior. Core congela la selección cuando se confirma la ejecución, incluida la ejecución JIT; `vs_interop_session_clear` no la descongela.

Inicialice el campo `struct_size` de salida. Las consultas de metadatos fallidas conservan la salida. `VS_INTEROP_VM_SELECTED` y `VS_INTEROP_VM_FROZEN` describen el dominio; `VS_INTEROP_VM_CAP_*` describe las capacidades del backend. Las vistas de texto duran hasta su reemplazo o la destrucción de la sesión; una selección estática tiene un `library_path` vacío. ApplyConfig conserva la selección y las extensiones de compilación de scripts heredan la VM de la sesión.

## Versión y estado

La versión de la ABI, la versión semántica del entorno de ejecución, los bits de capacidad, el backend de ejecución, el modo de ejecución, el tipo de paquete, el tipo de valor y los códigos de estado son campos distintos. Las funciones de consulta de la ABI los informan por separado. Un enlace no debe mostrar ni comparar un valor de la ABI como si fuera la versión del producto.

La `VS_INTEROP_ABI_VERSION` actual es `0x00000102` (0.1.2), codificada como `(major << 16) | (minor << 8) | patch`: 16 bits para la versión mayor y 8 bits cada una para la menor y el parche. Los adaptadores de C# y CPython requieren igualdad exacta; los bits de capacidad y los campos de solo adición regidos por `struct_size` no eximen de esa comprobación de versión. Revise los cambios de la ABI independientemente de la versión del paquete de cada negocio.

Cada operación devuelve un estado de la ABI cuando corresponde. El búfer de último error es para fallos a nivel de operación; los diagnósticos estructurados se leen a través de las API de diagnóstico de la sesión y se formatean únicamente en el límite de presentación.


### Finalización de callbacks nativos anidados

Use la misma versión del encabezado C y de la biblioteca. Los enlaces dinámicos llaman primero a `vs_interop_get_abi_version` y requieren exactamente `0x00000102`. El encabezado C asigna los nombres fuente afectados a exportaciones físicas `_abi102`. Las importaciones dinámicas usan los nombres exportados en el [manifiesto](../../../../Private/VeroScriptInterop.def). Inicialice cada argumento dimensionado con el tamaño actual de la estructura.

Tanto `vs_interop_call_context_invoke_function` como `vs_interop_call_context_invoke_callable` reciben un parámetro obligatorio `vs_interop_nested_result*` después de la ranura de retorno opcional. El llamador es propietario de este resultado de 16 bytes. Inicialice su `struct_size` a `sizeof(vs_interop_nested_result)`.

- `OK + RETURNED` publica el valor de retorno y los reemplazos mutables de `ref`.
- `OK + EXITED` transporta el código de salida exacto del script, incluido cero. Las ranuras de retorno y `ref` conservan sus valores. Una llamada anidada posterior informa la misma salida pendiente sin iniciar otro marco de script. El callback nativo puede finalizar sin establecer su propio valor de retorno.
- Una llamada fallida informa `FAILED` una vez que la validación de entrada tiene éxito y conserva las ranuras de retorno y `ref`. Los argumentos de entrada no válidos también conservan el resultado.

Los enlaces con una API de conveniencia basada únicamente en valores propagan la salida mediante el mecanismo de flujo de control de su lenguaje host. El resultado de la sesión externa informa la salida del script. Su estado de éxito es independiente del código de salida.

## Propiedad

Los identificadores opacos son propietarios explícitos o referencias prestadas según la función. Las vistas de cadenas y bytes no poseen propiedad. Los búferes devueltos por la ABI deben destruirse con la función de búfer correspondiente o copiarse antes de liberar a su propietario. Los contextos de callback y los valores de enumeración prestados son válidos únicamente durante la llamada documentada.

El encabezado C se compila y enlaza tanto desde C como desde C++; por tanto, la convención de llamada, la disposición de estructuras, los valores de enumeración, la nulabilidad y los nombres de símbolos forman parte de la ABI. Las funciones aditivas siguen requiriendo actualizaciones sincronizadas del encabezado, la implementación, las pruebas y los adaptadores.

## Propiedad del protocolo del host

Los valores del host conservan los metadatos del puente nativo de clonación/igualdad/hash después de que se cierre su sesión de origen. El ciclo de vida del `user_data` externo sigue siendo responsabilidad del host. Después del registro del protocolo, `vs_interop_session_retain_callback_user_data` puede transferir ese ciclo de vida a los puentes de protocolo correspondientes. La propiedad se transfiere solo en `OK`; los datos sin coincidencia, las transferencias duplicadas, las funciones de liberación nulas y las llamadas rechazadas no invocan la función de liberación. La función de liberación se ejecuta exactamente una vez después de que la sesión y su último valor del host relacionado liberen sus puentes, potencialmente en otro hilo. Esta exportación aditiva conserva las disposiciones de estructuras C existentes y la versión 0.1.2 de la ABI.

## Extensión de caché JIT de sesión

Proporcione la estructura `vs_interop_jit_policy` completa actual. Establezca `reuse_session_code` en 1 para habilitar la reutilización o en 0 para deshabilitarla.

La reutilización conserva el código compilado para las ejecuciones elegibles, incluidas las sesiones persistentes. Requiere un backend compatible y una revisión de enlace estable. Los cambios en los interceptores o callbacks de mutación invalidan el código retenido. El backend efectivo de VM omite esta caché. La ejecución gobernada puede retener una caché de backend controlado compatible, incluida su identidad de gobernanza; las llamadas repetidas consumen una única cuota de compilación acumulada. Los presupuestos de política con cero intentos de compilación o entradas en caché son ilimitados para esos contadores; los límites de código nativo retenido y de carga útil siguen acotando el contexto. `vs_interop_session_set_jit_cache_limits` invalida el contexto actual. Sus valores predeterminados de código nativo y carga útil completa son 8 MiB y 32 MiB; cero no permite ningún recurso retenido de ese tipo.

El modo Mixed gobernado usa la VM de forma predeterminada. `enable_controlled_mixed` permite activarlo tras medir la carga de trabajo objetivo; la selección explícita de JIT es independiente. El backend seleccionado anuncia `VS_INTEROP_JIT_CAP_CONTROLLED_EXECUTION`; la entrada nativa controlada real se informa mediante `controlled_native_executions`. Las entradas no admitidas o preferidas por la VM conservan las comprobaciones cooperativas de Core en la ruta de la VM.

`vs_interop_session_get_jit_cache_stats` informa los intentos de compilación acumulados, los bytes retenidos consolidados y el indicador de límite de recursos alcanzado para el contexto actual. Es distinto del delta de la última ejecución devuelto por `vs_interop_session_get_last_jit_stats` y no constituye un límite de memoria pico del proceso. Los cambios en la política, los límites, el backend, el módulo y la observabilidad relevante del host pueden invalidar el contexto y restablecer sus estadísticas.

## Nuevos contratos de contexto y canal

Las operaciones de canal usan el contrato de identificador de valor y no convierten un valor en un objeto de callback prestado. Las operaciones bloqueantes, temporizadas y no bloqueantes tienen símbolos y semántica de resultados distintos; `close` es el punto de sincronización para los hilos en espera. Los hosts no deben inferir un resultado de tiempo agotado o cerrado a partir de un valor de `VeroScriptStatus` no relacionado.

Los punteros de contexto de tipos genéricos del host, llamada, interceptación y serialización externa se prestan durante la ejecución de su callback. Sus descriptores de acceso, mutadores, establecedores de error y funciones de continuación/invocación son válidos únicamente mientras ese callback está activo. No se puede retener ningún puntero de contexto, vista de argumento, vista de campo o vista de bytes tras el retorno. Una excepción de callback o un fallo del host debe convertirse al canal de error del contexto antes de retornar.

Los identificadores invocables tienen operaciones explícitas de retención, validez, invocación y destrucción. La invocación exclusiva del hilo propietario y la captura débil de `this` son opciones independientes; no hacen que una sesión sea segura para subprocesos en general. Los bytes del serializador externo y los valores del visitante de referencias deben copiarse cuando el host los necesite después del callback. Estas reglas se aplican por igual a los adaptadores de C, C++ y código administrado.


<a id="localization-abi"></a>

## ABI de localización

`vs_interop_locale_translate` asigna un búfer propiedad del módulo utilizando la inicialización normal de la configuración regional y la selección de idioma del proceso. Los bytes desconocidos, incluido NUL, se conservan; las entradas no válidas borran la salida. Destruya el búfer en todas las rutas. Mantenga alineados el encabezado C y las exportaciones `.def` y verifique la validación nativa y la sustitución localizada. Un fallo de asignación de memoria puede conservar un respaldo de error en inglés.

## Comprobaciones de publicación

El empaquetado de Interop independiente y de versión completa compila y ejecuta la prueba de encabezado C11 contra el SDK preparado, enlazando cada función pública. Una exportación o entrada de biblioteca de importación faltante rechaza el paquete. El ejemplo externo acepta `VEROSCRIPT_SDK_ABI_TEST_SOURCE` para habilitar esta comprobación. Las pruebas de biblioteca compartida en Linux también inyectan fallos de asignación en la ruta de error de reflexión de módulo no cargado y requieren `OUT_OF_MEMORY` sin que escape una excepción de la ABI C; el caso ordinario de módulo no cargado devuelve `ENGINE_ERROR`.

Las pruebas de límites también cubren fallos de asignación en la consulta de versión en frío (vista vacía, reintento exitoso), fallos de reemplazo del serializador (se conservan los bytes anteriores), recuentos de multiconjunto sin asignaciones y el estado de fallo original del protector de memoria. Un fallo de asignación de vista UTF-16 devuelve `OUT_OF_MEMORY` sin modificar los parámetros de salida; el reintento conserva todas las unidades de código y las lecturas posteriores reutilizan la vista en caché.

Pase la estructura `vs_interop_session_options` completa actual cuando se suministren opciones. Los callbacks de consulta y control describen operaciones de terminal. El callback de escritura opcional recibe los bytes UTF-8 exactos. Se aplican las reglas de ciclo de vida de los callbacks y de los hilos de trabajo. Las pruebas extendidas ejecutan callbacks nativos, de interceptación y de mutación desde destructores de scripts durante el desmontaje final de la sesión. Los datos de callback del host deben permanecer vivos hasta que finalice la destrucción.

Las pruebas de regresión de macros utilizan la ABI C pública para compilar, analizar, importar y ejecutar una biblioteca con macros de objeto/función/variádicas reexportadas, tanto con depuración eliminada como sin eliminar. Comprueban las exportaciones condicionales en tiempo de compilación, la expansión en el llamador, el aislamiento de macros privadas, las ubicaciones físicas de errores de importación y el rechazo de cargas útiles `VRS\0` / `VRS\1` / `VRS\2` / `VRS\3` / `VRS\4` por parte del lector `VSBC` actual.

La prueba del SDK nativo de anotaciones instalado comprueba la validación de registros congelados, la retención/liberación independiente del servicio, la preservación de ApplyConfig, las comprobaciones del hilo creador y la reentrada de configuración desde procesadores y callbacks de liberación. Genera e invoca un método, verifica las cuatro gravedades de diagnóstico y la selección de error primario, y confirma que borrar el servicio deshabilita la generación. El creador nativo requiere el SDK de Core C++ correspondiente; las cinco exportaciones C agregadas conservan la ABI 0.1.2 y las disposiciones de diagnóstico existentes.

La prueba también ejercita la copia y destrucción del functor de servicio durante ApplyConfig: se rechaza la reentrada de configuración, un fallo de asignación devuelve `OUT_OF_MEMORY` sin perder el servicio instalado y un reintento exitoso borra los errores obsoletos.

Las comprobaciones de regresión también rechazan las llamadas a funciones ordinarias, la ejecución y el reemplazo de código fuente desde esos callbacks de copia/destrucción, conservando el programa cargado. Los descriptores de configuración no válidos se validan antes de copiar los functores de servicio, de modo que los callbacks de ciclo de vida no pueden reemplazar el error de validación original. La invocación del contexto de callback nativo sigue disponible para la ejecución de scripts anidada compatible.

Otras regresiones inicializan el resultado con indicadores antiguos de éxito/salida antes de una reentrada rechazada y verifican un resultado fallido nuevo y un diagnóstico de sesión, incluidas las llamadas con salida de resultado NULL. Los invocables caducados informan fallo sin modificar el valor de retorno. Durante la destrucción síncrona de la sesión, el envoltorio opaco permanece asignado hasta que finalizan los callbacks finales, con la sesión marcada como cerrada; el acceso a la API de sesión desde callbacks y la destrucción repetida se rechazan de forma segura. Después de que destroy retorne, el identificador deja de ser válido. El desmontaje diferido desde una llamada activa requiere que los datos de callback permanezcan vivos hasta que esa llamada retorne.

Los datos del protocolo del host pueden transferirse con `vs_interop_session_retain_callback_user_data`. Solo el éxito transfiere la propiedad; el callback de liberación se ejecuta una vez después de la última referencia de registro/valor propietaria, posiblemente tras el desmontaje de la sesión en otro hilo. Los protocolos ordinarios y genéricos posteriores que compartan esos datos reutilizan a su propietario. Las pruebas de regresión cubren valores copiados que escapan, la liberación final en un hilo externo y un fallo de asignación seguido de un reintento seguro del registro de miembros.

## Procesamiento general y de compilación de scripts

`VS_INTEROP_COMPILE_CAP_GENERAL_PROCESSING` identifica el servicio nativo en `VeroScriptInteropCompileProcessing.h`. Créelo con `CreateCompileProcessingService` y un `FCompileProcessorRegistry` congelado; la retención/liberación crea identificadores opacos independientes. `vs_interop_session_set_compile_processing_service` adjunta su configuración; NULL la borra. ApplyConfig conserva el servicio. Utilice SDK nativos de Core/Interop coincidentes y mantenga el código y los datos del procesador vivos hasta la liberación final. El establecimiento requiere el hilo creador inactivo; se rechaza la reentrada desde el procesador y la copia/liberación del servicio.

`VS_INTEROP_COMPILE_CAP_SCRIPT_EXTENSIONS` identifica `vs_interop_session_set_script_compile_options`. Proporcione el `struct_size` completo actual. Se copian las raíces, las entradas de registro opcionales, la configuración y los directorios permitidos. Las rutas y los nombres de entrada rechazan NUL incrustado; las claves de configuración duplicadas, los pares puntero/recuento no válidos, los bytes reservados y los booleanos no válidos se rechazan sin reemplazar las opciones aceptadas. Los límites son 64 raíces y 4096 entradas de configuración/directorios permitidos. Las entradas de registro vacías seleccionan `register_extension`.

NULL restaura los valores predeterminados de Core: sin raíces configuradas, importaciones de código fuente habilitadas, 1 000 000 de instrucciones y 2000 ms. Los límites de ejecución explícitos en cero son ilimitados. Deshabilitar las importaciones de código fuente sigue permitiendo las raíces configuradas. Se aplican las rutas normales de superposiciones/importación/stdlib; una extensión que importe código fuente de la biblioteca estándar necesita un directorio coincidente que contenga `compiler.vs`. Las extensiones de compilación se ejecutan en una VM aislada, heredan la cancelación de la sesión y se conservan con ApplyConfig. Los enlaces de negocio no se exponen implícitamente. Los paquetes de negocio generados no ejecutan extensiones del productor; el JIT en tiempo de ejecución ejecuta el código de negocio generado.

Las regresiones en C verifican el estado entre fases, las entradas copiadas, la generación y los diagnósticos, la reversión de entradas rechazadas, los fallos de presupuesto y cancelación, la recuperación, la política de importación de código fuente y la ejecución de paquetes. Los consumidores nativos instalados verifican el ciclo de vida del servicio, la preservación de la configuración y la reentrada de callback/copia/liberación.

## Entornos de módulos resueltos

`VS_INTEROP_CAP_MODULE_ENVIRONMENT` identifica el puente de entorno. Con SDK nativos de Core/Interop coincidentes, cree un `FModuleEnvironment` inmutable y envuélvalo con `CreateModuleEnvironment` de `VeroScriptInteropModuleEnvironment.h`. C utiliza únicamente el identificador opaco: `vs_interop_module_environment_retain` crea otro identificador propio y cada identificador se libera una vez. Una sesión configurada retiene de forma independiente la instantánea, sus recursos, los propietarios de código nativo y los contratos de dependencia.

`vs_interop_session_apply_config_with_environment(session, config, environment)` aplica una configuración completa y selecciona la instantánea; NULL la elimina. La función ordinaria `vs_interop_session_apply_config` conserva la selección actual. Ambas requieren el hilo creador inactivo. Borre un programa cargado antes de cambiar de instantánea. Un conflicto con enlaces locales existentes devuelve `ENGINE_ERROR` antes de modificar la configuración o la cancelación. Un catálogo propiedad del entorno rechaza la mutación de enlaces locales con `ENGINE_ERROR`; prepare un catálogo inmutable combinado en código nativo. Un entorno sin catálogo permite el registro ordinario en C.

Las fuentes en memoria/archivo asignadas, los recursos de compilación, los servicios de localización y las comprobaciones exactas de dependencias externas siguen el contrato de entorno de Core para la carga, la ejecución, los paquetes y el JIT externo. Este puente consume un entorno ya resuelto; no instala paquetes ni descubre extensiones nativas. Mantenga inmutables los callbacks publicados y utilice binarios del SDK nativo coincidentes. Los propietarios pueden liberarse durante la configuración o la destrucción final de la sesión; sus destructores no deben lanzar excepciones y se rechaza la reentrada de configuración o ejecución. Un fallo interno o de asignación durante la aplicación en Core sigue requiriendo reintentar una configuración completa antes de confiar en sus ajustes.

Un rechazo de resolución de backend devuelve `ENGINE_ERROR` antes de confirmar la configuración o el estado de cancelación. Reintente con un entorno válido. Un ajuste de recarga en caliente rechazado también devuelve `ENGINE_ERROR`. Si la reversión acotada permanece en `RESET_REQUIRED`, destruya y vuelva a crear la sesión antes de continuar la ejecución.

<a id="interop-regression-targets"></a>

Los objetivos CMake del módulo incluyen `VeroScriptInteropTests`, `VeroScriptInteropExtendedTests`, `VeroScriptInteropTypeTests`, `VeroScriptInteropMemoryTests` y la prueba C11 `VeroScriptInteropCHeaderTest`. Los consumidores nativos instalados están cubiertos por `VeroScriptInteropNativeSdkTests` cuando está habilitado. Mantenga los símbolos exportados reales alineados con el manifiesto público de la ABI y valide el ejemplo C11 obtenido por separado contra un SDK extraído. Ejercite el ciclo de vida del servicio de compilación, el rechazo de hilo incorrecto, los callbacks y los valores retenidos con el Core/VM correspondiente. Registre los resultados reales y las omisiones; la cobertura de código fuente por sí sola no constituye aceptación de lanzamiento.

<!-- docs-navigation -->

---

[Documentación para desarrolladores](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/es-ES/index.md)

Idioma: [en-US](../en-US/abi-and-lifetime.md) · [de-DE](../de-DE/abi-and-lifetime.md) · [es-ES](abi-and-lifetime.md) · [fr-FR](../fr-FR/abi-and-lifetime.md) · [it-IT](../it-IT/abi-and-lifetime.md) · [ja-JP](../ja-JP/abi-and-lifetime.md) · [ko-KR](../ko-KR/abi-and-lifetime.md) · [pt-BR](../pt-BR/abi-and-lifetime.md) · [ru-RU](../ru-RU/abi-and-lifetime.md) · [zh-CN](../zh-CN/abi-and-lifetime.md) · [zh-TW](../zh-TW/abi-and-lifetime.md)
