# Mapping C++

Includi `VeroScriptJsonMapping.h` e collega `VeroScript::Json`; non è richiesto Core. Registra esplicitamente campi e proprietà con `TObjectMapping<T>` e chiama `TryEncode`/`TryDecode`. L'output cambia solo in caso di successo. `Decode` prepara le conversioni prima della normale costruzione e assegnazione; un tipo non costruibile di default può fornire una factory `shared_ptr<T>`. Gli effetti collaterali di costruttori, proprietà o convertitori esterni al risultato non subiscono rollback.

I nomi dei campi ammettono UTF-8 valido e byte NUL; i percorsi usano l'escaping RFC 6901. I campi sconosciuti causano un errore a meno che `bIgnoreUnknownFields` sia attivo; `FFieldOptions` controlla `required`, `ignore`, `serialize` e `deserialize`. Un campo solo-output nell'input causa un errore; i campi ignorati vengono saltati. Direzioni duplicate o in conflitto fanno fallire la registrazione. Aggiungi esplicitamente i campi della classe base; i membri statici e le proprietà non vengono riflessi automaticamente ed eseguono solo gli accessor `Property` registrati.

Booleani, interi fino a 64 bit, numeri in virgola mobile finiti e stringhe UTF-8 di proprietà preservano il proprio tipo JSON. Gli interi non passano attraverso `double`. `bExactFloatingPoint` rifiuta gli arrotondamenti; altrimenti è consentito l'arrotondamento controllato in virgola mobile. `vector`, `list`, `deque` e array a dimensione fissa vengono mappati ad array, verificando le dimensioni fisse. `set` rifiuta i duplicati, `multiset` li mantiene; l'ordine di iterazione è il contratto del contenitore. Le mappe con chiavi stringa univoche vengono mappate per impostazione predefinita a oggetti; altre mappe e multimappe richiedono `bMapAsPairs`. `optional`, `shared_ptr` e `unique_ptr` accettano `null`, i valori ordinari no. Gli enum registrati usano i nomi a meno che `bEnumsAsNumbers` sia attivo e rifiutano comunque valori non registrati. I tipi non supportati e non registrati falliscono invece di emettere oggetti vuoti.

`RegisterConverter<T>` fornisce callback tipizzati di codifica, decodifica e Schema. Le chiamate ricorsive `FMappingContext::Encode`/`Decode`/`Schema` condividono percorso, budget e annullamento. Ciascuna chiamata congela uno snapshot del registro; le copie del registro condividono lo stato di registrazione, ma una sostituzione non altera una chiamata attiva. L'`Owner` del convertitore deve trattenere codice, distruttore e RTTI. Gli `shared_ptr` mappati restituiti e annidati trattengono il set di convertitori della chiamata, incluse copie e alias, anche dopo la distruzione del registro o del contenitore esterno. Spostare oggetti per valore o usare un altro blocco di controllo richiede un proprio owner del codice. L'`Owner` RTTI della prima chiave di tipo rimane fino all'eliminazione del registro e degli snapshot; callback e factory vengono distrutti prima degli `Owner`, fuori dal lock del registro, anche in caso di inserimento fallito.

I cicli sul percorso attivo segnalano `json.cycle`; la condivisione in rami separati ripete i valori, senza ripristino dell'identità del grafo. `TryMappingSchema<T>(Input/Output, ...)` usa gli stessi campi e direzioni, `$defs`/`$ref`, intervalli interi, lunghezze ed enum. Uno Schema personalizzato mancante è un errore. Gli invarianti di costruzione, i confronti personalizzati, l'univocità delle chiavi nelle mappe a coppie e la conversione esatta in virgola mobile restano controlli del decoder. `FMappingOptions::Limits` e `FWork` preso in prestito limitano byte JSON compatti, profondità, nodi, testo e numeri. Gli errori preservano il primo errore e il primo percorso; l'annullamento non produce alcun output.

```cpp
#include <VeroScriptJsonMapping.h>
using namespace VeroScript::Json;

struct Settings
{
	std::string Name;
	int Port = 8080;
};
FMappingRegistry registry;
FError error;
FFieldOptions required;
required.bRequired = true;
bool registered = TObjectMapping<Settings>("app::Settings")
	.Field("name", &Settings::Name, required)
	.Field("port", &Settings::Port)
	.Register(registry, error);

FJsonValue input;
std::shared_ptr<Settings> settings;
bool decoded = registered && TryParse("{\"name\":\"Vero\"}", input, error)
	&& TryDecode(input, settings, error, registry);
// Successful decoding preserves the constructed default port, 8080.
```

```cpp
FJsonValue input_schema, output_schema;
bool ok = TryMappingSchema<Settings>(EMappingDirection::Input, input_schema, error, registry)
	&& TryMappingSchema<Settings>(EMappingDirection::Output, output_schema, error, registry);
```

<!-- docs-navigation -->

---

[JSON](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../../en-US/Reference/native-mapping.md) · [de-DE](../../de-DE/Reference/native-mapping.md) · [es-ES](../../es-ES/Reference/native-mapping.md) · [fr-FR](../../fr-FR/Reference/native-mapping.md) · [it-IT](native-mapping.md) · [ja-JP](../../ja-JP/Reference/native-mapping.md) · [ko-KR](../../ko-KR/Reference/native-mapping.md) · [pt-BR](../../pt-BR/Reference/native-mapping.md) · [ru-RU](../../ru-RU/Reference/native-mapping.md) · [zh-CN](../../zh-CN/Reference/native-mapping.md) · [zh-TW](../../zh-TW/Reference/native-mapping.md)
