# Archivos y salida atómica

VeroScriptNetworkFiles.h proporciona FFileExecutor(context,options), un único grupo compartido acotado por contexto; los ejecutores posteriores deben usar opciones de grupo idénticas. Valores predeterminados: 2 trabajadores, 32 tareas pendientes, bloques de 64 KiB, sondeo de respaldo de 2 ms. Rangos: 1–8 trabajadores, 1–4096 tareas, bloques de como máximo el límite de búfer del contexto y 16 MiB. El exceso de tareas informa QueueFull; los flujos bloqueados no ocupan un trabajador de archivos.

Las rutas son UTF-8; las rutas relativas requieren un BaseDirectory absoluto explícito, nunca el directorio de trabajo actual implícito. No se crean directorios padre; solo se admiten archivos regulares. Las lecturas fijan el rango a partir del tamaño al abrir; un truncamiento posterior es un fallo Read, no una instantánea de contenido concurrente. Drena el Body de Read durante la ejecución antes de esperar. Write reclama un flujo de un solo lector sin consumir y lo cierra en caso de éxito, fallo o cancelación; las fuentes reutilizadas o canceladas informan State. Read admite Offset/Length/MaxBytes, y write ExpectedLength/MaxBytes. Los recuentos nativos son uint64 con comprobaciones nativas de desplazamiento con signo; en script se usa int64 no negativo, con -1 solo para longitud o total desconocidos.

La salida usa un archivo temporal hermano exclusivo, vacía al disco antes de confirmar por defecto y no sobrescribe salvo que ReplaceExisting esté activo. La confirmación cambia el contenido visible de forma atómica, sin promesa de durabilidad de directorio ante pérdida de energía. PrefixPath/PrefixLength copia un prefijo sin cambios de longitud exacta en bloques acotados, posiblemente al mismo destino solo con el reemplazo autorizado. ExpectedLength incluye el prefijo. Las longitudes declaradas cortas o excesivas informan Protocol, y el exceso de MaxBytes informa Limit. Los resultados y la cuota se preparan antes de confirmar.

Los archivos temporales no confirmados se eliminan salvo que KeepPartial esté activo, en cuyo caso PartialPath los identifica. La cancelación lógica puede competir con la E/S o el renombrado del sistema y no puede deshacer archivos confirmados. El progreso incluye Bytes/TotalBytes opcional/Path/PartialPath/CleanupSystemCode/PhysicalComplete y Commit: 0 Uncommitted, 1 Committing, 2 Committed, 3 Failed. Espera a PhysicalComplete e inspecciona Commit/error; un fallo de limpieza conserva el código nativo. Executor.Close detiene solo sus tareas, mientras que context.Shutdown espera a todos los trabajadores de archivos y puede aguardar llamadas al sistema no interrumpibles. Los trabajadores no ejecutan scripts. Las cuotas gestionadas excluyen cachés del sistema operativo y copias del llamador.

En script, create_file_executor o create_file_executor_with_limits configuran el grupo. make_file_read_options/make_file_write_options establecen ruta/base, rangos y límites de bytes/tiempo; las opciones de escritura añaden longitud esperada, prefijo y política de confirmación. Continúa drenando y sondeando en lugar de bloquear el trabajo en modo HostDriven.

## Valores predeterminados

| API | Valor |
| --- | --- |
| `FFileReadOptions::MaxBytes` | `256 MiB` |
| `FFileWriteOptions::MaxBytes` | `256 MiB` |
| `bReplaceExisting / bKeepPartial / bFlushToDisk` | `false / false / true` |

<!-- docs-navigation -->

---

[Network](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../../en-US/Reference/files.md) · [de-DE](../../de-DE/Reference/files.md) · [es-ES](files.md) · [fr-FR](../../fr-FR/Reference/files.md) · [it-IT](../../it-IT/Reference/files.md) · [ja-JP](../../ja-JP/Reference/files.md) · [ko-KR](../../ko-KR/Reference/files.md) · [pt-BR](../../pt-BR/Reference/files.md) · [ru-RU](../../ru-RU/Reference/files.md) · [zh-CN](../../zh-CN/Reference/files.md) · [zh-TW](../../zh-TW/Reference/files.md)
