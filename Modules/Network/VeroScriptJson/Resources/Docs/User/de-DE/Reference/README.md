# JSON-Referenz

Wert-Captures in Skripten folgen den schreibgeschützten Bindungsregeln von Core. Um eine mutierende native Methode auf einem erfassten Host-Wert aufzurufen, verwenden Sie ein `mutable`-Lambda oder ein Referenz-Capture einer beschreibbaren Bindung. Initialisierungs-Captures und lokale Statics nutzen die reguläre Core-Semantik.

`VeroScriptJson.h` stellt eine unabhängige C++17-Daten-API bereit, die als `VeroScript::Json` gelinkt wird; es ist keine VM erforderlich. Installieren Sie das passende native Paket `vs-json`, bevor Sie Skripte kompilieren, die `VS::Json` verwenden. Die Konvertierung von Skriptobjekten erfordert zusätzlich den Modul-Kompilierungsprozessor; das bloße Importieren eines Binding-Katalogs installiert diesen nicht.

Werte sind unveränderliche gemeinsam genutzte Momentaufnahmen mit sechs JSON-Arten, ursprünglichem Zahlentext, exaktem Dezimalvergleich und geprüfter Konvertierung. Das Mutieren eines Wrappers committet nur bei Erfolg. Leser dürfen Momentaufnahmen teilen; synchronisieren Sie Mutationen desselben Wrappers oder Builders. `Try*` löscht den Fehler bei Erfolg und bewahrt die Ausgabe im Fehlerfall; Konstruktoren und Factories können weiterhin Allokationsfehler werfen. Der Fehlertext kann nach einem Allokationsfehler leer sein: prüfen Sie `FError::Code` und das allokationsfreie `Id()`. Ausnahmen in Work-Callbacks melden `Callback`; Ausnahmen in Sinks melden `Sink` bzw. `Allocation` bei Allokationsfehler. Größen und Indizes sind `int64`. Das Standard- und das harte DOM-Tiefenlimit liegen bei 256. `as_double` kann runden; exakte Konvertierung muss ausdrücklich angefordert werden.

Verwenden Sie `FBuilder` für große Container statt wiederholter Momentaufnahmekopien. Kopien teilen sich den Builder-Zustand; `TryFinish` schließt ihn und `TryReset` verwendet ihn wieder. Pointer (`FPointer`, RFC 6901), Patch (RFC 6902) und Merge Patch (RFC 7396) bewahren exakte Werte; das Entfernen der Wurzel wird durch `FDocument::bHasValue` dargestellt.

`FReader::Feed` meldet verbrauchte Bytes; behalten Sie den Suffix und reichen Sie ihn erneut ein. Lesen Sie jedes `EventReady`-Ereignis, markieren Sie den letzten Chunk und fahren Sie bis `Done` fort. Ein nicht-finales `1` gefolgt von `2 ` ist die Zahl `12`. `Visit` ruft synchron auf; `false` pausiert nach dem aktuellen Ereignis, ohne es zu wiederholen, Ausnahmen versetzen in `Failed` bis zum Zurücksetzen. Visitor- und Work-Kontexte werden nur für den Aufruf entliehen. `FWriter::Write` meldet `bAccepted`; rufen Sie nach Annahme `Resume` auf statt erneut einzureichen. `0 + NeedOutput` bedeutet Backpressure; `0 + Progress` ist ein Fehler. `Finish` kann pausieren und ist nach Abschluss wiederholbar. Streaming bewahrt die Eingabereihenfolge; verwenden Sie DOM-`TryWrite` für sortierte Schlüssel.

Skriptoptionen sind Wertekopien: `VS::Json::limits`, `parse_options`, `write_options`; aktualisieren Sie eine zurückgegebene Limits-Kopie mit `set_limits`. Limits stellen `input_bytes`/`output_bytes`/`token_bytes`/`nodes`/`depth`/`number_bytes`/`exponent`/`work_units` sowie Setter bereit. Zähler sind nicht-negative `int64`; eine höhere Tiefe umgeht 256 nicht. Duplikatrichtlinien sind `0 Reject`, `1 KeepFirst`, `2 KeepLast`, `3 ReportAll`; `ReportAll` gilt nur für Reader/SAX, während `KeepFirst`/`KeepLast` reine DOM-Richtlinien sind und vom Streaming-`FReader` vor dem ersten Ereignis abgelehnt werden, und `TokenBytes` umfasst die erste Ziffer von Zahlen (`JSON-01`). Beim Parsen wird `allow_leading_bom` unterstützt; beim Schreiben `pretty`/`sort_keys`/`indent` (0–16). Verwenden Sie `parse_with_options`, `try_parse_with_options`, `write_with_options`, `make_reader_with_options` und `make_writer_with_options`.

Nicht-werfende Funktionen umfassen `try_parse`, `try_write`, `try_write_with_options`, `try_number`, `try_from_string`, `try_from_double`, `try_compile_pointer`, `try_as_int64`/`uint64`/`double`/`double_exact`/`bool`/`string`, `try_resolve`, `try_patch` und `try_merge_patch`. Ergebnisreferenzen stehen vor der abschließenden Fehlerreferenz; Optionsvarianten folgen den dokumentierten öffentlichen Deklarationen. Gewöhnliche Datenfehler geben `false` zurück, bewahren Ergebnisse und veröffentlichen `VS::Json::error`; Abbruch oder Unfähigkeit zur Auslieferung von Wrappern lässt den nativen Aufruf dennoch fehlschlagen. Fehlerzugriffe sind `code`/`message`/`message_id`/`has_source`/`byte_offset`/`line`/`column`/`instance_pointer`/`patch_operation`.

`array_builder`/`object_builder` stellen `push`/`set`/`reserve`/`size`/`capacity`/`finish`, `reset_array`/`reset_object` und passende `try`-Formen bereit. Aliase beobachten denselben Zustand; `finish` liefert ein unabhängiges DOM zurück. Bei `try_finish`/`size`/`capacity` ist das Ergebnis die erste Referenz und der Fehler die letzte. DOM bietet außerdem `try_contains`/`try_keys`. Skript-Reader-Zustände: `0 NeedInput`, `1 EventReady`, `2 Done`, `3 Failed`; `event()` besitzt seine Daten. Writer-Zustände: `0 Active`, `1 NeedOutput`, `2 Done`, `3 Failed`; `write(event)` meldet Annahme, `take()` leert höchstens 64 KiB, danach setzt `resume()` fort. Prüfen Sie nach einem Fehler `error()` und setzen Sie explizit zurück.

Schema verwendet Draft 2020-12, exakte numerische Einschränkungen, dynamische Referenzen und `unevaluated`-Kombinationen. Mustervergleiche verwenden Unicode-ECMAScript. Format- und Inhaltsmetadaten sind standardmäßig Annotationen ohne implizite Dekodierung. `schema_options` liefert Abruf-URI, Limits und Ressourcenanzahl; ein leerer Abruf verwendet `urn:veroscript:json-schema:root`. `compile_schema_with_options(schema, options, resources)` nimmt ein URI-zu-Schema-Objekt entgegen. C++ darf während der Kompilierung einen synchronen Resolver entleihen; kompilierte Schemata besitzen aufgelöste Ressourcen. Es werden keine Referenzen heruntergeladen und das aktuelle Arbeitsverzeichnis löst sie nicht auf. Das Standard-Meta-Schema und acht Vokabularressourcen sind eingebaut.

Kompilierung und Validierung prüfen Abbruch, Arbeit, Knoten, Text und Tiefe. Eine URI ist höchstens 64 KiB lang, ein Regex-Muster 4096 Bytes und die beibehaltenen Allokationen einer Regex-Ausführung 16 MiB; Host-Stack-/Schrittschutzmaßnahmen können ebenfalls `Limit` melden. Berichte enthalten 1–16384 Einträge einschließlich verschachtelter Fehler; eine Kürzung bedeutet niemals Erfolg. `schema_report` stellt `valid`/`truncated`/`size`/`issue` mit JSON-`details` bereit. Nutzen Sie die Themenseiten für Berichts- und Formatoptionen.

Weitere geprüfte Aufrufe sind `try_compile_schema`, `try_validate_schema`, `try_compile_schema_with_options(value, options, resources, &schema, &error)`, `try_validate_schema_with_limits(schema, value, max_issues, limits, &report, &error)`, `try_compile_pointer_with_limits`, `pointer.try_resolve[_with_limits]` und `document.try_get`. Fehlende Dokumentwurzeln bewahren die Ausgabe und geben `false` zurück. Kompilierte Pointer prüfen bei Verwendung die aktuellen Token-/Tiefen-/Arbeitslimits erneut.

- [C++-Mapping](native-mapping.md)
- [Skript-Mapping](script-mapping.md)
- [Geschlossenes polymorphes Mapping](polymorphic-mapping.md)
- [Schema-Annotationsberichte](schema-annotations.md)
- [Schema-Formate und -Dialekte](schema-formats.md)
- [Diagnosen und Lokalisierung](diagnostics.md)

```VeroScript
VS::Json::schema schema = VS::Json::compile_schema(VS::Json::parse("{\"type\":\"integer\",\"minimum\":0}"));
bool valid = schema.is_valid(VS::Json::from_number("1.0"));
VS::Json::schema_report report = schema.validate(VS::Json::from_string("bad"));
print(report.issue(0).get("keyword").as_string());
```

```cmake
find_package(VeroScriptJson 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Json)
```

`FSchemaOptions::MaxResources = 256`

<!-- docs-navigation -->

---

[JSON](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../../en-US/Reference/README.md) · [de-DE](README.md) · [es-ES](../../es-ES/Reference/README.md) · [fr-FR](../../fr-FR/Reference/README.md) · [it-IT](../../it-IT/Reference/README.md) · [ja-JP](../../ja-JP/Reference/README.md) · [ko-KR](../../ko-KR/Reference/README.md) · [pt-BR](../../pt-BR/Reference/README.md) · [ru-RU](../../ru-RU/Reference/README.md) · [zh-CN](../../zh-CN/Reference/README.md) · [zh-TW](../../zh-TW/Reference/README.md)
