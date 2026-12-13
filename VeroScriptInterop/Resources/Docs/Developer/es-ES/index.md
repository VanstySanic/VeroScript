# Documentación técnica de VeroScript Interop

`VeroScriptInterop` es la ABI de proceso C11 estable utilizada por hosts que no son C++. Este documento está dirigido a los mantenedores de enlaces. El encabezado de la ABI, la implementación, las pruebas y los enlaces generados para consumidores son la referencia autorizada; este documento no debe inventar una abstracción de lenguaje administrado que no exista en el contrato C.

## Superficie de la ABI

El encabezado público define contextos opacos de sesión, valor, invocable, contexto de llamada, búfer, paquete, interceptación, tipo genérico del host y serialización. También define vistas de cadenas y bytes, valores de estado y enumeración, opciones de sesión, superposiciones de código fuente, configuración en tiempo de ejecución, política/estadísticas de JIT, firmas nativas, descripciones de tipos del host, eventos de mutación y callbacks visitantes. La capacidad de caché JIT de sesión expone un interruptor de política, límites de recursos retenidos y estadísticas acumuladas del contexto de caché. Pase siempre las estructuras completas actuales.

Las funciones exportadas cubren consultas de entorno de ejecución/versión/capacidades, búferes, catálogos de configuración regional, creación y destrucción de sesiones, configuración, carga de código fuente/archivos, ejecución, valores, llamadas, paquetes, enlaces del host, interceptores, mutación, reflexión y serialización. Los nombres exportados, las disposiciones, la convención de llamada, los valores de enumeración y el significado de los estados son parte de la ABI, no prosa.

## Propiedad y vistas

Los identificadores opacos tienen reglas explícitas de creación, préstamo, retención y destrucción. Una vista no es propietaria. Una vista de cadena o de bytes devuelta no debe sobrevivir al objeto que la posee, y un búfer debe copiarse antes de liberar a su propietario. Los contextos de callback son válidos únicamente durante la llamada de callback documentada. Los enlaces deben hacer visibles estas restricciones en lugar de depender de un recolector de basura o de una suposición de conteo de referencias que la ABI C no garantiza.

## Callbacks e hilos

Los resultados de los callbacks se devuelven mediante el contrato de estado de callback de la ABI. Las excepciones de callback, las conversiones fallidas y los datos de usuario no válidos deben notificarse sin filtrar recursos nativos. Los callbacks del host pueden invocarse desde hilos de trabajo de script; por lo tanto, el estado propiedad del host requiere su propia sincronización. Las restricciones del hilo creador y las reglas de reentrada de callbacks deben permanecer alineadas con Core y con cada adaptador de lenguaje.

## Versionado

`vs_interop_get_abi_version()` informa del contrato de la ABI. La versión semántica del entorno de ejecución, los bits de capacidad, los metadatos de paquetes y la versión de la ABI son valores distintos. No incluya un marcador numérico de prelanzamiento en la prosa de versión orientada al usuario ni trate un número de ABI como la versión del producto. Los campos y funciones aditivos requieren una decisión de compatibilidad; los cambios de disposición o de enumeración requieren una revisión de la ABI y actualizaciones de los consumidores.

Para un SDK Interop de escritorio compilado desde el código fuente actual, la auditoría de lanzamiento comprueba ambas exportaciones de versión de CMake en `lib/cmake/VeroScriptInterop/`. `VeroScriptInterop_VERSION` en `VeroScriptInteropConfig.cmake` y `PACKAGE_VERSION` en `VeroScriptInteropConfigVersion.cmake` deben coincidir con la versión del producto Interop seleccionada para el lanzamiento.

## Localización

Las funciones de configuración regional seleccionan y enumeran directorios de catálogo BCP 47 canónicos. El descubrimiento de configuraciones regionales no debe asumir un número fijo de idiomas. Las claves de catálogo, los nombres de funciones exportadas, los códigos de estado, los valores de la ABI, los ID de diagnóstico y las cadenas de versión nunca se traducen.

## Detalles de sesiones, valores y callbacks

Las API de sesión distinguen entre operaciones del hilo propietario, operaciones de sesión inactiva y operaciones permitidas durante una ejecución. La carga, el borrado, la reflexión, la gestión de paquetes, la configuración y los cambios de enlaces se rechazan cuando no se cumplen sus precondiciones. `vs_interop_session_copy_last_error()` es el respaldo para errores a nivel de operación; los diagnósticos estructurados se leen mediante las API de recuento de diagnósticos, argumentos de diagnóstico y diagnósticos formateados.

La superficie de valores incluye valores escalares, cadenas, enumeraciones, objetos del host, matrices, mapas, mapas ordenados, conjuntos, colas, pilas, colas dobles y canales. Los callbacks de enumeración reciben vistas prestadas. La capacidad del canal se configura antes del primer uso; el cierre despierta las operaciones bloqueadas y los fallos de envío/recepción devuelven un estado más un búfer de error UTF-8 propio opcional. Las transferencias de capacidades anidadas y las conversiones de tipo no válidas son errores del motor en lugar de coerciones exitosas.

Los asistentes de contexto de callback proporcionan la ruta compatible para devolver un error desde funciones nativas del host, fábricas de tipos genéricos, interceptores de instancia y callbacks de serialización/deserialización externa. Un callback no debe destruir ni borrar su sesión propietaria de forma reentrante a menos que la implementación informe explícitamente de la operación como un error del motor. Los datos de usuario del callback, las cargas útiles de objetos del host y las raíces administradas deben sobrevivir a toda posible entrada de callback.

## Páginas detalladas

- [ABI y ciclo de vida de Interop](abi-and-lifetime.md)
- [Valores, callbacks y paquetes de Interop](values-and-callbacks.md)

## Fuente de verdad

Use `Public/VeroScriptInterop.h`, la implementación privada y las pruebas, la configuración del paquete CMake y los adaptadores de C# y Python que consumen la ABI. Actualice este documento con cada cambio de propiedad, disposición, callback, subprocesos, estado, configuración regional, capacidad o versionado.

<!-- docs-navigation -->

---

[Documentación para desarrolladores](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/es-ES/index.md)

Idioma: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
