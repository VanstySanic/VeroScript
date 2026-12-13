# Protocolo de registro

Valide el manifiesto `veroscript-package.json` en la raíz del ZIP frente al formato de paquete `0.2.1`. La API del registro utiliza su propia versión de protocolo `0.1.1`.

El protocolo del cliente es 0.1.1. Utilice una base de API configurada, HTTPS, JSON UTF-8 y un `sourceId` coincidente. Esto describe la interfaz que debe implementar un registro; no es un servidor alojado.

La base oficial de la API de la CLI es `https://veroscript.org/api`, con el `sourceId` lógico `veroscript.official`. Añada las rutas siguientes a esta base. Los orígenes de proyecto/archivo de bloqueo y las opciones explícitas de API o réplica conservan sus reglas de selección existentes; los hosts integrados configuran su propio origen.

| Método | Ruta | Contrato |
| --- | --- | --- |
| GET | `/search?q=...` | `sourceId + search JSON` |
| GET | `/packages/{name}` | `veroscript-registry-package` |
| GET | `/packages/{name}/versions/{version}` | `veroscript-registry-version` |
| GET | `/artifacts/{id}/download` | `ZIP` |
| POST | `/uploads` | `veroscript-upload` |
| PUT | `{upload.url}` | `ZIP` |
| POST | `/packages/{name}/versions` | `mode=append + sourceId/name/version/dependencies/conflicts/artifacts/idempotencyKey` |

Los objetos de versión usan `veroscript-registry-version` con dependencias/conflictos comunes y artefactos que contienen `id`, `size`, `sha256`, `manifestSha256`, `target` y `requires`; `blocked` es opcional. Los objetos de paquete usan `veroscript-registry-package` con `formatVersion`/`sourceId`/`name`/`versions` y estado de versión opcional `withdrawn`/`blocked`. Las respuestas de carga usan `veroscript-upload` con `uploadId`/`method=PUT`/`url` y `headers`/`expiresAt` opcionales. Los ID de artefacto son letras/dígitos ASCII no vacíos más `.`, `_`, `-`, excluyendo `.` y `..`. Los artefactos del registro son archivos ZIP y no tienen campo `kind`.

Una versión es o bien un único artefacto portable o artefactos de destino mutuamente excluyentes, nunca una superposición ambigua entre portable y nativo. Cada artefacto coincide en nombre canónico, versión, dependencias y conflictos. `sha256` calcula el hash de los bytes exactos del ZIP; `manifestSha256` calcula el hash de los bytes originales del `veroscript-package.json` raíz, incluidos los espacios en blanco. `.vspkg` y `.zip` usan este mismo protocolo.

## Añadir plataformas a una versión existente

Use el mismo comando `publish` para la publicación inicial y para añadir plataformas posteriormente. Suministre únicamente los nuevos archivos `.vspkg`/`.zip`; los artefactos existentes idénticos se aceptan sin otra carga. El nombre del paquete, la versión, las dependencias comunes y los conflictos deben coincidir. Los artefactos existentes conservan sus ID, bytes, SHA-256, resumen de manifiesto, tamaño, destino y requisitos. Un destino portable se solapa con cualquier destino. Las restricciones de igualdad sobre SO, arquitectura, entorno, `coreBuild` o una clave ABI compartida pueden demostrar la disjunción; diferentes versiones mínimas o capacidades requeridas por sí solas no pueden.

Se requieren los siguientes cambios en el backend del registro:

1. Mantenga `POST /packages/{name}/versions`; exija `mode: "append"`. Cree una versión ausente o fusione atómicamente las referencias de carga suministradas en la versión existente. Esta es una solicitud aditiva, no una lista de reemplazo. El [esquema de solicitud de publicación](../../../Schemas/veroscript-publication.schema.json) define el cuerpo.
2. Aplique la propiedad del paquete, la identidad de los bytes/manifiesto cargados y las dependencias/conflictos comunes sin cambios. Conserve los ID de artefacto existentes y los campos inmutables; reutilice un artefacto existente exacto en lugar de asignar otro ID. Compare los destinos entrantes frente a todos los artefactos existentes y entrantes, incluidos los bloqueados. Rechace modificaciones, eliminaciones y solapamientos con una respuesta de conflicto; rechace adiciones a versiones bloqueadas o retiradas. Un conflicto rechaza todo el lote.
3. Realice estas comprobaciones y la inserción en una sola transacción bajo concurrencia. Las adiciones disjuntas concurrentes pueden tener éxito ambas. La verificación previa del cliente no puede sustituir las comprobaciones transaccionales del servidor.
4. Persista la clave de idempotencia y la solicitud canónica. La misma clave y solicitud devuelven el resultado original; una solicitud modificada se rechaza. La asignación de carga sigue la misma regla. Conserve las referencias de carga completadas para reintentos; nunca exija al cliente persistir URL firmadas ni encabezados de autorización. La asignación de carga puede renovar URL de transporte firmadas caducadas manteniendo el mismo `uploadId`; repetir PUT con bytes idénticos debe ser seguro.
5. Devuelva la versión publicada completa, incluidos los ID estables de los artefactos antiguos y nuevos. Una respuesta que contenga solo los artefactos añadidos es insuficiente. El cliente comprueba todas las identidades observadas previamente y todos los artefactos solicitados, y permite únicamente adiciones concurrentes válidas no solapadas.
6. El GET autoritativo de versión devuelve 404 solo para una versión ausente y devuelve la versión completa actual tras la confirmación. La verificación previa y la recuperación usan este origen directamente con `Cache-Control: no-cache`, omitiendo réplicas y cachés de metadatos de instalación. Si se pierde una respuesta de confirmación, un GET completo coincidente confirma el éxito; de lo contrario, las referencias de carga y la solicitud/clave exacta de confirmación siguen disponibles para reintento.
7. Actualice los ETag y los metadatos de CDN/réplicas tras una adición conservando las identidades y bytes de descarga de los artefactos existentes. Añadir un destino conserva los archivos de bloqueo específicos de destino existentes en el formato de bloqueo actual. La retirada y el bloqueo son operaciones de estado mutables separadas, no un permiso para reemplazar un artefacto.

Implemente esta semántica de adición antes de aceptar publicaciones del cliente actualizado.

Los errores contienen `code`/`message`/`requestId` y detalles estructurados opcionales. GET admite ETag/If-None-Match y reintento acotado. Las solicitudes POST de carga/confirmación no deben usar reintentos ciegos de estilo GET. Acote las credenciales a hosts/rutas exactos y aísle los registros de recuperación por origen lógico, API y conjunto de artefactos. El servidor implementa autorización, caducidad, validación, indexación, almacenamiento, retirada/bloqueo, sincronización de réplicas y auditoría.

[Esquemas](../../../Schemas) · [Mantenimiento](index.md)

El transporte HTTP incluido revalida la cabecera `Authorization` suministrada por el resolvedor frente a cada URL de solicitud normalizada, incluidas las redirecciones. Las implementaciones personalizadas de `IHttpTransport` deben respetar `FHttpRequest.Credential` en cada tramo de la solicitud: un resultado vacío elimina `Authorization`, y siguen aplicándose las restricciones de redirección de origen y ruta. La autorización explícita de carga suministrada por el registro permanece separada de la resolución de credenciales del registro. Las consultas en una ruta de credencial exacta siguen estando dentro del alcance.

La autorización del resolvedor también se retiene cuando la decodificación porcentual de la ruta revela segmentos independientes `.` o `..`, incluidos separadores codificados. Los nombres de archivo codificados ordinarios y las rutas UTF-8 siguen siendo válidos.

El registro oficial debe reservar los nombres de paquete que comiencen por `vs-` para publicadores oficiales autorizados, incluida la creación de paquetes y las publicaciones posteriores. El nombre de paquete canónico de AsmJit es `vs-asmjit`; su ID de backend de servicio es `asmjit`. Aplique la reserva en la propiedad del servidor y en la autorización de publicación. Los clientes mantienen la validación genérica de nombres de paquete; un nombre de origen local o privado con este prefijo no es prueba de origen oficial.

<!-- docs-navigation -->

---

[VeroScript](../../../../../Resources/Docs/Developer/es-ES/index.md) · [en-US](../en-US/registry-protocol.md) · [de-DE](../de-DE/registry-protocol.md) · [es-ES](registry-protocol.md) · [fr-FR](../fr-FR/registry-protocol.md) · [it-IT](../it-IT/registry-protocol.md) · [ja-JP](../ja-JP/registry-protocol.md) · [ko-KR](../ko-KR/registry-protocol.md) · [pt-BR](../pt-BR/registry-protocol.md) · [ru-RU](../ru-RU/registry-protocol.md) · [zh-CN](../zh-CN/registry-protocol.md) · [zh-TW](../zh-TW/registry-protocol.md)
