# Riferimento JSON

Le catture per valore negli script seguono le regole di binding in sola lettura di Core. Per chiamare un metodo nativo mutante su un valore host catturato, usa una lambda `mutable` oppure una cattura per riferimento di un binding scrivibile. Le catture con inizializzazione e le variabili locali statiche usano la normale semantica di Core.

`VeroScriptJson.h` fornisce un'API dati C++17 indipendente collegata come `VeroScript::Json`; non è richiesta alcuna VM. Installa il pacchetto nativo `vs-json` corrispondente prima di compilare script che utilizzano `VS::Json`. La conversione di oggetti script richiede inoltre il processore di compilazione del modulo; importare il solo catalogo dei binding non lo installa.

I valori sono snapshot condivisi immutabili con sei tipi JSON, testo numerico originale, confronto decimale esatto e conversione controllata. La mutazione di un wrapper esegue il commit solo in caso di successo. I lettori possono condividere gli snapshot; sincronizza le mutazioni sullo stesso wrapper o builder. Le funzioni `Try*` azzerano l'errore in caso di successo e preservano l'output in caso di errore; costruttori e factory possono comunque lanciare errori di allocazione. Il testo dell'errore può essere vuoto dopo un errore di allocazione: ispeziona `FError::Code` e `Id()`, che non richiede allocazioni. Le eccezioni nei callback di lavoro segnalano `Callback`; le eccezioni nei sink segnalano `Sink`, oppure `Allocation` in caso di errore di allocazione. Dimensioni e indici sono `int64`. Il limite predefinito e il limite rigido di profondità DOM sono entrambi 256. `as_double` può arrotondare; la conversione esatta va richiesta esplicitamente.

Usa `FBuilder` per contenitori di grandi dimensioni invece di copie ripetute di snapshot. Le copie condividono lo stato del builder; `TryFinish` lo chiude e `TryReset` lo riutilizza. Pointer (`FPointer`, RFC 6901), Patch (RFC 6902) e Merge Patch (RFC 7396) preservano i valori esatti; la rimozione della radice è rappresentata da `FDocument::bHasValue`.

`FReader::Feed` riporta i byte consumati; conserva e reinvia il suffisso. Leggi ciascun evento `EventReady`, contrassegna il chunk finale e continua fino a `Done`. Un `1` non finale seguito da `2 ` costituisce il numero `12`. `Visit` esegue il dispatch in modo sincrono; `false` mette in pausa dopo l'evento corrente senza ripeterlo, mentre le eccezioni portano allo stato `Failed` fino al reset. I contesti visitor e work sono presi in prestito solo per la durata della chiamata. `FWriter::Write` riporta `bAccepted`; una volta accettato, chiama `Resume` invece di reinviare. `0 + NeedOutput` indica backpressure; `0 + Progress` è un errore. `Finish` può mettersi in pausa ed è ripetibile dopo il completamento. Lo streaming preserva l'ordine di input; usa DOM `TryWrite` per ordinare le chiavi.

Le opzioni script sono copie per valore: `VS::Json::limits`, `parse_options`, `write_options`; aggiorna una copia dei limiti restituita usando `set_limits`. I limiti espongono `input_bytes`, `output_bytes`, `token_bytes`, `nodes`, `depth`, `number_bytes`, `exponent`, `work_units` e i relativi setter. I conteggi sono `int64` non negativi; una profondità maggiore non aggira il limite di 256. Le policy per chiavi duplicate sono `0 Reject`, `1 KeepFirst`, `2 KeepLast`, `3 ReportAll`; `ReportAll` è solo per lettore/SAX, mentre `KeepFirst` e `KeepLast` sono solo per DOM e vengono rifiutate da `FReader` in streaming prima del primo evento, e `TokenBytes` copre anche la prima cifra dei numeri (`JSON-01`). Il parsing supporta `allow_leading_bom`; la scrittura supporta `pretty`, `sort_keys` e `indent` (0–16). Usa `parse_with_options`, `try_parse_with_options`, `write_with_options`, `make_reader_with_options` e `make_writer_with_options`.

Le funzioni che non lanciano eccezioni includono `try_parse`, `try_write`, `try_write_with_options`, `try_number`, `try_from_string`, `try_from_double`, `try_compile_pointer`, `try_as_int64`/`uint64`/`double`/`double_exact`/`bool`/`string`, `try_resolve`, `try_patch` e `try_merge_patch`. I riferimenti ai risultati precedono il riferimento finale all'errore; le varianti con opzioni seguono le dichiarazioni pubbliche documentate. I normali errori sui dati restituiscono `false`, preservano i risultati e pubblicano `VS::Json::error`; l'annullamento o l'impossibilità di recapitare i wrapper fa comunque fallire la chiamata nativa. Gli accessor dell'errore sono `code`, `message`, `message_id`, `has_source`, `byte_offset`, `line`, `column`, `instance_pointer` e `patch_operation`.

`array_builder` e `object_builder` espongono `push`, `set`, `reserve`, `size`, `capacity`, `finish`, `reset_array`, `reset_object` e le corrispondenti forme `try_*`. Gli alias osservano lo stesso stato; `finish` restituisce un DOM indipendente. Per `try_finish`, `size` e `capacity`, il risultato è il primo riferimento e l'errore è l'ultimo. Il DOM dispone anche di `try_contains` e `try_keys`. Stati del lettore script: `0 NeedInput`, `1 EventReady`, `2 Done`, `3 Failed`; `event()` possiede i propri dati. Stati del writer: `0 Active`, `1 NeedOutput`, `2 Done`, `3 Failed`; `write(event)` riporta l'accettazione, `take()` drena al massimo 64 KiB, quindi `resume()` prosegue. Controlla `error()` dopo un errore ed esegui il reset esplicitamente.

Schema utilizza Draft 2020-12, vincoli numerici esatti, riferimenti dinamici e combinazioni `unevaluated`. Il matching dei pattern usa Unicode ECMAScript. I metadati di formato e contenuto sono annotazioni per impostazione predefinita, senza decodifica implicita. `schema_options` fornisce l'URI di recupero, i limiti e il conteggio delle risorse; un URI di recupero vuoto utilizza `urn:veroscript:json-schema:root`. `compile_schema_with_options(schema, options, resources)` accetta un oggetto che mappa URI a Schema. C++ può prendere in prestito un resolver sincrono durante la compilazione; gli schema compilati possiedono le risorse risolte. Nessun riferimento viene scaricato e la directory corrente non viene usata per risolverli. Il meta-Schema standard e le otto risorse di vocabolario sono integrati.

Compilazione e validazione verificano annullamento, lavoro, nodi, testo e profondità. L'URI è al massimo di 64 KiB, il pattern regex di 4096 byte e le allocazioni trattenute da una singola esecuzione regex di 16 MiB; anche le protezioni di stack/passi dell'host possono segnalare `Limit`. I report contengono da 1 a 16384 problemi inclusi gli errori annidati; il troncamento non equivale mai a successo. `schema_report` espone `valid`, `truncated`, `size` e `issue`, con `details` in formato JSON. Consulta le pagine dedicate per le opzioni di report e formato.

Altre chiamate controllate sono `try_compile_schema`, `try_validate_schema`, `try_compile_schema_with_options(value, options, resources, &schema, &error)`, `try_validate_schema_with_limits(schema, value, max_issues, limits, &report, &error)`, `try_compile_pointer_with_limits`, `pointer.try_resolve[_with_limits]` e `document.try_get`. Le radici di documento mancanti preservano l'output e restituiscono `false`. I pointer compilati ricontrollano i limiti correnti di token, profondità e lavoro al momento dell'uso.

- [Mapping C++](native-mapping.md)
- [Mapping degli script](script-mapping.md)
- [Mapping polimorfico chiuso](polymorphic-mapping.md)
- [Report delle annotazioni Schema](schema-annotations.md)
- [Formati e dialetti Schema](schema-formats.md)
- [Diagnostica e localizzazione](diagnostics.md)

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

[JSON](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../../en-US/Reference/README.md) · [de-DE](../../de-DE/Reference/README.md) · [es-ES](../../es-ES/Reference/README.md) · [fr-FR](../../fr-FR/Reference/README.md) · [it-IT](README.md) · [ja-JP](../../ja-JP/Reference/README.md) · [ko-KR](../../ko-KR/Reference/README.md) · [pt-BR](../../pt-BR/Reference/README.md) · [ru-RU](../../ru-RU/Reference/README.md) · [zh-CN](../../zh-CN/Reference/README.md) · [zh-TW](../../zh-TW/Reference/README.md)
