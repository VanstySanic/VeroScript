# Schema-Annotationsberichte

`FSchema::TryValidateWithOptions` / `schema.validate_with_options` liefern Fehler und Annotationen zurück; `TryIsValid`/`is_valid` ist der schnelle Modus ohne Annotationen. Nur ausgewertete erfolgreiche Zweige tragen bei. Fehlgeschlagene oder nicht gewählte Zweige sowie ungenutzte `$defs` tragen nicht bei; `anyOf` sammelt alle erfolgreichen Zweige und `contains` alle passenden Elemente. Ein insgesamt ungültiges Schema-Ergebnis verwirft seine Annotationen, behält aber die Fehler bei.

Felder werden wie folgt abgebildet: `InstancePointer → instance_pointer`, `SchemaLocation → schema_location`, `EvaluationPath → evaluation_path`, `Keyword → keyword`, `Value → value`. Sie enthalten den Instanz-JSON-Pointer, die absolute Schlüsselwort-URI, den Auswertungspfad einschließlich `$ref`, das Schlüsselwort und den unveränderlichen exakten JSON-Wert. Metadaten umfassen `title`/`description`/`default`/`examples`/`deprecated`/`readOnly`/`writeOnly`/`format`, zutreffende Inhaltsmetadaten und gewöhnliche unbekannte Schlüsselwörter. `contentSchema` wird nur zusammen mit `contentMediaType` für eine Zeichenkette gesammelt, ohne implizite Dekodierung oder Validierung. `$comment` wird ausgeschlossen und `default` ändert die Instanz niemals.

Auswertungsannotationen umfassen Eigenschaftsnamen-Arrays für `properties`/`patternProperties`/`additionalProperties`/`unevaluatedProperties`; den letzten Index oder `true` für `prefixItems`; passende Indizes oder `true` für `contains`; sowie `true` für angewendetes `items`/`unevaluatedItems`. Verschachtelte Markierungen werden nicht in übergeordnete Instanzen zusammengeführt. Die Reihenfolge ist bei identischen Eingaben und Optionen reproduzierbar, sollte aber über Pfad und Schlüsselwort statt über einen festen Index gelesen werden.

`FSchemaReportOptions` sammelt standardmäßig Annotationen mit `MaxIssues=MaxAnnotations=256`. Der Bereich für Issues ist 1–16384, für Annotationen 0–16384. Eine Kürzung von Annotationen bewahrt die Gültigkeit und setzt `bAnnotationsTruncated`/`bTruncated`; fehlgeschlagene Zweige verwerfen ihre Kürzungs-Flags. `MaxAnnotations=0` erkennt dennoch ausgelassene Annotationen; deaktivieren Sie die Sammlung mit `bCollectAnnotations=false`. `Limits`/`FWork` decken Arbeit, Annotationsbytes, Knoten/Tiefe und Abbruch ab. Eine unvollständige Ausführung gibt `false` zurück, bewahrt den Bericht und unterscheidet `Cancelled`/`Limit`/`Allocation`. Berichtswerte überleben Schemata, Eingaben und Resolver-Callbacks. Nebenläufige Validierungen erfordern getrennte Berichte.

`TryValidate`/`schema.validate` verwenden die Standard-Annotationsoptionen; bestehende `MaxIssues`/`Limits` und `validate_with_limits` bleiben wirksam. Dies ist der stabile Bericht des Moduls, kein beanspruchter standardisierter Verbose-Baum. Im Skript stellt `schema_report` die Methoden `annotation_count`/`annotation`/`annotations_truncated` bereit; `schema_report_options` stellt `limits`/`max_issues`/`max_annotations`/`collect_annotations` sowie Setter bereit. Geprüfter Einstiegspunkt: `try_validate_schema_with_options(schema, value, options, &report, &error)`. Ein gewöhnlicher Fehler bewahrt den Bericht; Abbruch und Fehler bei der Wrapper-Auslieferung lassen die native Ausführung dennoch fehlschlagen.

```VeroScript
VS::Json::schema schema = VS::Json::compile_schema(VS::Json::parse("{\"title\":\"Count\",\"type\":\"integer\"}"));
VS::Json::schema_report_options options = VS::Json::schema_report_options();
options.set_max_annotations(16);
VS::Json::schema_report report = schema.validate_with_options(VS::Json::from_int(3), options);
print(report.annotation(0).get("value").as_string());
```

<!-- docs-navigation -->

---

[JSON](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../../en-US/Reference/schema-annotations.md) · [de-DE](schema-annotations.md) · [es-ES](../../es-ES/Reference/schema-annotations.md) · [fr-FR](../../fr-FR/Reference/schema-annotations.md) · [it-IT](../../it-IT/Reference/schema-annotations.md) · [ja-JP](../../ja-JP/Reference/schema-annotations.md) · [ko-KR](../../ko-KR/Reference/schema-annotations.md) · [pt-BR](../../pt-BR/Reference/schema-annotations.md) · [ru-RU](../../ru-RU/Reference/schema-annotations.md) · [zh-CN](../../zh-CN/Reference/schema-annotations.md) · [zh-TW](../../zh-TW/Reference/schema-annotations.md)
