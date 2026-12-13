# Depuración de una Session existente

Este puente no selecciona un backend de VM. Antes de ejecutar, configura explícitamente un backend con `VmDebugCapability` como se describe en [Integración de host](embedding.md); adjuntar un depurador no suministra un intérprete.

Instala `ISessionDebugBridge` desde `VeroScriptSessionDebug.h` con `SetDebugBridge` antes de la ejecución. `BeginExecution` puede devolver un depurador compartido para la llamada actual; esto selecciona la depuración en VM sin volver a ejecutar una llamada JIT que ya esté en curso. Están cubiertos `Run`, la construcción de objetos, las llamadas a métodos/funciones, los invocables retenidos y los valores por defecto de clase. `EndExecution` se ejecuta una vez por cada callback de inicio, incluidos los fallos y el desenrollado de excepciones. Los workers no constituyen contextos adicionales de este puente.

Todos los callbacks del puente y la inspección, evaluación, mutación y reanudación de la VM pausada pertenecen al hilo controlador de la Session. Un callback de detención debe procesar allí las solicitudes mientras está pausado. Solo `RequestPause()` y la cancelación son controles entre hilos: utiliza el `FExecutionControl::RequestCancel()` compartido, o `Session::RequestCancel()` con un tiempo de vida garantizado de la Session. Las vistas prestadas de programa, bindings, superposiciones de código fuente y nombre de entrada expiran cuando retorna el callback. Copia los metadatos necesarios; las superposiciones de código fuente son la configuración actual, no una instantánea congelada del código fuente. Publica las revisiones de código fuente y bindings por separado.

<a id="debug-disconnect-lifetime"></a>

La desconexión libera la conexión pausada según la política del host; por sí sola no cancela la ejecución ni destruye la Session. `Detached` se ejecuta al eliminar/sustituir el puente y antes de la destrucción de la Session. Drena los callbacks sin esperar trabajo encolado en el mismo hilo controlador. Antes del desmontaje, libera la ejecución pausada, solicita la cancelación si corresponde, espera a que finalicen la ejecución y el cierre del transporte y después destruye la Session. Restablece un token de cancelación activado antes de reutilizarlo. Los callbacks nativos bloqueantes requieren su propia cooperación.

[DAP](../../../../../../../VeroScriptTooling/Resources/Docs/User/es-ES/debugging.md)

<!-- docs-navigation -->

---

[Documentación de usuario](../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../en-US/session-debugging.md) · [de-DE](../de-DE/session-debugging.md) · [es-ES](session-debugging.md) · [fr-FR](../fr-FR/session-debugging.md) · [it-IT](../it-IT/session-debugging.md) · [ja-JP](../ja-JP/session-debugging.md) · [ko-KR](../ko-KR/session-debugging.md) · [pt-BR](../pt-BR/session-debugging.md) · [ru-RU](../ru-RU/session-debugging.md) · [zh-CN](../zh-CN/session-debugging.md) · [zh-TW](../zh-TW/session-debugging.md)
