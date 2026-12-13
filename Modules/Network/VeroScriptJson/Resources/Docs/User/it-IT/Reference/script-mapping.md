# Mapping degli script

`VS::Json::converter<T>` converte oggetti script in una VM attiva e genera Schema di input e output. Registra l'estensione nativa, quindi passa binding, processori, dipendenze e `Owners` nell'ambiente del modulo prima della compilazione. Il proprietario del progetto dichiara la dipendenza dal provider `json`. Un solo catalogo non è in grado di installare il processore di compilazione. Il mapping C++ nativo è indipendente.

`write(value)` accetta un riferimento in sola lettura (`const T&`). `write_with_options`, `read_with_options`, `try_write`, `try_read` e le rispettive varianti con opzioni condividono il contratto: un errore ordinario restituisce `false` con `VS::Json::error` e output invariato; il successo azzera l'errore. Annullamento, timeout ed errori VM irreversibili terminano comunque l'esecuzione.

I valori scalari `bool`, interi, float finiti e stringhe mantengono i tipi JSON e gli intervalli controllati senza conversione da intero a `double`. Gli enum usano i nomi dei membri, opzionalmente `JsonName`. Array, deque, queue, stack e priority queue usano l'ordine di `values()`, gli stack dal basso verso l'alto. I `set` rifiutano i duplicati; i `multiset` preservano la molteplicità. `map` e `ordered_map` con chiave stringa usano oggetti; le altre mappe e tutte le multimappe richiedono array `key_value_pairs`. I campi di istanza pubblici di struct e classi vengono mappati, le classi possono essere `null` e `VS::Json::value` rimane invariato. L'ordine dei contenitori hash segue il relativo contratto; usa contenitori ordinati per l'ordine di inserimento. Tipi host o funzione speciali richiedono convertitori espliciti.

Annotazioni: `JsonName(value)` rinomina campi o membri enum; `JsonIgnore` salta input e output; `JsonRequired` impone la presenza, mentre la nullabilità è decisa separatamente; `JsonSerializeOnly` rifiuta l'input; `JsonDeserializeOnly` omette l'output; `JsonProperty(name, setter)` aggiunge un getter `const` esplicito senza parametri (senza setter è solo-output); `JsonFactory(type)` usa `create(value, context)`; `JsonConverter(type)` seleziona un adattatore. I campi pubblici ereditati accessibili sono inclusi, i campi statici o inaccessibili sono esclusi, i campi `const` sono solo-output. I campi opzionali mancanti conservano i normali valori predefiniti costruiti. Nomi duplicati e regole in conflitto falliscono. I campi sconosciuti falliscono a meno che `set_ignore_unknown(true)` sia attivo.

`mapping_options` espone `ignore_unknown`, `numeric_enums`, `key_value_pairs`, `exact_floating` e i relativi setter, più `set_limits(depth, nodes)`: profondità 1–256, nodi positivi. Ciascuna configurazione copiata per valore crea un contesto di conversione indipendente. `instance_pointer` usa l'escaping JSON Pointer. I cicli tra classi falliscono; i riferimenti condivisi in rami separati ripetono i valori. `Decode` esegue il commit di un valore appena costruito solo in caso di successo; factory, proprietà e convertitori possono comunque modificare lo stato esterno.

Gli adattatori implementano `static encode(const Target&, VS::Json::value&, mapping_context)`, `decode(VS::Json::value, Target&, mapping_context)` e `schema(mapping_context)`. `custom_converter<Target, Adapter>` richiede inoltre `create(value, context) -> Target`. Le struct prive di costruttore predefinito necessitano di una factory/`create`; le classi possono partire da `null`. Usa `context.fail`, `fail_range` o `adopt(error)`; restituire `false` senza diagnostica diventa `Callback`. Le chiamate annidate `converter::encode`/`decode`/`schema_nested` condividono il contesto. Uno Schema personalizzato deve descrivere la conversione effettiva.

`schema()` restituisce lo Schema di input; `schema_with_options(options, false)` restituisce lo Schema di output. Campi obbligatori, ignorati, sconosciuti o vietati, intervalli interi, elementi, enum e nullabilità seguono la direzione selezionata. I tipi ricorsivi usano `$defs` senza eseguire costruttori. `schema_nested` memorizza nella cache per tipo E direzione; cambiare `set_schema_input` non può riutilizzare le definizioni sbagliate.

I mapping automatici riguardano i tipi dichiarati direttamente in un modulo o namespace. I tipi dati locali o annidati non ricevono gli helper del modulo; `JsonFactory` e `JsonConverter` in tali contesti segnalano la restrizione di scope. Usa `custom_converter` in uno scope visibile valido. `JsonPolymorphic` genera invece metodi statici in una classe tabella non template, che può essere locale o annidata. Le dichiarazioni generate rispettano le regole di proprietà, visibilità, costruzione e accesso. Risolvi campi, alias, basi e adattatori nel rispettivo modulo dichiarante; segui importazioni dirette e riesportazioni, arità e valori predefiniti dei template e precedenza dei moduli. Preserva i parametri template di tipo e valore, inclusi valori interi, `bool`, enum ed espressioni `constexpr` qualificate. Tipi chiusi distinti hanno cache Schema distinte; i campi `static constexpr` restano esclusi.

Le librerie compilate con il processore JSON mantengono i metodi di conversione generati. Le normali librerie `.vslib` possono ricevere mapping lato consumer per i campi pubblici accessibili, soggetti alle regole di costruzione e accesso. Tutta la generazione rimane soggetta ai budget di operazioni del processore, byte di sorgente e lavoro. Gli host AOT standalone e altri host devono dichiarare il proprio percorso di conversione effettivamente supportato; la copertura in VM non costituisce una garanzia multipiattaforma.

```cpp
Description.Bindings = Registry.GetBindings();
Description.CompileProcessing.Registry = Registry.GetProcessors();
Description.AvailableDependencies = Registry.GetDependencies();
Description.Owners = Registry.GetOwners();
```

```VeroScript
struct Record
{
public:
	@JsonName(value="record_id") @JsonRequired int64 id = 7;
	string name = "default";
	@JsonIgnore int transient = 0;
};

int main()
{
	Record source = Record();
	VS::Json::value document = VS::Json::converter<Record>::write(source);
	Record result = VS::Json::converter<Record>::read(document);
	VS::Json::schema shape = VS::Json::compile_schema(VS::Json::converter<Record>::schema());
	assert(result.id == 7 && shape.is_valid(document));
	return 0;
}
```

```cpp
static bool encode(const Target& input, VS::Json::value& output, VS::Json::mapping_context context);
static bool decode(VS::Json::value input, Target& output, VS::Json::mapping_context context);
static VS::Json::value schema(VS::Json::mapping_context context);
```

<!-- docs-navigation -->

---

[JSON](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../../en-US/Reference/script-mapping.md) · [de-DE](../../de-DE/Reference/script-mapping.md) · [es-ES](../../es-ES/Reference/script-mapping.md) · [fr-FR](../../fr-FR/Reference/script-mapping.md) · [it-IT](script-mapping.md) · [ja-JP](../../ja-JP/Reference/script-mapping.md) · [ko-KR](../../ko-KR/Reference/script-mapping.md) · [pt-BR](../../pt-BR/Reference/script-mapping.md) · [ru-RU](../../ru-RU/Reference/script-mapping.md) · [zh-CN](../../zh-CN/Reference/script-mapping.md) · [zh-TW](../../zh-TW/Reference/script-mapping.md)
