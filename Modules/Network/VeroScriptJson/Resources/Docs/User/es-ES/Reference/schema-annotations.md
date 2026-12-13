# Informes de anotaciones de Schema

`FSchema::TryValidateWithOptions` / `schema.validate_with_options` devuelven errores y anotaciones; TryIsValid/is_valid es el modo rápido sin anotaciones. Solo contribuyen las ramas evaluadas con éxito. Las ramas fallidas o no seleccionadas y los $defs no usados no contribuyen; anyOf recopila todas las ramas exitosas y contains todos los elementos coincidentes. Un resultado general de Schema no válido descarta sus anotaciones pero conserva los errores.

Los campos se mapean como `InstancePointer → instance_pointer`, `SchemaLocation → schema_location`, `EvaluationPath → evaluation_path`, `Keyword → keyword`, `Value → value`. Contienen el JSON Pointer de instancia, la URI absoluta de la palabra clave, la ruta de evaluación incluido $ref, la palabra clave y el valor JSON exacto inmutable. Los metadatos incluyen title/description/default/examples/deprecated/readOnly/writeOnly/format, los metadatos de contenido aplicables y palabras clave desconocidas ordinarias. contentSchema solo se recopila junto a contentMediaType para una cadena, sin decodificación ni validación implícitas. $comment se excluye y default nunca modifica la instancia.

Las anotaciones de evaluación incluyen arreglos de nombres de propiedad para properties/patternProperties/additionalProperties/unevaluatedProperties; el último índice de prefixItems o true; los índices coincidentes de contains o true; y true para items/unevaluatedItems aplicados. Las marcas anidadas no se fusionan en las instancias padre. El orden es repetible para entradas y opciones idénticas, pero conviene leer por ruta o palabra clave en lugar de por índice fijo.

FSchemaReportOptions recopila por defecto, con MaxIssues=MaxAnnotations=256. El rango de incidencias es 1–16384 y el de anotaciones 0–16384. El truncamiento de anotaciones conserva la validez y establece bAnnotationsTruncated/bTruncated; las ramas fallidas descartan sus indicadores de truncamiento. MaxAnnotations=0 sigue detectando anotaciones omitidas; deshabilita la recopilación con bCollectAnnotations=false. Limits/FWork cubren trabajo, bytes de anotaciones, nodos/profundidad y cancelación. Una ejecución incompleta devuelve false, conserva el informe y distingue Cancelled/Limit/Allocation. Los valores del informe sobreviven a los esquemas, entradas y callbacks del resolvedor. Las validaciones concurrentes requieren informes separados.

TryValidate/schema.validate usan las opciones de anotación predeterminadas; los MaxIssues/Limits existentes y validate_with_limits siguen vigentes. Este es el informe estable del módulo, no un árbol detallado estándar declarado. En script, schema_report expone annotation_count/annotation/annotations_truncated; schema_report_options expone limits/max_issues/max_annotations/collect_annotations y sus establecedores. Entrada comprobada: try_validate_schema_with_options(schema, value, options, &report, &error). Un fallo ordinario conserva el informe; la cancelación y los fallos de entrega de envoltorios siguen haciendo fallar la ejecución nativa.

```VeroScript
VS::Json::schema schema = VS::Json::compile_schema(VS::Json::parse("{\"title\":\"Count\",\"type\":\"integer\"}"));
VS::Json::schema_report_options options = VS::Json::schema_report_options();
options.set_max_annotations(16);
VS::Json::schema_report report = schema.validate_with_options(VS::Json::from_int(3), options);
print(report.annotation(0).get("value").as_string());
```

<!-- docs-navigation -->

---

[JSON](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/es-ES/index.md)

[en-US](../../en-US/Reference/schema-annotations.md) · [de-DE](../../de-DE/Reference/schema-annotations.md) · [es-ES](schema-annotations.md) · [fr-FR](../../fr-FR/Reference/schema-annotations.md) · [it-IT](../../it-IT/Reference/schema-annotations.md) · [ja-JP](../../ja-JP/Reference/schema-annotations.md) · [ko-KR](../../ko-KR/Reference/schema-annotations.md) · [pt-BR](../../pt-BR/Reference/schema-annotations.md) · [ru-RU](../../ru-RU/Reference/schema-annotations.md) · [zh-CN](../../zh-CN/Reference/schema-annotations.md) · [zh-TW](../../zh-TW/Reference/schema-annotations.md)
