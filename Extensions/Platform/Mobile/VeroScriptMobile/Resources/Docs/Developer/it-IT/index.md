# Mobile — Documentazione per sviluppatori

Mantieni il dispatch dell'interfaccia utente e il ciclo di vita dell'applicazione nell'adattatore di piattaforma o nell'host; il Core rimane indipendente dalla piattaforma. Le build solo embedded escludono CLI/strumenti desktop ed esportatori di linguaggio. Interop statico appartiene al grafo delle dipendenze sorgente o all'archivio iOS unito; il pacchetto Interop desktop rimane condiviso. L'identità della piattaforma deve distinguere Android/Linux, iOS/macOS e dispositivo/simulatore. Il consenso della piattaforma non dimostra la presenza di un backend compilato/selezionato né l'accettazione su dispositivo. Testa importazione di risorse, invalidazione/corruzione della cache, limiti di input/output, annullamento e distruzione.

```text
cmake -S . -B build/embedded -DVS_BUILD_VEROSCRIPT_EMBEDDED_ONLY=ON -DVEROSCRIPT_BUILD_ASMJIT_BACKEND=OFF -DBUILD_TESTING=ON
cmake --build build/embedded --config Release --target VeroScriptMobileTests
```

`package-veroscript-mobile.py` produce output sperimentale separato e rifiuta una destinazione già esistente; non pubblica nella raccolta di rilascio desktop.

Le versioni delle toolchain e l'accettazione specifica per piattaforma sono mantenute in [Android](../../../../../VeroScriptAndroid/Resources/Docs/Developer/it-IT/index.md) e [iOS](../../../../../VeroScriptIOS/Resources/Docs/Developer/it-IT/index.md).

[Documentazione utente](../../User/it-IT/index.md)


## Risorse mobile e localizzazione

<a id="mobile-localization"></a>

Il profilo di localizzazione `mobile` assembla Core, Session C++, Interop e `Extensions/Platform/Mobile/VeroScriptMobile/Resources/Localization`; esclude i cataloghi desktop di Tooling/UI. Android Gradle prepara cataloghi identici negli asset dell'AAR e il packager verifica l'esatta corrispondenza di byte e inventario. iOS li copia in `assets/localization`. Le applicazioni li estraggono e caricano esplicitamente prima di selezionare una lingua; la distribuzione non deve introdurre la scoperta automatica di ambiente o risorse su mobile. I pacchetti mobile contengono file funzionali, risorse di runtime e note legali. Omettono README, manuali ed esempi; ottieni la documentazione utente integrata dalla distribuzione separata Resources. I percorsi delle risorse native e i requisiti di accettazione su dispositivo rimangono invariati.

`TranslateMessage` su mobile delega attraverso la C ABI pubblica. La proprietà dei buffer di traduzione e il comportamento in caso di errore sono specificati in [Interop](../../../../../../../../VeroScriptInterop/Resources/Docs/Developer/it-IT/abi-and-lifetime.md); la codifica JNI Android è mantenuta in [Android](../../../../../VeroScriptAndroid/Resources/Docs/Developer/it-IT/index.md).

Le impronte di implementazione del Core e di AOT target includono `Shared/Private/VeroScriptFloatParsing.h`, `VeroScriptFloatFormatting.h` e `VeroScriptJsonString.h`. Le distribuzioni sorgente Python includono tutti gli input `Shared/Private` richiesti, compreso `VeroScriptDarwinPaths.h` per il runtime Application/package. Il digest sorgente Python per Android copre anche Application e i relativi sorgenti C. Questi sono input privati di build, non header pubblici dell'SDK né evidenze di accettazione su dispositivo.

<a id="mobile-execution-worker"></a>

`Private/VeroScriptMobile.cpp::WithCompilerStack` controlla lo stack del chiamante su Android/Apple. Sotto gli 8 MiB crea un pthread da 8 MiB e ne attende il join in modo sincrono; altrimenti l'esecuzione rimane sul chiamante. Il worker possiede la creazione, l'esecuzione e la distruzione dell'intera FSession, non del solo parsing. Cattura le eccezioni e le risolleva dopo il join. Preserva la pulizia del puntatore alla sessione attiva sotto il mutex di annullamento prima della distruzione della sessione e la pulizia dello stato esterno di esecuzione su ogni uscita. Le chiamate dirette a FSession non usano questo helper; l'host fornisce il loro stack. Il budget non innalza i limiti di annidamento del linguaggio, profondità di chiamata o esecuzione. Testa input validi con stack ridotto, diagnostica dei limiti del parser, propagazione delle eccezioni, annullamento e riutilizzo. La fixture Android include il ripristino da annidamento limitato; i test di regressione Apple fissano esplicitamente lo stack del chiamante a 512 KiB.

<a id="mobile-message-coverage"></a>

Mantieni completo il catalogo Mobile per errori di sessione/runner C++, validazione AOT/Java Android ed errori factory/backend iOS. La validazione nativa C++ e Java usa i punti di ingresso di traduzione esistenti; JNI/NSError traducono le eccezioni dell'adattatore al loro confine. Per std::system_error, traduci il contesto del progetto senza sostituirne il codice/categoria di errore; il suffisso del sistema operativo segue la lingua della libreria di sistema. Gli errori delle risorse mantengono il fallback esistente. Le chiavi di catalogo e gli insiemi di segnaposto devono coincidere in tutte le lingue registrate.

Gli host sorgente puri Core/C++/C possono disabilitare gli adattatori con `VEROSCRIPT_BUILD_MOBILE_ADAPTERS=OFF`. `VEROSCRIPT_INTEROP_STATIC=ON` è un'opzione di build sorgente/mobile statica, non una modifica alla distribuzione desktop condivisa di Interop.

Un SDK mobile ufficiale registra le esatte `bundledNativeVersions` dalle esportazioni CMake installate. La mappa dei componenti deve concordare tra tutte le slice. La versione di un componente può differire dal rilascio dell'SDK che la contiene o dalla versione del Core.

Le esportazioni dell'SDK Core mobile con il contratto di estensione nativa forniscono la versione nativa e le identità di build per la selezione sorgente CMake. C++ e Interop risolvono `VeroScriptBytecodeVm` alla versione esatta del prodotto VM selezionata da `VS_VEROSCRIPT_VM_VERSION`. I target mobile importati rifiutano un'identità sorgente Core o una versione di componente in conflitto nella stessa configurazione CMake. [Selezione dell'SDK Core](../../../../../../../../VeroScript/Resources/Docs/Developer/it-IT/build-and-assets.md#source-core-sdk-selection)

<!-- docs-navigation -->

---

[Documentazione per sviluppatori](../../../../../../../../Resources/Docs/Developer/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
