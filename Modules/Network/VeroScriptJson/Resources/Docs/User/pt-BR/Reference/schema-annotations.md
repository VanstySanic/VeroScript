# Relatórios de anotações de Schema

`FSchema::TryValidateWithOptions` / `schema.validate_with_options` retornam erros e anotações; TryIsValid/is_valid é o modo rápido sem anotações. Somente ramos avaliados bem-sucedidos contribuem. Ramos com falha ou não selecionados e $defs não usados não contribuem; anyOf coleta todos os ramos bem-sucedidos e contains coleta todos os elementos correspondentes. Um resultado geral inválido de Schema descarta suas anotações, mas retém os erros.

Os campos mapeiam como `InstancePointer → instance_pointer`, `SchemaLocation → schema_location`, `EvaluationPath → evaluation_path`, `Keyword → keyword`, `Value → value`. Eles contêm o JSON Pointer da instância, a URI absoluta da palavra-chave, o caminho de avaliação incluindo $ref, a palavra-chave e o valor JSON exato imutável. Metadados incluem title/description/default/examples/deprecated/readOnly/writeOnly/format, metadados de conteúdo aplicáveis e palavras-chave desconhecidas comuns. contentSchema é coletado apenas junto com contentMediaType para uma string, sem decodificação nem validação implícita. $comment é excluído e default nunca altera a instância.

Anotações de avaliação incluem arrays de nomes de propriedades para properties/patternProperties/additionalProperties/unevaluatedProperties; o último índice ou true para prefixItems; índices correspondentes ou true para contains; e true para items/unevaluatedItems aplicados. Marcações aninhadas não se mesclam em instâncias pai. A ordem é repetível para entradas e opções idênticas, mas leia por caminho/palavra-chave em vez de índice fixo.

FSchemaReportOptions coleta por padrão, com MaxIssues=MaxAnnotations=256. Problemas variam de 1 a 16384, anotações de 0 a 16384. O truncamento de anotações preserva a validade e define bAnnotationsTruncated/bTruncated; ramos com falha descartam seus sinalizadores de truncamento. MaxAnnotations=0 ainda detecta anotações omitidas; desabilite a coleta com bCollectAnnotations=false. Limits/FWork cobrem trabalho, bytes de anotações, nós/profundidade e cancelamento. Uma execução incompleta retorna false, preserva o relatório e distingue Cancelled/Limit/Allocation. Valores de relatório sobrevivem a schemas, entradas e callbacks de resolvedor. Validações simultâneas exigem relatórios separados.

TryValidate/schema.validate usam opções padrão de anotação; MaxIssues/Limits existentes e validate_with_limits continuam em vigor. Este é o relatório estável do módulo, não uma árvore verbosa padrão reivindicada. No script, schema_report expõe annotation_count/annotation/annotations_truncated; schema_report_options expõe limits/max_issues/max_annotations/collect_annotations e seus setters. Entrada verificada: try_validate_schema_with_options(schema, value, options, &report, &error). Falha comum preserva o relatório; cancelamento e falhas de entrega de wrapper ainda falham a execução nativa.

```VeroScript
VS::Json::schema schema = VS::Json::compile_schema(VS::Json::parse("{\"title\":\"Count\",\"type\":\"integer\"}"));
VS::Json::schema_report_options options = VS::Json::schema_report_options();
options.set_max_annotations(16);
VS::Json::schema_report report = schema.validate_with_options(VS::Json::from_int(3), options);
print(report.annotation(0).get("value").as_string());
```

<!-- docs-navigation -->

---

[JSON](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../../en-US/Reference/schema-annotations.md) · [de-DE](../../de-DE/Reference/schema-annotations.md) · [es-ES](../../es-ES/Reference/schema-annotations.md) · [fr-FR](../../fr-FR/Reference/schema-annotations.md) · [it-IT](../../it-IT/Reference/schema-annotations.md) · [ja-JP](../../ja-JP/Reference/schema-annotations.md) · [ko-KR](../../ko-KR/Reference/schema-annotations.md) · [pt-BR](schema-annotations.md) · [ru-RU](../../ru-RU/Reference/schema-annotations.md) · [zh-CN](../../zh-CN/Reference/schema-annotations.md) · [zh-TW](../../zh-TW/Reference/schema-annotations.md)
