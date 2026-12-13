# Contratto di build e test C++

## Target

Il gruppo C++ viene compilato tramite i target di modulo `VeroScriptCpp`, `VeroScriptCppAot`, `VeroScriptCppFrontend`, `VeroScriptCppBindGen` e `VeroScriptCppTranspiler`. Ogni target di libreria esclude i propri sorgenti di test mirati; i test si collegano al target pubblico che verificano.

## Categorie di test

I test coprono la compilazione degli header pubblici, l'integrazione di engine/sessione, l'integrazione JIT, l'output AOT su singolo sorgente e bundle, il parsing/fusione/mappatura dei tipi del frontend, la generazione di cataloghi/riferimenti di BindGen e la generazione di sorgenti/mappe del Transpiler. Quando una modifica altera un risultato pubblico, un artefatto generato, una diagnostica o una regola del sottoinsieme supportato, è necessario estendere la categoria corrispondente anziché affidarsi a un singolo test end-to-end.

## Confine di installazione

Gli header pubblici e le librerie generate sono input di installazione. I file README e i riferimenti API generati sono artefatti di documentazione, non header di implementazione. Un consumer installato non deve richiedere alcun percorso dell'albero di build.

Il pacchetto C++ distribuito indipendentemente fornisce `VeroScriptCppConfig.cmake` sotto il proprio modulo obbligatorio `Runtime`. I consumer aggiungono sia la radice dell'SDK Core corrispondente sia la directory `Runtime` del pacchetto C++ a `CMAKE_PREFIX_PATH`, chiamano `find_package(VeroScriptCpp <version> EXACT CONFIG REQUIRED)` e collegano `VeroScript::VeroScriptCpp`. I componenti opzionali `Tools` e `Aot` espongono i propri target importati solo quando sono installati i relativi moduli fratelli.

Il pacchetto C++ registra l'identità SHA-256 della libreria Core proveniente dalla stessa build di rilascio. La configurazione fallisce se viene combinato con un SDK Core della stessa versione proveniente da un'altra build. La pipeline di rilascio deve compilare ed eseguire `Extensions/Language/Cpp/VeroScriptCpp/Resources/Examples/CppMinimal` utilizzando esclusivamente percorsi del pacchetto preparato prima di creare l'archivio o il programma di installazione; non sono consentiti percorsi di inclusione o libreria del repository.

## Gate di integrazione della memoria

`VeroScriptCppMemoryIntegrationTests` copre le quote configurate su Engine, le chiamate successive su Session, i servizi di memoria nativi, il rollback di identità e quote durante l'hot reload, la pulizia degli script prima della chiusura del dominio e il rilascio dei lease dopo la distruzione della Session. `CppMinimal/memory.cpp` è il consumer installato del componente Runtime. Eseguire entrambi insieme a `VeroScriptMemoryTests`, ai test Session/debug/JIT e ai test di rifiuto AOT quando si modifica il contratto della memoria. L'argomento backend opzionale esercita un modulo JIT reale. Vedere [regole della memoria dell'host](../../User/it-IT/embedding.md).

## Gate di regressione per pulizia e AOT

`VeroScriptCppSessionDebugTests` copre la rientranza dei callback di pulizia durante clear, sostituzione, disabilitazione dell'hot reload, rilascio di callable e distruzione, incluso il rifiuto di nuove radici trattenute e il riutilizzo dopo la pulizia. `VeroScriptCppJitContractTests` verifica l'invalidazione della cache per la registrazione nativa strutturata. Eseguire `VeroScriptCppAotHelloTests` con `VEROSCRIPT_AOT_REQUIRE_NATIVE=1` come gate di rilascio: compila ed esegue il C++ generato, confronta i risultati con la VM e controlla effetti collaterali di incremento/decremento, cicli di vita, larghezze scalari generiche ed errori di overflow. `VeroScriptCppAotEmitTests` verifica inoltre il rifiuto esplicito dell'incremento/decremento non supportato su tipi utente, incluse le specializzazioni generiche.

## Gate di integrazione delle macro di modulo

`VeroScriptCppEngineIntegrationTests` copre i seed di macro dell'host, gli overlay, la visibilità esplicita/riesportata/implicita, le cache di sorgenti e file, l'invalidazione delle dipendenze, l'hot reload, la conservazione delle dipendenze fallite, le diagnostiche degli import fisici e le interfacce macro delle librerie private dei simboli. `VeroScriptCppAotHelloTests` confronta il codice nativo generato con la VM per le macro variadiche pubbliche e l'espansione lato chiamante. `CppMinimal/main.cpp` consuma i metadati macro esportati tramite gli header dell'SDK preparato. Eseguire questi test quando cambiano il preprocessamento dei moduli o le interfacce bytecode.

## Gate di integrazione delle annotazioni

`VeroScriptCppAnnotationTests` verifica la validazione/esecuzione su Engine, il caricamento da sorgente/file e l'hot reload su Session, le diagnostiche non fatali, le cache di dipendenza e i processori non memorizzabili in cache su VM/Mixed/JIT reale. Verifica inoltre il rifiuto della rientranza dei callback durante il caricamento da sorgente/file, la compilazione separata e il ricaricamento, oltre alla conservazione dello stato e al riutilizzo dopo l'annullamento. `VeroScriptCppAotEmitTests` assicura che un budget di generazione aumentato sopravviva senza una seconda preparazione predefinita. Il test nativo `VeroScriptCppAotHelloTests` confronta corpi virtuali generati, corpi generici separati e ambiti di dichiarazione/implementazione. Il consumer dell'SDK verifica gli header installati, la registrazione dei processori e le API Session/AOT.

## Transpilazione di progetto e transazioni sui file

`VeroScriptCppTranspilerTests` verifica i confini finali dei moduli, l'ambito di implementazione, il dispatch virtuale, i valori predefiniti e le diagnostiche sul file originale. `VeroScriptCppTranspilerNativeTests` compila ed esegue la pipeline di progetto C++ → VeroScript → C++. `VeroScriptCppFrontendTests` copre il rifiuto esplicito della sintassi non supportata, i percorsi normalizzati, le identità degli hard link e la protezione dalle collisioni prima delle scritture. Il parsing in batch, la protezione degli input CLI e le transazioni di output condividono `FFilePathSet`; le identità fisiche non disponibili mantengono i precedenti controlli sugli alias.

## Gate di integrazione del terminale host

`VeroScriptCppConsoleTests` verifica le capacità del terminale, l'output testuale esatto e il raggruppamento di `print`, il rifiuto dei permessi, gli errori dei callback dell'host, il ripristino di stile/cursore dopo errori di runtime ed esaurimento delle istruzioni, le chiamate ripetute su Session e i flussi di output semplici su VM, Mixed e un backend JIT reale. I confronti nativo/VM in `VeroScriptCppAotHelloTests` verificano l'ordine di valutazione degli argomenti di colore e cursore, inclusi gli effetti collaterali prima di un errore di validazione. `CppMinimal/main.cpp` dell'SDK preparato verifica l'interfaccia host pubblica e il ripristino dopo l'esecuzione. Eseguire questi gate quando cambia il contratto del terminale.

Il gate nativo controlla inoltre gli entry point con e senza argomenti da riga di comando: errori dell'adattatore, eccezioni standard e non standard e flussi diagnostici in errore devono restituire un fallimento e completare la pulizia.

I gate dei worker verificano anche che le eccezioni standard e non standard durante la costruzione della guardia del terminale facciano fallire il task e che il ripristino del terminale si completi prima che venga segnalato il completamento del task.

## Gate AOT di valutazione e riferimenti

I confronti nativo/VM in `VeroScriptCppAotHelloTests` coprono l'ordine degli argomenti e le conversioni per chiamate ordinarie, generiche, di estensione e costruttori, snapshot di valore, parametri `ref`, operatori a corto circuito, assegnazioni composte e inizializzazione di callable globali. I valori funzione sono valutati dopo gli argomenti, rispecchiando la VM; i ricevitori di istanza sono valutati per primi. I riferimenti indicizzati devono rimanere validi quando argomenti successivi espandono o riassociano un contenitore, e una conversione di indice non valida deve fallire prima degli effetti collaterali degli argomenti successivi. Le espressioni scalari pure restano dirette; gli argomenti valore catturati vengono spostati nelle chiamate per evitare una copia aggiuntiva.

I test di regressione sulle assegnazioni verificano anche che il risultato rimanga un valore dopo la distruzione di un ricevitore salvato. Le scritture indicizzate semplici ripristinano il contenitore salvato nella variabile o nel campo originale; gli indici lineari annidati e le globali qualificate risolvono il proprio percorso di storage corrente. Il rebinding del lato destro (RHS) deve preservare gli stessi alias e la stessa identità di oggetto della VM. I controlli dei limiti per l'assegnazione indicizzata semplice avvengono dopo gli effetti collaterali del lato destro, mentre la conversione dell'indice del percorso di riferimento avviene prima di essi. Le scritture indicizzate scalari senza conversioni restano dirette per evitare di copiare un array nativo.

Il consumer `CppMinimal` distribuisce la libreria standard e le risorse di localizzazione dell'SDK Core corrispondente accanto all'eseguibile a ogni build, incluse le build che non eseguono il relink. La distribuzione deve ripristinare i file mancanti e aggiornare le risorse SDK modificate sia con Visual Studio sia con i generatori Ninja/Make.

Vedere [C++ AOT — Ritorni per riferimento e ciclo di vita della valutazione](../../User/it-IT/aot.md#reference-return-lifetime).

Gli alias indicizzati persistenti e i ritorni di riferimento indicizzati richiedono percorsi di storage gestiti. Anche i riferimenti persistenti ottenuti da ricevitori valore temporanei richiedono proprietari gestiti. Questi casi sono esplicitamente rifiutati da AOT; utilizzare il backend VM.

I campi impliciti delle struct ricevono i valori predefiniti dei campi dello script, inclusi i tipi di campo generici e gli array a dimensione fissa. L'inizializzazione dello storage non esegue il corpo del costruttore della struct.

Il gate nativo controlla gli alias locali trattenuti di campi, i cicli di vita dei ricevitori senza argomenti, la valutazione singola delle destinazioni di assegnazione per riferimento, nonché l'overflow e il narrowing dei riferimenti numerici. I test di emissione richiedono il rifiuto esplicito di ricevitori con pulizia e di alias locali restituiti. Le definizioni di membri, distruttori, campi statici e template aperti seguono i layout completi dei tipi e le dichiarazioni degli accessor globali; il gate nativo copre l'accesso anticipato alle globali nonché membri e campi statici di template con vincoli.

Il gate controlla inoltre gli alias diretti e annidati di campi, i riferimenti negli inizializzatori `for`, i ricevitori membro e catturati, i campi generici e lo storage predefinito dei campi struct. I test di emissione rifiutano lo storage indicizzato persistente e gli alias di ricevitori valore temporanei. I controlli di pulizia ricorsiva effettuano uno snapshot dei nomi dei tipi prima di ricerche che potrebbero registrare specializzazioni generiche.

## Compilazione, installazione e test dell'host C++ condiviso

<a id="shared-host-build"></a>

La build sorgente desktop completa può abilitare `VeroScriptCppHost` su Windows, Linux o macOS. `VEROSCRIPT_BUILD_CPP_HOST_LIBRARY` è impostato per default su `OFF` e richiede il target `VeroScriptBytecodeVm`. Compilare dalla radice del repository e utilizzare un prefisso di installazione scrivibile.

```sh
cmake -S . -B build/cpp-host -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON -DVEROSCRIPT_BUILD_VM_BACKEND=ON -DVEROSCRIPT_BUILD_CPP_HOST_LIBRARY=ON
cmake --build build/cpp-host --config Release --target VeroScriptCppHost
cmake --install build/cpp-host --config Release --prefix sdk/cpp-host --component VeroScriptExecutionContract
cmake --install build/cpp-host --config Release --prefix sdk/cpp-host --component VeroScriptCppHost
ctest --test-dir build/cpp-host -C Release -R '^VeroScriptCppHostInstalledTests$' --output-on-failure
```

`VeroScriptCppHostConfig.cmake` richiede la versione esatta dell'SDK di `VeroScriptExecutionContract`. La factory controlla l'ABI dell'estensione nativa più l'ID di layout dell'host C++ prima di accedere all'host. Mantenere i componenti host, provider e libreria provenienti da una stessa build. In una build nativa con `BUILD_TESTING` abilitato, `VeroScriptCppHostInstalledTests` installa i due componenti nel proprio prefisso di test e compila un host separato e un provider solo header. Verifica il rifiuto dell'ABI, la registrazione, l'esecuzione degli script e il ciclo di vita del provider dopo il rilascio della sessione.

Il packager desktop prepara le esportazioni dell'host condiviso e il contratto di esecuzione corrispondente nel componente C++ `Runtime` quando la build abilita l'opzione. L'impacchettamento nativo verifica un consumer indipendente rispetto a quel prefisso preparato. L'assemblatore cross controlla l'immagine di destinazione e gli import CMake rilocabili, con la verifica runtime sul target registrata separatamente. I pacchetti C++ mobile disabilitano esplicitamente l'host condiviso e ne omettono gli header e i binari.

<!-- docs-navigation -->

---

[Documentazione per sviluppatori](index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/it-IT/index.md)

Lingua: [en-US](../en-US/build-and-tests.md) · [de-DE](../de-DE/build-and-tests.md) · [es-ES](../es-ES/build-and-tests.md) · [fr-FR](../fr-FR/build-and-tests.md) · [it-IT](build-and-tests.md) · [ja-JP](../ja-JP/build-and-tests.md) · [ko-KR](../ko-KR/build-and-tests.md) · [pt-BR](../pt-BR/build-and-tests.md) · [ru-RU](../ru-RU/build-and-tests.md) · [zh-CN](../zh-CN/build-and-tests.md) · [zh-TW](../zh-TW/build-and-tests.md)
