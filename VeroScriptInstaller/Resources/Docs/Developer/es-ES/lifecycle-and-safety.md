# Ciclo de vida y seguridad del instalador

## Componentes y preparación

`Core/` gestiona la validación de manifiestos, los archivos de lotes, los metadatos de paquetes, la seguridad de rutas,
la información de plataforma, los reintentos y el motor de instalación. `App/` gestiona el anfitrión gráfico
y el progreso localizado. `Tool/` gestiona los puntos de entrada de lotes y compilación. El núcleo es
utilizable sin la aplicación gráfica.

La instalación prepara cada componente seleccionado, verifica los archivos copiados, escribe un
registro de instalación y confirma la transición. El registro rastrea la identidad del producto,
las raíces de componentes, los archivos propios, la huella digital del manifiesto y la mutación de PATH
en tiempo de ejecución.

Antes de modificar PATH o los directorios activos de componentes, el motor escribe un
diario de transacción atómico junto a cada raíz de componente afectada y mantiene un
bloqueo de transacción exclusivo por directorio padre.

`LoadRecordAsync` lee el registro de instalación y el estado de la transacción sin modificarlos. Seleccione Recuperar instalación en el asistente o ejecute el comando `recover --record <path>` de Tool del instalador para recuperar explícitamente una transacción pendiente. Un bloqueo exclusivo protege cada directorio padre de componente afectado. Los cambios de PATH en Windows también comparten un bloqueo por usuario. La recuperación vuelve a comprobar el diario seleccionado bajo los bloqueos. La reversión elimina un destino activo únicamente cuando su marcador pertenece a esa transacción. La reversión de PATH en Windows compara el texto sin procesar y el tipo de registro y requiere una escritura registrada. La recuperación preserva ediciones posteriores y valores cuya escritura no puede confirmarse. El marcador de confirmación duradera gobierna la limpieza y se elimina al final.

La instalación comprueba tanto las raíces de destino seleccionadas como, cuando se proporciona,
la raíz que contiene `ExistingInstallRecordPath` antes de cargar el registro antiguo.
Esto también gestiona el reintento de una reubicación interrumpida con un nuevo destino
diferente. Los estados de transacción son `prepared`, `committed` y `rolledback`;
los diarios terminales son marcadores de limpieza y no deben volver a reproducir cambios anteriores de PATH.

## Límites de seguridad

Las raíces de destino no pueden superponerse con la carga útil protegida ni entre sí. Los destinos
administrados y sus ancestros se comprueban en busca de enlaces. Las rutas relativas se resuelven
bajo su raíz prevista; el recorrido de directorios, los escapes absolutos, las entradas ajenas y
la propiedad ambigua fallan de forma segura. Las operaciones reintentadas del sistema de archivos no deben convertir una
operación parcial en éxito.

## Reparación, reubicación y desinstalación

El instalador compara los archivos de usuario copiados con los originales después de mover el árbol antiguo y de nuevo antes de la confirmación duradera. Una diferencia cancela la operación y la recuperación conserva los originales más recientes. La limpieza confirmada elimina únicamente los archivos cubiertos por el registro de instalación anterior. Mantiene los originales no administrados en la copia de seguridad hermana e informa de su ruta, ya que un programa externo aún puede escribir a través de un identificador abierto. El registro anterior de Aplicaciones instaladas conserva su marcador de propiedad hasta la confirmación para que la reversión pueda restaurar sus campos administrados.

La reparación requiere la misma versión de producto, plataforma, arquitectura y huella digital del manifiesto
registradas por la instalación. La reubicación valida los registros existentes y
hermanos, la propiedad, la seguridad del destino y las rutas preparadas antes de mover.
La desinstalación prepara primero todos los archivos no propios, luego elimina la entrada de PATH propia y
confirma cada componente como una única transacción recuperable. Elimina únicamente los archivos registrados
y las entradas de PATH propias, y preserva los archivos no propios. Los fallos anteriores al
marcador de confirmación duradera activan la reversión; una reversión fallida conserva su diario
y sus copias de seguridad para un intento posterior de recuperación. Después de la confirmación duradera, los fallos de limpieza de copias de seguridad o
diarios no notifican la instalación correcta como fallida.

No elimine manualmente los diarios de transacción, los directorios de preparación ni las copias de seguridad mientras
una operación esté activa o pendiente de recuperación. Vuelva a abrir la misma operación de producto
usando el registro o la raíz original. Si la recuperación sigue fallando, conserve esos archivos e
inspeccione el error notificado del sistema de archivos o de PATH antes de reintentar.

## Seguridad de perfiles de shell en Unix (`INSTALL-01`)

En Linux y macOS, las actualizaciones de PATH en perfiles de shell aplican los siguientes contratos de transacción:

- **Bloqueo por ruta real canónica**: Las rutas de perfil se canonizan a través de enlaces simbólicos (por ejemplo `/var` -> `/private/var` en macOS) antes de adquirir el bloqueo por perfil y escribir, evitando bloqueos divididos o escapes por enlace simbólico.
- **Registros de operación persistentes**: Los diagnósticos de mutación y recuperación de perfiles se vacían a registros persistentes del instalador en lugar de permanecer únicamente en la salida transitoria de consola.
- **Preservación de ediciones externas**: Las actualizaciones vuelven a leer y combinan las ediciones externas realizadas fuera del bloque administrado por el instalador en lugar de sobrescribir las personalizaciones del usuario.
- **Restauración de desinstalación ante cambios de `$SHELL`**: La desinstalación localiza y restaura la ruta exacta de perfil registrada en el momento de la instalación en lugar de depender únicamente del `$SHELL` actual, eliminando únicamente el bloque de PATH propiedad del instalador incluso si el usuario cambió de shell.

## Cobertura de regresión

El conjunto de pruebas cubre instalación, actualización, reubicación, eliminación de componentes opcionales,
reparación y desinstalación, incluida la preservación de archivos de usuario y la propiedad de PATH.
Los casos de recuperación incluyen reconciliación de diarios con múltiples padres, diarios terminales
obsoletos, carga de registros antes del inicio de la operación en GUI y reubicación
reintentada a través de la raíz del registro anterior. Siga el
[procedimiento de validación de publicaciones](release-validation.md) para validar el candidato,
registrar sus resultados y distinguir las pruebas del motor de las pruebas manuales de GUI.

<!-- docs-navigation -->

---

[Documentación para desarrolladores](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/es-ES/index.md)

Idioma: [en-US](../en-US/lifecycle-and-safety.md) · [de-DE](../de-DE/lifecycle-and-safety.md) · [es-ES](lifecycle-and-safety.md) · [fr-FR](../fr-FR/lifecycle-and-safety.md) · [it-IT](../it-IT/lifecycle-and-safety.md) · [ja-JP](../ja-JP/lifecycle-and-safety.md) · [ko-KR](../ko-KR/lifecycle-and-safety.md) · [pt-BR](../pt-BR/lifecycle-and-safety.md) · [ru-RU](../ru-RU/lifecycle-and-safety.md) · [zh-CN](../zh-CN/lifecycle-and-safety.md) · [zh-TW](../zh-TW/lifecycle-and-safety.md)
