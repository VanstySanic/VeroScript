# Contrato de implementación de memoria gestionada

Core es propietario de los servicios de memoria en `Public/VeroScriptMemory.h` y `Private/Memory/`. La reducción del compilador reside en `Private/Compiler/VeroScriptCompilerMemory.cpp` y el despacho de ejecución en `Private/ExecutionSupport/VeroScriptVmMemory.cpp`. `stdlib/memory.vs` es una entrada de módulo, no una segunda implementación. Los adaptadores deben compartir estos servicios y no crear registros de identidad independientes ni debilitar las comprobaciones de propiedad.

## Invariantes y verificación

Valide la procedencia fiable de los identificadores antes de acceder a una carga útil. La identidad de los objetos utiliza información de propiedad débil y no debe prolongar el ciclo de vida ni confundir una dirección reutilizada con el objeto antiguo. Las regiones mantienen un propietario compartido; los descriptores de vista incluyen desplazamiento, longitud, generación y tipo de solo lectura. `FMemoryContext` posee un dominio de acceso; los contextos de trabajador comparten la contabilidad de cuotas y tienen hilos propietarios distintos. Un invocable retenido permitido en otro hilo sigue sin poder transferir ese dominio.

Cada operación, incluido un rango de longitud cero, valida dominio, generación, límites y permiso de escritura. El crecimiento de memoria propia contabiliza ambas asignaciones antes de confirmar. Las operaciones en bloque comprueban la gobernanza cada 64 KiB y cargan `ceil(bytes/64)`; las escrituras escalares comprueban antes de tocar los bytes. Los préstamos (`leases`) impiden cambios estructurales y accesos de bytes en conflicto. Las devoluciones de llamada de liberación se ejecutan fuera de los bloqueos del núcleo, una sola vez, y no deben lanzar excepciones.

## Integración con el host y límites

Utilice `VeroScriptMemory.h` con un `FMemoryContext` persistente, o `GetMemoryContext()` de una `Session` de C++. La ABI de C utiliza `vs_interop_memory_*` con exactamente una `Session` o contexto de llamada activo. El `vs_interop_buffer` existente sigue siendo un búfer independiente de resultados de serialización.

El registro externo transfiere la responsabilidad de liberación únicamente si tiene éxito. Todos los alias comparten la invalidación. Los préstamos de lectura/escritura excluyen accesos en conflicto y cambios estructurales devolviendo `Busy`. Libere el token opaco exactamente una vez tras finalizar el trabajo nativo; la liberación funciona desde cualquier hilo y después de la destrucción de la `Session`. La devolución de llamada externa final se ejecuta fuera de los bloqueos del núcleo y no debe lanzar excepciones. Un puntero obtenido sin un préstamo es únicamente una observación inmediata.

`MaxBufferBytes` limita la capacidad o longitud externa de cada búfer; `MaxRetainedBytes` contabiliza toda la capacidad propia más los bytes prestados, incluidas la asignación antigua y la nueva durante el crecimiento. Cero significa ilimitado. `OwnedBytes`, `BorrowedBytes` y `PeakOwnedBytes` excluyen los metadatos de la VM y de objetos. `Run`, `Clear` y la recarga no restablecen la contabilidad retenida. Los contextos de trabajador comparten el presupuesto pero tienen dominios de acceso separados. Las regiones no pueden pasar a través de capturas de tareas, argumentos, valores de retorno ni canales.

C#: `session.Memory`, `SetMemoryLimits`, `using var lease = memory.AcquireLease(bytes, true)`. Python: `session.memory`, `set_memory_limits`, `with memory.acquire_lease(bytes, write=True) as lease`; libere las `memoryview` exportadas antes de cerrar el préstamo. Ambos enlaces fijan los búferes externos hasta la liberación final de la región o préstamo. Las devoluciones de llamada nativas consultan los destinos originales `ref`/`const-ref` mediante `vs_interop_memory_call_argument_address`, `context.GetArgumentAddress` en C# o `current_memory().argument_address` en Python. Las copias de cálculo por valor devuelven `Unsupported`.

## Backends y depuración

Se admiten VM y Mixed. AsmJit rechaza antes de la entrada las funciones sensibles a direcciones o miembros de memoria del núcleo y recurre al respaldo VM existente; las funciones integradas de memoria reales utilizan los servicios del núcleo. La gobernanza de ejecución conserva su política de VM existente. El AOT independiente de C++/C#/Python rechaza el uso real de memoria; se permite una importación no utilizada de `memory`/`core`. El bytecode y los paquetes almacenan operaciones, nunca punteros nativos, tokens de préstamo ni registros de identidad. Las instantáneas de objetos predeterminadas rechazan identificadores de región anidados; persista instantáneas explícitas de bytes o utilice un serializador explícito.

La depuración en pausa muestra metadatos de memoria del núcleo. `variablesReference` de DAP sigue siendo un identificador de protocolo; no se habilitan `readMemory`/`writeMemory` arbitrarios. Los ejecutores JNI de Android e iOS reutilizan Core y desactivan las direcciones nativas de forma predeterminada. Las `Session` directas de C#/Python requieren una configuración explícita de cuotas y capacidades por parte del host. Wasm utiliza identificadores, longitudes y límites `bigint` y regiones propiedad de la instancia; las devoluciones de llamada de préstamo reconstruyen vistas de memoria lineal tras el crecimiento del montón. Las cuotas de regiones del host en Wasm son independientes de las cuotas de `Session` de script (16 MiB por región / 32 MiB retenidos de forma predeterminada).

Mantenga `memory.json` en todos los directorios de configuración regional registrados del núcleo, con identificadores estables y conjuntos de claves idénticos. Pruebe almacenamiento propio y externo, identidad, expiración de vistas, límites, préstamos ocupados, propiedad de devoluciones de llamada, liberación entre hilos, desmontaje de `Session`, recarga, instantáneas, restricciones de trabajadores y rechazo de backends. Ejecute las pruebas de memoria de Core/Cpp/Interop, los contratos de memoria de enlaces, las pruebas de despliegue de configuraciones regionales y las comprobaciones de documentación. Las pruebas web deben cubrir el crecimiento del montón y la exclusión de entrada interactiva; la aceptación en dispositivos móviles sigue siendo independiente.


<!-- docs-navigation -->

---

[VeroScript](index.md) · Idioma: [en-US](../en-US/memory-runtime.md) · [de-DE](../de-DE/memory-runtime.md) · [es-ES](memory-runtime.md) · [fr-FR](../fr-FR/memory-runtime.md) · [it-IT](../it-IT/memory-runtime.md) · [ja-JP](../ja-JP/memory-runtime.md) · [ko-KR](../ko-KR/memory-runtime.md) · [pt-BR](../pt-BR/memory-runtime.md) · [ru-RU](../ru-RU/memory-runtime.md) · [zh-CN](../zh-CN/memory-runtime.md) · [zh-TW](../zh-TW/memory-runtime.md)
