# Report delle annotazioni Schema

`FSchema::TryValidateWithOptions` e `schema.validate_with_options` restituiscono errori e annotazioni; `TryIsValid`/`is_valid` è la modalità veloce senza annotazioni. Contribuiscono solo i rami valutati con successo. I rami falliti o non selezionati e i `$defs` inutilizzati non contribuiscono; `anyOf` raccoglie tutti i rami riusciti e `contains` tutti gli elementi corrispondenti. Un risultato Schema complessivamente non valido scarta le proprie annotazioni ma conserva gli errori.

I campi sono mappati come `InstancePointer → instance_pointer`, `SchemaLocation → schema_location`, `EvaluationPath → evaluation_path`, `Keyword → keyword`, `Value → value`. Contengono il JSON Pointer dell'istanza, l'URI assoluto della parola chiave, il percorso di valutazione incluso `$ref`, la parola chiave e il valore JSON esatto immutabile. I metadati includono `title`, `description`, `default`, `examples`, `deprecated`, `readOnly`, `writeOnly`, `format`, i metadati di contenuto applicabili e le normali parole chiave sconosciute. `contentSchema` viene raccolto solo insieme a `contentMediaType` per una stringa, senza decodifica o validazione implicita. `$comment` è escluso e `default` non modifica mai l'istanza.

Le annotazioni di valutazione includono array di nomi di proprietà per `properties`, `patternProperties`, `additionalProperties` e `unevaluatedProperties`; l'ultimo indice o `true` per `prefixItems`; gli indici corrispondenti o `true` per `contains`; e `true` per `items` e `unevaluatedItems` applicati. I contrassegni annidati non vengono fusi nelle istanze padre. L'ordine è ripetibile a parità di input e opzioni, ma leggi i dati per percorso/parola chiave anziché per indice fisso.

`FSchemaReportOptions` raccoglie le annotazioni per impostazione predefinita, con `MaxIssues=MaxAnnotations=256`. Gli intervalli sono 1–16384 per i problemi e 0–16384 per le annotazioni. Il troncamento delle annotazioni preserva la validità e imposta `bAnnotationsTruncated`/`bTruncated`; i rami falliti scartano i propri flag di troncamento. `MaxAnnotations=0` rileva comunque le annotazioni omesse; disabilita la raccolta con `bCollectAnnotations=false`. `Limits` e `FWork` coprono lavoro, byte delle annotazioni, nodi/profondità e annullamento. Un'esecuzione incompleta restituisce `false`, preserva il report e distingue `Cancelled`, `Limit` e `Allocation`. I valori del report sopravvivono agli schema, agli input e ai callback del resolver. Le validazioni concorrenti richiedono report separati.

`TryValidate` e `schema.validate` utilizzano le opzioni di annotazione predefinite; `MaxIssues`/`Limits` esistenti e `validate_with_limits` restano efficaci. Questo è il report stabile del modulo, non un albero verboso standard dichiarato. Negli script, `schema_report` espone `annotation_count`, `annotation` e `annotations_truncated`; `schema_report_options` espone `limits`, `max_issues`, `max_annotations`, `collect_annotations` e i relativi setter. Entry point controllato: `try_validate_schema_with_options(schema, value, options, &report, &error)`. Un normale errore preserva il report; l'annullamento e gli errori di recapito dei wrapper fanno comunque fallire l'esecuzione nativa.

```VeroScript
VS::Json::schema schema = VS::Json::compile_schema(VS::Json::parse("{\"title\":\"Count\",\"type\":\"integer\"}"));
VS::Json::schema_report_options options = VS::Json::schema_report_options();
options.set_max_annotations(16);
VS::Json::schema_report report = schema.validate_with_options(VS::Json::from_int(3), options);
print(report.annotation(0).get("value").as_string());
```

<!-- docs-navigation -->

---

[JSON](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../../en-US/Reference/schema-annotations.md) · [de-DE](../../de-DE/Reference/schema-annotations.md) · [es-ES](../../es-ES/Reference/schema-annotations.md) · [fr-FR](../../fr-FR/Reference/schema-annotations.md) · [it-IT](schema-annotations.md) · [ja-JP](../../ja-JP/Reference/schema-annotations.md) · [ko-KR](../../ko-KR/Reference/schema-annotations.md) · [pt-BR](../../pt-BR/Reference/schema-annotations.md) · [ru-RU](../../ru-RU/Reference/schema-annotations.md) · [zh-CN](../../zh-CN/Reference/schema-annotations.md) · [zh-TW](../../zh-TW/Reference/schema-annotations.md)
