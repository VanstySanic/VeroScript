# Referencia de JSON

Las capturas de valores en script siguen las reglas de enlaces de solo lectura de Core. Para llamar a un método nativo mutador sobre un valor de host capturado, usa una lambda `mutable` o una captura por referencia de un enlace escribible. Las capturas con inicialización y las variables estáticas locales usan la semántica habitual de Core.

`VeroScriptJson.h` proporciona una API de datos independiente en C++17 enlazada como `VeroScript::Json`; no se requiere ninguna VM. Instala el paquete nativo `vs-json` correspondiente antes de compilar scripts que usen `VS::Json`. La conversión de objetos en script requiere además el procesador de compilación del módulo; importar un catálogo de enlaces por sí solo no lo instala.

Los valores son instantáneas compartidas inmutables con seis tipos JSON, texto numérico original, comparación decimal exacta y conversión comprobada. Mutar un envoltorio solo se confirma en caso de éxito. Los lectores pueden compartir instantáneas; sincroniza la mutación del mismo envoltorio o constructor. `Try*` limpia el error en caso de éxito y conserva la salida en caso de fallo; los constructores y fábricas aún pueden lanzar errores de asignación. El texto de error puede estar vacío tras un fallo de asignación: inspecciona `FError::Code` e `Id()` (sin asignaciones). Las excepciones del callback de trabajo informan Callback; las excepciones del sumidero informan Sink, o Allocation en caso de fallo de asignación. Los tamaños e índices son `int64`. El límite predeterminado y estricto de profundidad del DOM es 256. `as_double` puede redondear; la conversión exacta debe solicitarse explícitamente.

Usa `FBuilder` para contenedores masivos en lugar de copias repetidas de instantáneas. Las copias comparten el estado del constructor; `TryFinish` lo cierra y `TryReset` lo reutiliza. Pointer (`FPointer`, RFC 6901), Patch (RFC 6902) y Merge Patch (RFC 7396) conservan valores exactos; la eliminación de la raíz se representa mediante `FDocument::bHasValue`.

`FReader::Feed` informa los bytes consumidos; conserva y vuelve a enviar el sufijo. Lee cada evento EventReady, marca el fragmento final y continúa hasta Done. Un `1` no final seguido de `2 ` es el número `12`. `Visit` despacha de forma síncrona; false pausa tras el evento actual sin repetirlo y las excepciones entran en Failed hasta el reinicio. Los contextos de visitante y trabajo se toman prestados únicamente para la llamada. `FWriter::Write` informa `bAccepted`; una vez aceptado, llama a Resume en lugar de reenviar. `0 + NeedOutput` indica contrapresión; `0 + Progress` es un error. Finish puede pausarse y es repetible tras finalizar. El flujo conserva el orden de entrada; usa DOM TryWrite para claves ordenadas.

Las opciones en script son copias por valor: `VS::Json::limits`, `parse_options`, `write_options`; actualiza una copia de límites devuelta con `set_limits`. Los límites exponen `input_bytes/output_bytes/token_bytes/nodes/depth/number_bytes/exponent/work_units` y sus establecedores. Los recuentos son `int64` no negativos; una profundidad mayor no supera el límite de 256. Las políticas de duplicados son 0 Reject, 1 KeepFirst, 2 KeepLast, 3 ReportAll; ReportAll es solo para lector/SAX, mientras que KeepFirst/KeepLast son exclusivas de DOM y FReader en flujo las rechaza antes del primer evento, y TokenBytes cubre el primer dígito de los números (JSON-01). El análisis admite `allow_leading_bom`; la escritura admite `pretty/sort_keys/indent` (0–16). Usa `parse_with_options`, `try_parse_with_options`, `write_with_options`, `make_reader_with_options`, `make_writer_with_options`.

Las funciones que no lanzan excepciones incluyen `try_parse`, `try_write`, `try_write_with_options`, `try_number`, `try_from_string`, `try_from_double`, `try_compile_pointer`, `try_as_int64/uint64/double/double_exact/bool/string`, `try_resolve`, `try_patch`, `try_merge_patch`. Las referencias de resultado preceden a la referencia de error final; las variantes con opciones siguen las declaraciones públicas documentadas. Los errores de datos ordinarios devuelven false, conservan los resultados y publican `VS::Json::error`; la cancelación o la imposibilidad de entregar envoltorios siguen haciendo fallar la llamada nativa. Los descriptores de acceso del error son `code/message/message_id/has_source/byte_offset/line/column/instance_pointer/patch_operation`.

`array_builder/object_builder` exponen `push/set/reserve/size/capacity/finish`, `reset_array/reset_object` y las formas try correspondientes. Los alias observan el mismo estado; finish devuelve un DOM independiente. Para `try_finish/size/capacity`, el resultado es la primera referencia y el error la última. El DOM también tiene `try_contains/try_keys`. Estados del lector de script: 0 NeedInput, 1 EventReady, 2 Done, 3 Failed; `event()` posee sus datos. Estados del escritor: 0 Active, 1 NeedOutput, 2 Done, 3 Failed; `write(event)` informa la aceptación, `take()` drena como máximo 64 KiB y luego `resume()` continúa. Comprueba `error()` tras un fallo y reinicia explícitamente.

Schema usa Draft 2020-12, restricciones numéricas exactas, referencias dinámicas y combinaciones no evaluadas. La coincidencia de patrones usa Unicode ECMAScript. Los metadatos de formato y contenido son anotaciones por defecto, sin decodificación implícita. `schema_options` proporciona URI de recuperación, límites y recuento de recursos; una recuperación vacía usa `urn:veroscript:json-schema:root`. `compile_schema_with_options(schema, options, resources)` recibe un objeto de URI a Schema. C++ puede tomar prestado un resolvedor síncrono durante la compilación; los esquemas compilados poseen los recursos resueltos. No se descarga ninguna referencia y el directorio de trabajo actual no las resuelve. El meta-Schema estándar y los ocho recursos de vocabulario están integrados.

La compilación y la validación comprueban cancelación, trabajo, nodos, texto y profundidad. La URI tiene un máximo de 64 KiB, el patrón de expresión regular 4096 bytes y las asignaciones retenidas de una ejecución de expresión regular 16 MiB; las protecciones de pila o pasos del host también pueden informar Limit. Los informes contienen entre 1 y 16384 incidencias, incluidos errores anidados; el truncamiento nunca significa éxito. `schema_report` expone `valid/truncated/size/issue`, con JSON `details`. Consulta las páginas temáticas para las opciones de informes y formatos.

Otras llamadas comprobadas son `try_compile_schema`, `try_validate_schema`, `try_compile_schema_with_options(value, options, resources, &schema, &error)`, `try_validate_schema_with_limits(schema, value, max_issues, limits, &report, &error)`, `try_compile_pointer_with_limits`, `pointer.try_resolve[_with_limits]` y `document.try_get`. Las raíces de documento ausentes conservan la salida y devuelven false. Los punteros compilados vuelven a comprobar los límites actuales de token, profundidad y trabajo al utilizarse.

- [Mapeo en C++](native-mapping.md)
- [Mapeo en script](script-mapping.md)
- [Mapeo polimórfico cerrado](polymorphic-mapping.md)
- [Informes de anotaciones de Schema](schema-annotations.md)
- [Formatos y dialectos de Schema](schema-formats.md)
- [Diagnósticos y localización](diagnostics.md)

```VeroScript
VS::Json::schema schema = VS::Json::compile_schema(VS::Json::parse("{\"type\":\"integer\",\"minimum\":0}"));
bool valid = schema.is_valid(VS::Json::from_number("1.0"));
VS::Json::schema_report report = schema.validate(VS::Json::from_string("bad"));
print(report.issue(0).get("keyword").as_string());
```

```cmake
find_package(VeroScriptJson 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Json)
```

`FSchemaOptions::MaxResources = 256`

<!-- docs-navigation -->

---

[JSON](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../../en-US/Reference/README.md) · [de-DE](../../de-DE/Reference/README.md) · [es-ES](README.md) · [fr-FR](../../fr-FR/Reference/README.md) · [it-IT](../../it-IT/Reference/README.md) · [ja-JP](../../ja-JP/Reference/README.md) · [ko-KR](../../ko-KR/Reference/README.md) · [pt-BR](../../pt-BR/Reference/README.md) · [ru-RU](../../ru-RU/Reference/README.md) · [zh-CN](../../zh-CN/Reference/README.md) · [zh-TW](../../zh-TW/Reference/README.md)
