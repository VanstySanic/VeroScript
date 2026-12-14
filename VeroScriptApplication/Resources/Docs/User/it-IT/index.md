# Contenitori applicativi ed esecuzione

Usare `.vsapp` per distribuire un'applicazione eseguibile come contenitore ZIP standard. Contiene `veroscript-app.json`, `veroscript-app.files.json` e normalmente l'ingresso compilato `program/entry.bin`; sono supportati anche gli ingressi sorgente. Un file `.vslib` contiene una libreria compilata. Le distribuzioni installabili `.vspkg/.zip` utilizzano un file radice separato `veroscript-package.json` e devono essere installate prima dell'uso.

```sh
veroscript /absolute/application.vsapp
veroscript --check /absolute/application.vsapp
veroscript-runtime /absolute/application.vsapp -- argument1
veroscript-runtime /absolute/release-directory
veroscript --application-options /absolute/host-options.json /absolute/protected.vsapp
```

Lo stesso contenuto applicativo supporta un contenitore, una directory, uno ZIP di rilascio o un bootstrap PE/ELF opzionale. Un file EXE è opzionale. Runtime e dipendenze possono essere esterni o inclusi in modo indipendente. Viene utilizzato solo un ambiente fornito esplicitamente; il caricamento non risolve dipendenze, non installa pacchetti, non invoca hook di installazione e non scansiona `PATH`.

Per C++ usare `CreateApplicationServices()`, configurare facoltativamente un ambiente congelato o una policy di fiducia/target, quindi `FApplication::Open`, `Prepare` o `VeroScriptSession::LoadApplication`. `VeroScriptSession::LoadFile` e `VeroScriptEngine::RunFile` riconoscono contenitori e directory. `ReadEntryPackage` ispeziona l'immagine senza caricare factory native. La compilazione dell'ingresso sorgente utilizza lo stesso ambiente di moduli Core; le librerie in memoria e le mappature sorgente mantengono in vita i proprietari di byte immutabili.

Vedere [SDK C++ — Ordine di integrazione](../../../../../Extensions/Language/Cpp/Resources/Docs/User/it-IT/index.md#explicit-vm-selection).

L'ABI C offre `vs_interop_application_services_create`, `vs_interop_session_load_application` e `vs_interop_application_read`; rilasciare gli handle opachi con la corrispondente funzione `destroy`. Il file JSON delle opzioni contiene i percorsi assoluti `cacheRoot`, `stdlibSearchPaths`, `cryptoLibrary`, `keyring` e i campi di fiducia `requireSignature`, `minimumSignatures`, `requiredKeys`, `policyIdentity`. Le API esistenti per i byte dei pacchetti accettano normali ZIP applicativi. I wrapper di linguaggio che utilizzano queste API C condividono lo stesso caricatore invece di implementare ZIP o crittografia.

L'inventario dei contenuti copre ogni file memorizzato, inclusi byte di risorse/nativi/runtime/ambiente, descrittore e permessi eseguibili. File extra, traversal, collisioni di maiuscole/minuscole, file speciali, intestazioni ZIP locali non valide, limiti di dimensione/espansione e manifest non validi causano il fallimento. I percorsi dei contenuti sono UTF-8, separati da barra `/` e lunghi al massimo 511 byte (il limite di convalida dell'intestazione dell'archivio). I byte memorizzati vengono verificati prima dell'uso. Le cache scrivibili sono distinte dal contenuto applicativo, contengono ricevute di proprietà e usano lease cooperativi di processo dello stesso utente. Il contenuto corrotto della cache di proprietà viene riparato; le directory estranee vengono rifiutate. I publisher non possono sostituire una directory detenuta da un consumatore cooperativo.

La crittografia opzionale XChaCha20-Poly1305 IETF protegge immagini di ingresso compilate, librerie e blob di risorse selezionati esplicitamente. Lo ZIP radice e i metadati restano leggibili; le importazioni sorgente crittografate e gli ZIP di installazione crittografati non sono supportati. L'adattatore libsodium esplicito carica una libreria nativa assoluta e mantiene il relativo lease del modulo. Core legge solo testo in chiaro autenticato dopo la verifica. Non viene creata alcuna libreria temporanea in chiaro.

I record Ed25519 sono array da 1 a 16 voci con tipo, lunghezza esatta in byte, SHA-256 e ID/versione della chiave vincolati nel messaggio di firma. Le firme interne del contenuto usano `veroscript-app.files.json.sig.json`; i record di artefatti autonomi usano `<filename>.sig.json`. Le chiavi pubbliche attendibili e le soglie minime di chiavi indipendenti provengono dal consumatore. La rimozione di una firma non può disabilitare una policy di firma obbligatoria del consumatore. Gli alias di chiave non contano come firmatari indipendenti. I record sconosciuti o non attendibili non possono soddisfare la policy. Servizi richiesti falliti o mancanti non attivano mai un fallback al testo in chiaro.

La firma del codice della piattaforma rimane un passaggio di build della piattaforma. Accodare il contenuto a file singolo prima della firma Authenticode; usare un wrapper esterno appropriato della piattaforma per i formati che sigillano il contenuto delle directory. La delega del runtime avviene al massimo una volta e passa configurazione esplicita su file e argomenti dello script, non callback native né memoria segreta. GUI, ciclo di vita mobile, approvazione degli store del sistema operativo e firma specifica della piattaforma non sono forniti da questo servizio.

`VeroScriptSession::ReloadApplication` prepara insieme lo stato dello script e l'ambiente dei contenuti ed esegue il rollback di entrambi se l'inizializzazione fallisce. Un catalogo di binding nativi modificato richiede `LoadApplication` e un nuovo ciclo di vita dell'applicazione. Rilasciare le radici esterne dei valori dello script prima di sostituire il codice. Rispettare il contratto esistente sul thread proprietario della Session; l'annullamento non può interrompere una callback host bloccante arbitraria.

Installare i target SDK con `find_package(VeroScriptApplication 0.8.1 EXACT CONFIG REQUIRED)` e collegare `VeroScript::VeroScriptApplication`. I servizi di runtime dei pacchetti e di build dispongono di pacchetti CMake esportati separati. Il descrittore del componente runtime identifica la build effettiva di Core, sistema operativo, CPU, ambiente e ABI; è indipendente dal descrittore della radice del componente dell'installazione dei pacchetti.

Gli ingressi sorgente mantengono i valori predefiniti `compile` di proprietà (definizioni, macro di funzione, percorsi di importazione implicita sicuri e flag di visibilità). Usare `FPreparedApplication::CompileSource` per il punto di ingresso comune di compilazione; `VeroScriptSession::LoadApplication` lo chiama automaticamente. Le firme delle applicazioni in directory e a file singolo utilizzano l'ambito del contenuto; la firma nativa della piattaforma rimane separata.

Il riassemblaggio di un'applicazione firmata richiede una nuova policy di firma esplicita per il nuovo contenuto.

Le applicazioni GUI utilizzano lo stesso contenitore `.vsapp`. `gui-compile` fornisce l'immagine GUI precompilata e le risorse; il controllo/anteprima GUI e i normali comandi CLI inspect/check/run utilizzano lo stesso file. L'esecuzione richiede un host abilitato alla GUI e i provider compatibili selezionati esplicitamente.

Le regole unificate di selezione automatica, esplicita e disabilitata sono documentate in [Selezione dei backend di servizio](../../../../../VeroScript/Resources/Docs/User/it-IT/introduction.md#backend-selection).

## Opzioni del backend di esecuzione del Runtime autonomo

Posizionare le opzioni host prima del percorso dell'applicazione e gli argomenti dell'applicazione dopo `--`. `--vm-backend` e `--jit-backend` scelgono i servizi di esecuzione, separatamente dai provider di piattaforma/grafica/GUI/immagini/font/layout del testo. Accettano `auto`, `none`, file/directory compatibili oppure ID installati quando un ambiente di pacchetti fornisce il risolutore. La selezione automatica della VM può utilizzare il fallback fornito dal prodotto; la disabilitazione esplicita non viene sovrascritta. I comandi seguenti verificano/preparano l'applicazione senza chiamarne il punto di ingresso, quindi la eseguono con JIT disabilitato. I contenitori GUI richiedono comunque un host abilitato alla GUI corrispondente e i relativi provider compatibili.

```sh
veroscript-runtime --check --vm-backend auto --jit-backend none /absolute/application.vsapp
veroscript-runtime --vm-backend auto --jit-backend none /absolute/application.vsapp -- argument1
```

I percorsi del contenuto applicativo e della cache devono utilizzare voci fisiche del file system. Su macOS, gli alias di sistema di proprietà di root `/tmp`, `/var` e `/etc` sono accettati solo quando si risolvono rispettivamente in `/private/tmp`, `/private/var` e `/private/etc`. Altri collegamenti simbolici e voci speciali rimangono rifiutati; ciò non consente collegamenti all'interno del contenuto applicativo o delle cache.

Il campo `requirements.coreVersion` del descrittore dell'applicazione utilizza una stringa numerica `major.minor.patch`. Lo schema ne verifica la forma. Il caricatore dell'applicazione richiede una corrispondenza esatta con il Core installato quando convalida il descrittore. Ricompilare l'applicazione per il Core selezionato anziché modificare il campo della versione in un archivio esistente.

Le applicazioni desktop compilate con `bundle.environment = {"mode": "external", "provision": "locked"}` supportano il provisioning al primo avvio delle dipendenze esterne bloccate tramite `VeroScriptApplication`: gli avvii a caldo aprono uno snapshot di lease in sola lettura senza acquisire il lock di provisioning, mentre gli avvii a freddo o di ripristino acquisiscono un lock esclusivo privato dell'applicazione per installare l'esatto ambiente bloccato.

## Flusso di lavoro per le dipendenze esterne bloccate

Le applicazioni compilate con `bundle.environment = {"mode": "external", "provision": "locked"}` vincolano la propria identità di lock attraverso apertura, preparazione, riapertura e passaggio dal bootstrap al Runtime (`APP-01`).

- `--check` e `--no-install` sono rigorosamente in sola lettura e non scrivono mai in `--application-data-root`; su un'applicazione bloccata non ancora predisposta escono con codice diverso da zero senza creare la radice dati.
- L'avvio a freddo installa l'esatto ambiente bloccato nella directory scrivibile `--application-data-root` (aggiungere `--offline` quando sono inclusi archivi vendored). Gli avvii a caldo successivi riutilizzano lo snapshot di lease in sola lettura e `--check` restituisce `0`.
- Gli host Runtime puramente consumatori privi di capacità di installazione possono esportare il progetto bloccato e installarlo manualmente:

```sh
veroscript-runtime --check --offline --application-data-root /absolute/data-root /absolute/ext-locked.vsapp
veroscript-runtime --offline --application-data-root /absolute/data-root /absolute/ext-locked.vsapp -- arg1
veroscript-runtime --offline --no-install --application-data-root /absolute/data-root /absolute/ext-locked.vsapp -- arg1

# Manual export and locked install for pure-consumer Runtime:
veroscript-runtime --export-dependencies /absolute/export-dir /absolute/ext-locked.vsapp
veroscript install --path /absolute/export-dir --locked --offline
veroscript-runtime --path /absolute/export-dir /absolute/ext-locked.vsapp -- arg1
```

<!-- docs-navigation -->

---

[Documentazione utente](../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
