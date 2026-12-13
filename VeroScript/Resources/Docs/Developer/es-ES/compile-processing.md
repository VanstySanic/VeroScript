# Procesamiento de compilación y metadatos de código fuente

Core proporciona procesadores de compilación nativos mediante `VeroScriptCompileProcessing.h`. Los procesadores transforman el código fuente, generan tipos y miembros, sustituyen declaraciones o cuerpos y adjuntan anotaciones y comentarios. El código generado sigue las comprobaciones ordinarias de visibilidad, genéricos y tipos. Las reglas de negocio pertenecen a la extensión.

## Registro y ciclo de vida

Registre entradas `FCompileProcessorDesc` en `FCompileProcessorRegistry`, invoque `Freeze()` y suministre el registro a través de `FCompileOptions::CompileProcessing.Registry`. Cada entrada declara identidad, versión, clave de configuración, orden, fases, suscripciones, operaciones permitidas y una factoría. Cada tarea de compilación crea sus propias instancias de procesador; una instancia persiste a lo largo de las fases de esa tarea. Los contextos de devolución de llamada y las vistas de AST son prestados únicamente durante la devolución de llamada. Capture un propietario compartido en la factoría cuando el código nativo o la configuración necesiten conservar el ciclo de vida.

Las suscripciones coincidentes invocan cada procesador una vez por evento. Los procesadores se ejecutan según `Order` y después por `ProcessorId`. El orden no legaliza operaciones en conflicto. Las anotaciones desconocidas permanecen como metadatos ordinarios. `FAnnotationProcessorRegistry` utiliza la misma canalización transaccional: los métodos se añaden en `Members` y los valores predeterminados se completan en `Bodies` después de haber enlazado las implementaciones de usuario.

## Fases y operaciones

| Fase | Entrada y operaciones |
| --- | --- |
| RawSource | Texto original; `EditSource` puede traducir sintaxis personalizada o importaciones |
| ActiveSource | Texto preprocesado; `EditSource` conserva las importaciones y los límites de preprocesamiento |
| Types | Esquemas de declaración; añadir o sustituir tipos, interfaces, enumeraciones y alias |
| Members | Tipos registrados; añadir o sustituir miembros, funciones y variables globales |
| Bodies | Implementaciones enlazadas; `CompleteBody`, `ReplaceBody` y `SetMetadata` |

`Types` precede al enlace de alias y herencia. `Members` precede al enlace de implementaciones entre archivos y al análisis sintáctico diferido de cuerpos. `Bodies` no puede cambiar el diseño ni las firmas. Las declaraciones generadas y los metadatos adjuntos no disparan recursivamente procesadores; las fases posteriores pueden consultarlos.

`AddDeclaration` utiliza `FCompileScope` con módulo, espacio de nombres, `OwnerId` de tipo opcional y el `Snapshot` actual; no tiene `TargetId`. Las sustituciones identifican un destino actual y conservan el tipo de declaración, el nombre y la aridad genérica. `CompleteBody` rellena un cuerpo ausente; los métodos virtuales puros y las declaraciones eliminadas no pueden recibir cuerpos, salvo la regla existente del lenguaje para destructores virtuales puros. El núcleo rechaza destinos obsoletos, ediciones en conflicto y operaciones padre/hijo incompatibles antes de aplicar un lote.

`FCompileMetadata` distingue las colecciones omitidas de las colecciones explícitamente vacías. La sustitución conserva la documentación de declaración no afectada y elimina los metadatos secundarios obsoletos. Los rangos de `EditSource` utilizan bytes UTF-8; las correspondencias conservan los orígenes y el texto generado sin correspondencia se ancla al origen de la operación. `ActiveSource` no puede introducir directivas de preprocesamiento ni alterar la secuencia de importaciones resuelta.

## Metadatos, almacenamiento en caché y paquetes

Los metadatos de origen serializados comparten rutas e identificadores repetidos mediante referencias de cadena locales a la instantánea. Se conservan todos los valores, identidades, posiciones y correspondencias de origen; el límite de bytes codificados sigue siendo de 64 MiB, con un límite independiente de 512 MiB para las cargas útiles de cadenas expandidas. El lector también acepta el formato anterior de metadatos con cadenas literales. Las huellas de preparación, el bytecode y los paquetes utilizan el mismo códec; recompile Core y los backends nativos coincidentes cuando cambie la identidad de implementación.

`VeroScriptSourceMetadata.h` es propietario de las instantáneas inmutables de documentos, declaraciones, comentarios y anotaciones. Los argumentos de anotación conservan indicadores, tipos escalares, grupos anidados, duplicados, texto y rangos. `RegisterAnnotation` puede registrar documentación sin comportamiento ejecutable. Los objetos de información de reflexión exponen anotaciones, comentarios, documentación, declaraciones y metadatos de origen; el acceso a metadatos no concede acceso a reflexión ejecutable.

`CommentRetention` selecciona `Full`, `Documentation` o `NoComments`. Las anotaciones y la documentación registrada de forma independiente sobreviven a `NoComments`. `Unavailable` significa que falta la información de origen. Las instantáneas inmutables antiguas siguen siendo legibles después de una recarga en caliente.

`FCompileResult::PreparedProgram` conserva las declaraciones preparadas, orígenes, operaciones y huellas de dependencias. Revalide con `MatchesHost`, `MatchesProcessing` y `MatchesDependencies`; incluya también código fuente, superposiciones, macros, importaciones y opciones normales de compilación en la clave de caché del host. Los procesadores no almacenables en caché no deben reutilizar resultados preparados entre tareas. La preparación directa de AST no puede recrear transformaciones de código fuente ni clonar el estado del procesador.

Los paquetes con genéricos abiertos guardan plantillas transformadas, operaciones y metadatos del productor. Los consumidores reproducen `Types`, `Members` y `Bodies` sin cargar los procesadores del productor. El código cerrado utiliza bytecode del paquete; la sustitución genérica sigue siendo sustitución ordinaria del lenguaje. Regenere los artefactos de desarrollo anteriores cuando cambie el contrato.

La cancelación es cooperativa. Los procesadores comprueban `CheckCancelled` durante trabajos prolongados; `ReadDependency` registra recursos presentes y ausentes. Core limita eventos, operaciones, texto generado y metadatos. Las devoluciones de llamada nativas bloqueantes requieren cooperación del host. Interop, las herramientas y AOT deben consumir el mismo resultado preparado; JIT ejecuta su código de negocio compilado.

Ejemplos: [procesadores nativos](../../../Examples/CompileProcessing/main.cpp), [extensiones de script](script-compile-extensions.md).

## Coincidencia de nombres de anotación

Utilice `FAnnotationDefinition::CaseSensitive = false`, el último argumento de `FHostBindingRegistry::RegisterAnnotation` o `annotation_definition.case_sensitive = false` en script para activarlo por definición. El JSON del catálogo de enlaces utiliza `caseSensitive`; C Interop utiliza `VS_INTEROP_ANNOTATION_NAME_IGNORE_CASE` en `name_flags`, C# utiliza `CaseSensitive` y Python `case_sensitive`. Los descriptores de extensiones nativas transportan la misma política. El plegado de nombres es ASCII e independiente de la configuración regional. Se rechazan los registros activos cuyos nombres aceptados se solapen, incluidas variantes con distinta grafía cuando cualquiera de los registros ignora mayúsculas y minúsculas. La identidad de definición y todas las huellas de procesamiento y entorno incluyen la política; el bytecode y las bibliotecas conservan la definición del productor, incluidas las plantillas genéricas abiertas. Un registro del consumidor no cambia la política de una anotación ya compilada. Recompile los artefactos de desarrollo tras un cambio en el contrato de metadatos.

## Propiedad de integración

`FCompileResult::PreparedProgram` es el resultado de preparación compartido. `Session` de C++ expone `SetCompileProcessing`; los hosts de generación de código pasan `FCodegenOptions::CompileProcessing`; las opciones de análisis y protocolo de Tooling transportan la misma configuración. Los hosts nativos de Interop pueden crear un servicio de procesamiento opaco mediante `CreateCompileProcessingService` en `VeroScriptInteropCompileProcessing.h`. Estos son puntos de integración existentes, no un plan futuro exclusivo del núcleo.

Proporcione los registros y propietarios nativos explícitamente. Una CLI ordinaria no descubre automáticamente factorías arbitrarias de procesadores nativos; las extensiones de script y los módulos nativos seleccionados explícitamente utilizan sus rutas de cargador configuradas. Los consumidores no deben volver a ejecutar procesadores para un programa ya preparado ni recrear declaraciones analizando comentarios. JIT ejecuta el código de negocio resultante. La aceptación de plataforma y aplicación sigue siendo una responsabilidad independiente.


## Declaraciones con ámbito y generación de bloques

Las vistas de declaración incluyen `ScopeId`, `ParentScopeId`, `bLocal`, `bNested` y su propietario semántico. `FCompileProcessingContext::Blocks` es una vista prestada y de solo lectura de bloques y anclas de instrucciones válida durante la devolución de llamada. Añada tipos locales o alias en `Types` usando `FCompileScope::ScopeId` e `InsertionBeforeId`; utilice el ancla final del bloque para un bloque vacío o para añadir al final. Los campos de módulo y propietario conservan su significado existente.

Los procesadores de script utilizan `context.blocks()` y `context.block_scope(scope_id, before_id)`. Los registros de bloque y ancla exponen métodos de consulta (`scope_id()`, `statements()`, `id()`, `range()`); los rangos de origen conservan sus campos de valor normales. No construya registros de ámbito ni desplazamientos arbitrarios para eludir la validación de instantáneas.

El orden en un ancla compartida es determinista. Una declaración es visible a partir de su punto de inserción. Sustituir un cuerpo o declaración contenedor entra en conflicto con operaciones sobre sus anclas antiguas. Completar o sustituir un cuerpo reconstruye su catálogo de declaraciones locales. Los descendientes generados pasan por comprobaciones normales sin otra ronda de procesadores; la instanciación genérica sustituye declaraciones preparadas sin volver a ejecutar procesadores. Las identidades de ámbito, las operaciones generadas, los catálogos hijos y la propiedad viajan a través de VSBC y bibliotecas. Recompile los artefactos de desarrollo cuando cambie la identidad de diseño.

## Lotes de adición de declaraciones y referencias de propietario

En `Private/Processing/VeroScriptDeclarationProcessing.cpp`, la ruta `DeclarationAppendsOnly` de la fase `Members` exige que cada operación sea `AddDeclaration`, con `TargetId` y `ScopeId` vacíos. Permite funciones auxiliares a nivel de espacio de nombres sin `OwnerId` intercaladas con miembros de propietarios `class`/`struct`/`interface` ya presentes en la instantánea de declaraciones validada. Esto no relaja las comprobaciones de fase, instantánea, módulo escribible o conflictos, ni convierte a un propietario recién generado en un destino dentro de la instantánea antigua.

`ReuseOwners` toma prestada esa instantánea únicamente mientras las direcciones de almacenamiento de `P.Classes`, `P.Structs` y `P.Interfaces` permanecen sin cambios. Un cuerpo auxiliar generado puede añadir tipos locales y hacer crecer estos contenedores; tras cambios de almacenamiento, reconstruya las referencias con `Collect(P)`. No conserve punteros de declaración o AST a través de dicho crecimiento. Revise funciones auxiliares y miembros de espacio de nombres mezclados, propietarios genéricos, llamadas virtuales/de interfaz y declaraciones locales; `FInterleavedAppendGenerator` en `Private/Tests/VeroScriptCompileProcessingTests.cpp` proporciona escenarios fuente. Su presencia no constituye un resultado de prueba.

<!-- docs-navigation -->

---

[Documentación para desarrolladores](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/es-ES/index.md)

Idioma: [en-US](../en-US/compile-processing.md) · [de-DE](../de-DE/compile-processing.md) · [es-ES](compile-processing.md) · [fr-FR](../fr-FR/compile-processing.md) · [it-IT](../it-IT/compile-processing.md) · [ja-JP](../ja-JP/compile-processing.md) · [ko-KR](../ko-KR/compile-processing.md) · [pt-BR](../pt-BR/compile-processing.md) · [ru-RU](../ru-RU/compile-processing.md) · [zh-CN](../zh-CN/compile-processing.md) · [zh-TW](../zh-TW/compile-processing.md)
