# Valori, callback e pacchetti Interop

## Valori e contenitori

L'ABI espone valori scalari a larghezza fissa, stringhe, enum, oggetti host, array, mappe, mappe ordinate, set, code, stack, deque e canali. I callback di enumerazione dei contenitori ricevono valori presi in prestito. Il tipo di elemento o di chiave/valore deve corrispondere al contratto dei tipi di VeroScript. La validazione del tipo del valore di un elemento restituisce `TYPE_MISMATCH`; gli errori di esecuzione possono restituire `ENGINE_ERROR`. Non viene eseguita alcuna conversione implicita. I conteggi dei multiset sommano le lunghezze degli array di occorrenze senza copiare elementi né allocare uno snapshot di attraversamento.

Gli slot di oggetto accettano oggetti derivati da script assegnabili alla classe base o interfaccia dichiarata, usando i metadati del modulo del valore di origine. Ad esempio, un `Child` che implementa `IRead` e deriva da `Base` può essere inserito in `array<Base>` o `queue<IRead>`. Le dichiarazioni di contenitore restano invarianti; ciò non converte `array<Child>` in `array<Base>` né aggiunge conversioni numeriche.

Le dichiarazioni delle chiavi di mappa/set vengono validate anche per contenitori vuoti, incluse le varianti multimap/multiset. I tipi builtin non supportati (`bool`, `float`, `double`, interi senza segno a 8 bit e interi a 16 bit, contenitori, chiamabili e riferimenti) restituiscono `INVALID_ARGUMENT` senza sostituire il valore precedente. Le chiavi primitive sono `char`, `int`, `unsigned int`, `int64`, `uint64`, `string` e `wstring`, inclusi gli alias di scrittura. Le identità di enum/host con nome, inclusi i tipi host istanziati, vengono risolte dalla sessione consumatrice.

Le chiavi di classe script vengono confrontate per identità dell'oggetto. Il tipo chiave dichiarato può essere la classe base script dell'oggetto. Una chiave di interfaccia fornita con un valore restituisce `TYPE_MISMATCH` e preserva la destinazione. Un contenitore vuoto creato in C con chiavi di oggetti script acquisisce la proprietà della sessione al primo utilizzo in una sessione che risolve il tipo chiave in una classe script. Un worker non può esportare un contenitore di questo tipo come valore C proprietario. Per i contenitori con chiavi di tipo struct di script, C Interop supporta `count` e l'enumerazione, mentre la ricerca per chiave (`vs_interop_value_map_get`, `vs_interop_value_set_contains`) e la creazione lato C (`vs_interop_value_create_map*`, `vs_interop_value_create_set*`) restituiscono esplicitamente `VS_INTEROP_STATUS_UNSUPPORTED`.

La capacità del canale viene configurata prima del primo utilizzo. Le operazioni di invio, ricezione, try, temporizzate, conteggio, capacità, stato di chiusura e chiusura hanno comportamenti di stato distinti. La chiusura di un canale risveglia le operazioni bloccate; il testo dell'errore viene restituito in un buffer UTF-8 di proprietà del modulo quando l'API ne fornisce uno.

## Contesti di callback

Funzioni native, factory di tipi host generici, intercettori di chiamate di istanza, callback di mutazione e serializzatori/deserializzatori esterni segnalano gli errori tramite i setter del proprio contesto e i valori di ritorno dei callback. Le eccezioni dei callback devono essere convertite prima di ritornare attraverso C. Dati utente, payload di oggetti host e radici gestite devono rimanere vivi per ogni possibile ingresso di callback.

I descrittori ApplyConfig non validi vengono rifiutati prima dell'applicazione. Un errore di allocazione/interno durante l'applicazione in Core può lasciare le impostazioni applicate parzialmente; riprovare una configurazione completa prima di farvi affidamento. L'handle di cancellazione C segue il controllo effettivamente installato nella sessione sia in caso di successo sia di errore. Le regressioni sugli errori di allocazione su Linux coprono abilitazione/disabilitazione del controllo, coerenza della cancellazione e ripristino al nuovo tentativo.

La serializzazione esterna può anche enumerare i riferimenti tramite il contratto visitatore dell'ABI. Il tipo di riferimento, l'ordine di visita e il ciclo di vita del valore preso in prestito sono dati destinati alle macchine; un visitatore non deve conservare un valore preso in prestito né mutare in modo rientrante la sessione proprietaria. I visitatori di voci di mappa ed elementi di set seguono la stessa regola della vista presa in prestito e devono propagare il fallimento del callback senza trasformare un attraversamento parziale in successo.

La distruzione o pulizia rientrante della sessione non è una funzionalità generale dei callback. Se l'implementazione la rifiuta, l'ABI deve restituire un errore del motore e preservare la sessione proprietaria invece di ripulirla parzialmente.

## Pacchetti e reflection

Le API dei pacchetti leggono e distruggono gli handle di pacchetto, espongono tipo/nome/versione, metadati, byte firmati canonici e operazioni di caricamento/ricaricamento/compilazione. La reflection esporta metadati JSON per tipi caricati, campi, metodi, globali, enum e interfacce. I nomi dei campi JSON e i nomi dei tipi sono parte del contratto macchina e non vengono localizzati.

`vs_interop_session_build_package_file` segnala una compilazione non riuscita tramite una diagnostica strutturata con `message_id` `diag.failed_to_build_package`. Il primo argomento diagnostico è il motivo sottostante del fallimento; i consumer dovrebbero usare `vs_interop_session_format_diagnostic` per la lingua selezionata anziché considerare `message` come sostituto del contratto diagnostico.

## Canali

I valori di canale si creano con `vs_interop_value_create_channel` o `vs_interop_value_create_bounded_channel`. Una capacità limitata pari a zero indica un canale illimitato. `vs_interop_value_channel_send` blocca finché il valore non viene accettato, mentre `vs_interop_value_channel_try_send` non è bloccante e `vs_interop_value_channel_send_for` applica un timeout. La famiglia di ricezione ha le corrispondenti operazioni bloccanti, non bloccanti e temporizzate. Le operazioni di conteggio, capacità, stato di chiusura e chiusura sono chiamate ABI separate. La chiusura di un canale risveglia le operazioni in attesa su di esso; gli host devono trattare il risultato di chiusura come terminale e non riutilizzare un valore preso in prestito dopo la fine dell'ambito del callback.

## Contesto di tipo host generico

Le funzioni `vs_interop_generic_type_context_*` espongono il conteggio degli argomenti template e gli argomenti a una factory di tipo host generico. La factory fornisce il tipo risultante, i membri, le dichiarazioni di protocollo e un eventuale errore tramite lo stesso contesto preso in prestito. Gli accessor e i setter del contesto sono validi solo durante il callback della factory. Il callback deve completare la registrazione prima di ritornare; il contesto non è un oggetto builder conservabile.

## Chiamate e intercettazione

`vs_interop_intercept_context_*` espone il ricevitore, il bersaglio risolto, gli argomenti, `proceed` e il canale di errore del callback. `proceed` è la continuazione dell'intercettore per la chiamata già risolta. Un host che desidera un dispatch in ingresso successivo può usare l'API di chiamata della sessione che aggira l'intercettore di ingresso; le chiamate annidate dal corpo del metodo rimangono intercettabili.

`vs_interop_call_context_*` espone gli argomenti presi in prestito, gli argomenti mutabili, `host_this`, la generazione del programma e il canale di errore. Gli helper di invocazione di funzioni e chiamabili preservano le regole di rientro e ciclo di vita della sessione. I chiamabili conservati utilizzano `vs_interop_session_retain_callable`, `vs_interop_callable_destroy`, `vs_interop_callable_is_valid` e `vs_interop_callable_invoke`; le scelte owner-thread-only e weak-`this` sono policy di ciclo di vita, non un meccanismo di sincronizzazione tra thread.

## Contesti di serializzazione esterna

I contesti del serializzatore espongono il tipo registrato, la versione di mutazione e i campi presi in prestito. I serializzatori copiano i byte di output con `vs_interop_external_serialize_context_set_bytes`; un errore preserva il payload accettato in precedenza. I deserializzatori leggono il payload di byte e la versione codificata, quindi aggiungono assegnazioni di campi con nome a una transazione temporanea. Entrambi segnalano gli errori tramite i propri setter di errore e i risultati dei callback.
L'enumerazione dei riferimenti è un attraversamento di callback separato e non estende il ciclo di vita dei suoi valori presi in prestito. Gli adattatori gestiti e C++ devono copiare byte o stringhe che devono sopravvivere al callback.

## Policy dei nomi delle annotazioni

Il vocabolario di annotazioni registrato con `vs_interop_session_register_annotation` utilizza nomi esatti per impostazione predefinita. Impostare `name_flags` a `VS_INTEROP_ANNOTATION_NAME_IGNORE_CASE` per ignorare maiuscole/minuscole delle lettere ASCII per quella definizione di annotazione. I nomi degli argomenti e le chiavi dei metadati rimangono esatti; la grafia nel sorgente è preservata dalla reflection. Le registrazioni sovrapposte esatte/case-insensitive vengono rifiutate senza modificare il catalogo. Impostare `struct_size` a `sizeof(vs_interop_annotation_desc)`; descrittori incompleti e flag sconosciuti vengono rifiutati. Ricompilare l'host con l'header e il runtime Interop correnti corrispondenti.

## variant

Vedere [SDK Interop — variant](../../User/it-IT/index.md#exported-value-lifetime).

`VS_INTEROP_VALUE_VARIANT = 33`; `VS_INTEROP_NATIVE_VARIANT = 29`; `VS_INTEROP_CAP_VARIANT = 0x01000000`.

```c
vs_interop_value_set_variant_empty(box);
vs_interop_value_set_variant(session, box, type_name, payload);
vs_interop_variant_has_value(box, &present);
vs_interop_variant_get_type_name(box, &type_name);
vs_interop_variant_get(box, output);
```

Una destinazione variant nota incapsula implicitamente un valore concreto. La lettura richiede un cast<T> o try_cast<T> esplicito; variant_is<T> controlla il tipo memorizzato esatto e non converte. try_cast richiede core.vs per optional<T>. L'estrazione da un variant vuoto fallisce; una normale mancata corrispondenza di conversione restituisce un optional vuoto. Errori di clonazione, cancellazione e limiti rimangono errori.

## Proprietà della sessione e snapshot dei callback

I contenitori mutabili di modulo esportati in C conservano la sessione di origine anche quando sono attualmente vuoti. Finché la sessione rimane aperta, alias C condivisi e cloni mantengono vivo il grafo sottostante; il rilascio di un handle non distrugge gli oggetti ancora trattenuti da un altro. La pulizia diventa idonea al safe point della sessione proprietaria dopo il rilascio dell'ultimo riferimento. Ciò non aggiunge alcuna restrizione di sessione a valori scalari, host o enum indipendenti.

I contenitori mutabili creati in C che possono contenere grafi dipendenti dal modulo si associano al primo passaggio a una sessione, anche se vuoti. I worker possono esportare solo valori indipendenti in handle C proprietari; i contenitori vuoti con slot `variant` o funzione sono esclusi e la memoria C esterna con tali slot non può essere inoltrata per la mutazione dai worker.

I grafi di oggetti e contenitori dipendenti dal modulo mantengono la sessione di origine quando vengono copiati. Chiamate, campi, globali, hook e serializzatori rifiutano il grafo di una sessione estranea con `ENGINE_ERROR` prima dell'accesso ai metadati o della mutazione. Gli scalari indipendenti e i valori host mantengono la normale semantica di trasferimento. I contesti di chiamata nativa e deserializzazione presi in prestito mantengono la sessione originale durante il lavoro sincrono in un'altra sessione; il loro ciclo di vita termina comunque con il callback originale.

Finché l'inizializzazione del modulo sostitutivo non viene confermata, i risultati di script dipendenti dal modulo non possono essere trattenuti in handle di valore C proprietari. I tentativi di assegnazione e clonazione restituiscono `ENGINE_ERROR`; un'assegnazione rifiutata preserva il valore precedente della destinazione proprietaria. Uno slot di ritorno di callback preso in prestito può restituire il risultato alla stessa invocazione di script, incluso `vs_interop_intercept_context_proceed(context, out_return)`. I risultati temporanei vengono comunque ritirati ai safe point della sessione proprietaria.

`vs_interop_value_reset` rifiuta argomenti di callback presi in prestito e slot di ritorno con `INVALID_ARGUMENT`. Azzerare un handle proprietario, o sostituirne il valore con uno scalare indipendente, rilascia la sua identità di sessione precedente per un uso indipendente.

I visitatori di mappe/set possono azzerare o distruggere l'handle sorgente proprietario. L'enumerazione mantiene il grafo registrato finché tutte le viste snapshot non sono terminate; le viste di voci prese in prestito rimangono valide solo durante la chiamata del visitatore. Clonare una vista per conservarla. Il rientro di esecuzione e configurazione della sessione rimane limitato.

L'applicazione di una configurazione completa preserva i limiti numerici, di memoria e di libreria standard impostati tramite i setter dedicati. La registrazione di memoria esterna adotta il proprietario solo dopo la riuscita pubblicazione dell'output; ogni errore lascia la proprietà al chiamante. Le eccezioni di esecuzione reimpostano gli output di risultato validi su errore e gli errori di allocazione conservano `OUT_OF_MEMORY`.

La pulizia di un valore ritirato può fallire dopo che la sua sostituzione o il suo azzeramento è stato confermato. L'operazione mantiene quel valore pubblicato e segnala l'errore di pulizia sul canale di errore della sessione precedente; non fa fallire retroattivamente la pubblicazione.

I valori funzione C e i chiamabili conservati utilizzano la semantica delle closure di Core: i cloni condividono un unico ambiente di cattura mutabile, valutazioni separate di closure creano ambienti indipendenti e le catture per riferimento possono sopravvivere al frame di origine. La memoria statica locale appartiene alla sua dichiarazione nello stato del programma in esecuzione ed è condivisa tra chiamate o istanze di closure in quello stato. Usare `vs_interop_session_set_hot_reload_enabled` quando lo stato deve persistere tra chiamate C; le normali esecuzioni pulite inizializzano e ripuliscono il proprio stato. I suoi slot privati non vengono esportati come normali globali riflessi. Queste funzionalità del linguaggio utilizzano la VM/JIT selezionata tramite l'API C esistente.

<!-- docs-navigation -->

---

[Documentazione per sviluppatori](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/it-IT/index.md)

Lingua: [en-US](../en-US/values-and-callbacks.md) · [de-DE](../de-DE/values-and-callbacks.md) · [es-ES](../es-ES/values-and-callbacks.md) · [fr-FR](../fr-FR/values-and-callbacks.md) · [it-IT](values-and-callbacks.md) · [ja-JP](../ja-JP/values-and-callbacks.md) · [ko-KR](../ko-KR/values-and-callbacks.md) · [pt-BR](../pt-BR/values-and-callbacks.md) · [ru-RU](../ru-RU/values-and-callbacks.md) · [zh-CN](../zh-CN/values-and-callbacks.md) · [zh-TW](../zh-TW/values-and-callbacks.md)