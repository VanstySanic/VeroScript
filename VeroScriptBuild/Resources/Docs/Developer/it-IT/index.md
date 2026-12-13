# Manutenzione del servizio Build

## Pianificazione ed esecuzione

`FBuilder::Plan` congela il grafo, le identità di sorgenti/artefatti, i provider e il modello di launcher senza eseguire processori, factory o sottoprocessi. I percorsi di confine in `FBuildRequest` sono assoluti; i percorsi di configurazione vengono risolti rispetto alla radice del progetto selezionata senza modificare la directory del processo. `FServices` mantiene i cataloghi host, le callback e l'identità esplicita di toolchain/ambiente. La funzione `Plan` di un provider deve restare priva di effetti collaterali di esecuzione.

`FBuilder::Execute` ricontrolla gli input congelati; input modificati richiedono un nuovo piano. Tracciare ulteriori input dei provider tramite `FStepContext::TrackInput` senza sostituire un digest esistente. I riferimenti ad artefatti vengono interpretati solo nei campi di input dichiarati; le `options` dei provider rimangono JSON opaco. Le identità di cache includono configurazione, contenuto a monte, identità del provider e hash di output. La memorizzazione in cache personalizzata richiede un'identità deterministica esplicita del provider/toolchain; i processori dinamici e la compilazione sensibile a crittografia/fiducia vengono eseguiti in modo conservativo.

## Scansione e ispezione dei sorgenti

Vedere [Integrazione del servizio di build](../../User/it-IT/index.md#embedding-build-service) per l'interfaccia pubblica. Verificare separatamente il routing delle dichiarazioni e della build standard. Coprire input protetti o generati, risoluzioni di importazione obsolete, prove di input non riutilizzabili e output non validi del writer di pacchetti.

## Pubblicazione e policy dei target

Pubblicare ciascun target in modo atomico sul proprio volume con ricevute di proprietà. Non sovrascrivere mai output estranei o modificati. Il fallimento di un target successivo non annulla i target indipendenti già pubblicati. Mantenere attivi i proprietari degli artefatti e i lease di distribuzione mentre i consumatori utilizzano il contenuto. `Deploy` e `LeaseDeployment` consumano ambienti congelati già installati senza un fallback di installazione.

Convalidare il contenuto applicativo rispetto alla piattaforma/ABI del target selezionato, non dell'host di build; l'esecuzione nativa effettiva richiede comunque la validazione sul target. Le applicazioni sorgente conservano valori predefiniti di compilazione portabili e l'uso dell'ambiente `runtime+compile`, rifiutando percorsi di ricerca riservati allo sviluppo. I componenti runtime e i modelli di bootstrap sono input verificati espliciti; la modifica dei byte del modello invalida piano e cache. Mantenere i wrapper nativi della piattaforma e la firma separati dall'assemblaggio dei contenuti.

I processi ricevono array di eseguibile/argomenti senza shell. Gli script ristretti espongono helper dichiarati per input/output e applicano limiti; i provider e i processi nativi attendibili non costituiscono una sandbox del sistema operativo. La protezione delle risorse verifica le firme esistenti degli artefatti prima della trasformazione. La ricifratura decodifica una volta un'enveloppe esistente; la modifica di contenuto firmato richiede una nuova policy, mentre le copie invariate mantengono le proprie firme. Fallire prima della pubblicazione quando la verifica fallisce e non serializzare mai chiavi segrete nella configurazione o negli artefatti.

## Integrazione e verifica

Mantenere coerenti `Public/VeroScriptBuild.h`, la pianificazione/esecuzione del grafo, `Resources/Schemas/veroscript-build.schema.json`, il parsing CLI e gli adattatori Application/pacchetti. La build radice abilita `VeroScriptBuildTests`; `Resources/Examples/hello` e `Resources/Examples/generated` verificano gli output di applicazione/libreria/distribuzione e i generatori di script. I controlli di manutenzione devono coprire piani obsoleti, invalidazione della cache, lease dei proprietari, selezione dei target, errori di firma e pubblicazione atomica. I flussi di lavoro CLI e gli esempi eseguibili sono nella guida utente; l'esecuzione e la firma sulla piattaforma richiedono una validazione registrata separata.

<!-- docs-navigation -->

---

[Guida utente](../../User/it-IT/index.md) · [Documentazione per sviluppatori](../../../../../Resources/Docs/Developer/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
