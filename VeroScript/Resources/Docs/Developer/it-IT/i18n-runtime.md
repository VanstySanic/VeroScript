# Contratto di runtime i18n applicativo

Il core possiede valori, radici di contesto atomiche, snapshot immutabili dei provider e diagnostiche normali delle chiamate native. L'i18n applicativo non muta mai la locale delle diagnostiche. ICU, i formati dei file di risorse e l'aggiornamento GUI sono responsabilità esterne.

## API pubblica

- [`VeroScriptI18n.h`](../../../../Public/VeroScriptI18n.h): `FI18nArgument`, `FI18nArguments`, `FI18nConfiguration`, `FI18nText`, `FI18nContext`, `FI18nSnapshot`, `FI18nVersion`.
- `CreateContext(config, services, out, error)`; `CaptureSnapshot()`; `TryLookup`, `TryResolve`, `TryFormat`; `ToScriptValue` / `FromScriptValue` validano l'identità del wrapper core.
- `FI18nServices::Publish` pubblica atomicamente entrambe le viste immutabili. `PublishResources` / `PublishFormatter` preservano l'altra vista più recente. `Acquire` restituisce uno snapshot di proprietà. Usa una nuova vista quando il contenuto di risorse/configurazione cambia. Ripubblicare la stessa vista con un proprietario omesso preserva il pin del modulo esistente; gli shared pointer proprietari con alias nullo sono pin validi.
- `ConfigureAndSetServices` scambia atomicamente configurazione e riferimento al servizio. Non muta transazionalmente un servizio condiviso da altri contesti. I metodi `Set*` uniscono rispetto agli altri campi più recenti.
- Resolver: una lingua normalizzata esatta per chiamata, `Found` / `NotFound` / `Failed`. I template trovati vuoti sono validi. Solo il core esegue la catena di fallback esplicita.
- Formatter: immutabile, chiamabile in modo concorrente, `SupportsFormat` e `Format`; la richiesta trasporta gli argomenti tipizzati originali, la lingua richiesta, la lingua corrispondente, la locale di formattazione effettiva e le opzioni tipizzate. Riserva `literal` / `vero.named` per il core.
- `FI18nWork`: controllo in prestito dell'operazione corrente e limite di output (zero = illimitato). Verifica la cancellazione durante lavori lunghi del provider e applica il budget di output prima di allocare l'output. Il core verifica prima/dopo i callback ma non può interrompere forzatamente una chiamata nativa bloccante.
- Valori e snapshot possiedono i propri dati. Nessun contesto callback trattenuto, nessuna VM, nessuna vista di richiesta in prestito né `FI18nWork`. La mutazione di un singolo valore nativo ordinario è sincronizzata esternamente; i metodi di contesto/servizio sono thread-safe. Valori personalizzati e provider devono essere immutabili e sicuri per letture concorrenti.
- I proprietari di moduli provider/personalizzati sopravvivono a callback e distruttori virtuali; passa un proprietario esplicito per codice caricato dinamicamente. Non formare cicli forti contesto/servizio → provider → contesto/servizio. Usa riferimenti deboli.
- La ricorsione `Try*` sullo stesso contesto viene rifiutata per thread. Letture e aggiornamenti della configurazione restano possibili da un provider; l'operazione attiva fissa il proprio snapshot iniziale e il valore di testo anche se un callback sostituisce o azzera le variabili di valore del chiamante. Gli input `string_view` in prestito devono rimanere validi fino al ritorno; l'output di errore non deve possedere le stringhe di input. Non rientrare in una VM in esecuzione.
- L'uguaglianza di versione include identità del contesto, revisione della configurazione, revisione delle risorse e revisione del formatter. L'esaurimento delle revisioni fallisce; non esiste alcun wrap né significato persistente/interprocesso.
- Errore strutturato: `FI18nError::Status`, `Diagnostic` di proprietà, dominio/chiave/lingua/nome. `NotFound` del resolver non deve avere errori; i fallimenti richiedono uno stato diverso da `Ok` e una diagnostica. I callback riusciti non devono restituire un errore.
- `FNativeCallContext::DiagnosticOutput` è un output in prestito per `FScriptError` di proprietà; i bridge VM e JIT preservano ID/argomenti e applicano il sito di chiamata corrente. `I18nServices` è l'accesso in prestito al servizio della chiamata corrente. I contesti creati da script catturano la selezione del servizio proprietario, non la VM.
- Configura `VeroScriptVm::SetI18nServices`, oppure `FEngineConfig::I18nServices` / `I18nLimits` di Engine/Session C++. I worker ereditano selezione e budget e usano i propri controlli di esecuzione. I contesti esistenti mantengono il proprio riferimento al servizio dopo una modifica della configurazione host.

## Compilazione ed esecuzione

Parser e compilatore consumano il comune `StandardLibrary::GetBindingCatalog`; le voci canoniche di memoria precedono i18n. L'opcode core-relative esistente mantiene il nome interno `CallMemory` e ora indicizza questo catalogo comune. Non viene introdotto alcun nuovo opcode né alternativa di `FValue`. `Memory::UsesRuntimeMemory` esclude le voci i18n. Il caricamento di bytecode/pacchetti verifica lo stesso catalogo; contesti, provider e payload personalizzati attivi sono valori a runtime e non vengono serializzati in una libreria.

AsmJit rifiuta le chiamate core-relative non supportate prima dell'ingresso, consentendo il fallback VM consolidato senza rieseguire un callback. I valori standard utilizzano i normali protocolli host di clonazione/uguaglianza; l'uguaglianza generale dei valori non richiede un hash di chiave. L'uguaglianza delle chiavi di Map/Set richiede comunque un protocollo di hash valido.

I normali metodi host con nome supportano gli overload per tipo di parametro. Le API script mantengono `text::message_key(domain,key)` / `text::message(domain,key,args)` e `format` / `format_with`; la formattazione tipizzata non chiama implicitamente l'implementazione posizionale solo stringa di `std::format`.

## Validazione

`VeroScriptI18nTests` copre precisione scalare, dati di proprietà/COW, provider, versioni, pubblicazione concorrente, rientranza, cancellazione/limiti di output, generici/contenitori/Attribute negli script, ereditarietà dei worker, round trip di bytecode/libreria, VM/Mixed/JIT e bridge diagnostici. La parte JIT viene eseguita quando è fornito un backend compatibile. `VeroScriptI18nExample` collega il Core e un SDK Bytecode VM corrispondente.

[Esempio SDK I18n](../../../Examples/I18n/README.md) · [API utente](../../User/it-IT/standard-library/i18n.md).

<!-- docs-navigation -->

---

[Documentazione sviluppatori](index.md) · [en-US](../en-US/i18n-runtime.md) · [de-DE](../de-DE/i18n-runtime.md) · [es-ES](../es-ES/i18n-runtime.md) · [fr-FR](../fr-FR/i18n-runtime.md) · [it-IT](i18n-runtime.md) · [ja-JP](../ja-JP/i18n-runtime.md) · [ko-KR](../ko-KR/i18n-runtime.md) · [pt-BR](../pt-BR/i18n-runtime.md) · [ru-RU](../ru-RU/i18n-runtime.md) · [zh-CN](../zh-CN/i18n-runtime.md) · [zh-TW](../zh-TW/i18n-runtime.md)
