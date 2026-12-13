# Documentazione per sviluppatori — JetBrains

Le responsabilità condivise tra editor e strumenti nativi e la manutenzione localizzata sono mantenute in [Integrazione comune degli editor](../../../../../../../../Resources/Docs/Developer/it-IT/editors.md).

Usa `VeroScriptBundle` / `DynamicBundle` con risorse `.properties` localizzate. Valida i segnaposto `MessageFormat` e gli apostrofi con escape, inclusa la sostituzione reale degli argomenti quando l'esecuzione è consentita.

Usa JDK/JVM 21, Gradle 9.5.0, Kotlin 2.4.0 e IntelliJ Platform plugin 2.19.0. Compila rispetto a Rider 2026.1.2 per l'integrazione opzionale del completamento in Rider. Sia IntelliJ IDEA sia Rider utilizzano lo stesso archivio, con build minima `261.24374.151` e ramo superiore `262.*`. Imposta `VEROSCRIPT_TEST_RUNTIME` sugli strumenti estratti correnti per i test nativi; se non impostata, i test vengono esplicitamente saltati. La variabile opzionale `VEROSCRIPT_TEST_JIT_BACKEND` abilita i test reali di selezione del modulo. I controlli sulla struttura SDK e uno ZIP impacchettato non sostituiscono l'accettazione UI su Rider.

```sh
./gradlew test verifyPluginProjectConfiguration verifyPluginStructure buildPlugin
./gradlew verifyPlugin
```

`gradlew.bat` (Windows) · `bash ./gradlew` (Linux) · `-PlocalIdePath=/absolute/path/to/Rider`

[Standard](../../../../../../../../Resources/Docs/Standards/it-IT/GENERAL.md)

I test di regressione nativi coprono completamento di namespace/membri `std::memory`, grafia del sorgente, hover, diagnostica e delta invariato dei token semantici. I test DAP usano il trasporto LSP4J del plugin per espandere buffer/viste e watch, rifiutare scritture su campi di ispezione e verificare la conservazione dell'identità con invalidazione dei riferimenti dopo lo stepping. I numeri nei metadati restano stringhe di protocollo; `variablesReference` è un handle opaco, non un indirizzo di memoria.

Per variabili con conteggio dei figli, richiedi pagine DAP limitate e termina l'espansione a una risposta breve. Senza conteggi, recupera uno snapshot completo ed effettua la paginazione localmente; una risposta di 100 elementi da sola non dimostra il supporto alla paginazione. Vincola sia le risposte asincrone sia i callback di pagina in cache alla generazione di pausa corrente e alla durata del nodo. I test di regressione coprono elenchi vuoti, 99/100/101/250 figli, risposte brevi, snapshot ripresi e un array Runtime reale di 100 elementi.

I tooltip passivi del debugger tracciano solo gli editor nel progetto della sessione. Gli errori di continue, step e pause si applicano solo alla generazione del comando; gli errori scaduti non influiscono sugli arresti successivi. Un errore di pausa corrente viene segnalato senza disconnettere, mentre la perdita di trasporto termina comunque la sessione indipendentemente. Le fixture di protocollo e popup coprono questi confini, inclusi entrambi gli ordini di arrivo di una risposta di errore di pausa e di una notifica di arresto.

I test di regressione sugli alias esportati coprono `export using` ed `export typedef` tramite una facciata sorgente, inclusi completamento, esclusione degli alias privati, hover e navigazione alla definizione. Anche CLI Run/Check verificano una facciata che importa un `.vslib` compilato dallo stesso Runtime. Si tratta di test nativi di protocollo/processo, non di accettazione UI su Rider.

Il lexer locale segue la parola chiave `constexpr` del Core. Le variabili DAP i cui `presentationHint.attributes` contengono `readOnly` non offrono alcun modificatore; gli altri attributi di presentazione non alterano la scrivibilità e le capacità di host/dominio continuano a governare la modifica. I casi di regressione coprono i confini delle parole chiave e figli di variabili in sola lettura, scrivibili e annotati in altro modo.

## Estensioni di compilazione e sorgenti generati

I valori `column` dei frame `stackTrace` DAP utilizzano già UTF-16 con base 1, inclusi file locali, snapshot con `sourceReference` positivo e domini live. Quando il testo della riga dell'editor è disponibile, il client cambia solo la base a zero, limita la posizione a quella riga ed evita di spezzare le coppie surrogate; non deve convertire nuovamente dai byte UTF-8. I casi di regressione di coordinate e controller coprono testo CJK, caratteri supplementari e CRLF.

I riferimenti sorgente di debug vengono risolti in modo asincrono prima di presentare frame di stack iniziali o paginati. Memorizza in cache file immutabili in sola lettura per riferimento positivo all'interno di una connessione, anche quando viene fornito un percorso locale. Mantieni gli snapshot al di fuori delle operazioni di progetto e di LSP. Gli errori di recupero sorgente preservano la pausa; i controlli di generazione rifiutano arresti ritardati e la dismissione rilascia la cache. I test di regressione nativi coprono import del compilatore sorgente, completamento/hover/navigazione generati e stepping in corpi generati, oltre alle macro pubbliche importate. Gli strumenti autonomi scoprono gli import del compilatore sorgente; i registri di elaborazione nativi e `ModuleEnvironment` sono opzioni API host, non impostazioni JSON di inizializzazione LSP. Le richieste sorgente fallite vengono rimosse dalla cache così che caricamenti successivi dello stack possano riprovare; i riferimenti duplicati all'interno di una pagina di stack vengono recuperati una sola volta.

Il plugin avvia un LSP autonomo con le radici di progetto di Rider. Per i target di navigazione `veroscript-module:` negoziati, richiede `veroscript/moduleSource` con l'URI originale sulla connessione proprietaria. Il client valida lo snapshot prima di mostrare un file in sola lettura e lo esclude dalla sincronizzazione dei documenti. I target scaduti richiedono una nuova navigazione.

La corrispondenza delle annotazioni rimane in Tooling/Core; il client preserva la grafia del sorgente e le etichette del server. I test di regressione nativi coprono la modifica della policy `caseSensitive` di una definizione di catalogo senza riavvio, annotazioni del compilatore a maiuscole/minuscole miste in LSP/DAP, completamento di `matches_name`/`case_sensitive` ed etichette dei parametri callable. Una fixture di protocollo di dominio copre anche un evento di arresto che arriva prima della risposta di attach, incluse la disponibilità delle capacità e la successiva ripresa.

## Presentazione dell'editor

Il lexer grezzo dell'editor segue la continuazione dei commenti di riga del preprocessore usando confini immediati backslash-LF/CRLF; gli spazi orizzontali finali non continuano una riga. I test di regressione coprono riavvio dei token, intervalli troncati, conteggi lineari delle letture di caratteri, evidenziazione GUI inline e Invio in blocco vuoto dopo commenti e direttive completate. I test di regressione LSP nativi coprono catene annidate di callable, generici, alias, array/mappe e ricevitori impliciti, incluso lo shadowing privato. I test di regressione DAP mantengono l'ispezione in sola lettura delle varianti e dei figli di watch mantenendo modificabili le variabili locali non correlate.

Il target di documentazione usa in modo asincrono il trasporto LSP pubblico, adatta solo intestazioni Markdown riconosciute e conserva firme e descrizioni del server. Il target hover nativo è disabilitato per questo descrittore per evitare target duplicati. Timbro del documento, validità del file e stato del client rifiutano i risultati obsoleti; l'annullamento si propaga. Il renderer Markdown dell'IDE fornisce blocchi di codice con tema. I popup dei valori di debug rimangono separati. Solo i metadati localizzati riconosciuti dei tipi integrati associati a categorie di tipi native vengono uniti in tutte le sezioni del risultato del server; gli alias sorgente e gli esempi in blocchi fenced mantengono il proprio contenuto.

Il delegato di Invio esegue una singola sostituzione all'interno del comando IDE, preservando l'annullamento (undo) e usando l'indentazione del progetto. I controlli del lexer escludono commenti e stringhe; direttive, intestazioni continuate, selezioni, più cursori e analisi oltre il primo MiB, incluso il suffisso della riga corrente, ricorrono al normale Invio. La preferenza sulle parentesi graffe del progetto non riavvia LSP. Formattazione completa/parziale e diagnostica rimangono di proprietà del server. I test coprono rendering, invalidazione asincrona dei risultati, posizionamento del cursore, undo e diagnostica nativa da funzioni incomplete a complete. L'accettazione UI su Rider rimane un passaggio separato.

## Configurazione contestuale

I produttori contestuali accettano file locali salvati e normalizzano il modello ereditato
su Run/Check. Azzerano i campi esclusivi di attach e, per Check, argomenti dello script,
input e percorsi JIT, mantenendo impostazioni compatibili di directory di lavoro/ambiente/compilatore.
Check passa sempre `--backend=vm` senza modificare la preferenza salvata per il backend di Run.
La validazione della configurazione propaga inalterato l'annullamento dell'IDE anziché
visualizzarlo come errore di configurazione.

<a id="rider-platform-sdk"></a>

Quando `localIdePath` è assente, entrambi i progetti Rider risolvono l'archivio SDK multi-OS con `rider(platformVersion) { useInstaller = false }`; un installer di piattaforma non è l'SDK di sviluppo. `-PlocalIdePath=<directory>` seleziona invece un IDE locale esistente. Mantieni i requisiti fissati sopra per Rider/ramo di build, dipendenza dal plugin e JDK, e qualifica separatamente ogni sistema operativo target.

## Protocollo host preparato

Le modalità di configurazione aggiuntive `preparedLaunch` e `preparedProgramAttach` preservano i valori e i predefiniti legacy `run`/`check`/`attach`. Entrambe utilizzano la proprietà host TCP. Dopo che initialize restituisce esplicitamente la capacità booleana corrispondente, invia solo `launchMode: "prepared"` o `attachMode: "program"`, più gli esatti `ownerId` e `programId`. Non ereditare la semantica del progetto, non risolvere strumenti locali e non salvare documenti per questi target. Una capacità preparata mancante/falsa/non booleana o diversa rifiuta l'operazione prima di qualsiasi richiesta al target. Non è consentito alcun fallback al caricamento ordinario.

Analizza i metadati nativi per entrambe le risposte del target. `veroscriptHostId` deve corrispondere al proprietario richiesto, `veroscriptProgramId` deve corrispondere al programma ed è richiesto un ID di dominio non vuoto. Preserva le revisioni opache. Operazioni controllate dalle capacità, arresti anticipati, annullamento e teardown seguono le sessioni di dominio; la disconnessione usa per impostazione predefinita `terminateDebuggee=false`. Registra `veroscriptCoroutine` una sola volta, consumando le notifiche di attività senza alterare la generazione di pausa o la selezione del frame. I test di regressione del protocollo coprono la matrice delle capacità, gli errori di identità, gli argomenti limitati, l'annullamento e il comportamento legacy. Le fixture di protocollo grezzo non eseguono una VM. Qualifica separatamente il plugin distribuito e il Runtime effettivo; modifica la baseline verificata del Runtime solo dopo il superamento del candidato formale corrispondente.

<!-- docs-navigation -->

---

[Documentazione per sviluppatori](../../../../../../../../Resources/Docs/Developer/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
