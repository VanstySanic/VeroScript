# Network: Proprietà del codice sorgente

Network gestisce contesti opachi, operazioni, quote e contratti condivisi di flussi e file; Http e WebSocket gestiscono le facciate di protocollo e i relativi binding. Boost gestisce Asio/Beast, l'integrazione con OpenSSL e `BoostRuntime`; Curl gestisce il client HTTP e i sorgenti curl. Preserva l'identità di servizio/foundation, le ancore del ciclo di vita dell'immagine creatrice e i blocchi di controllo delle facciate restituite anche dopo lo scaricamento del modulo.

Il gestore pacchetti pubblica i provider registrati e le impostazioni dei servizi di progetto nell'ambiente del modulo. Network, HTTP, WebSocket e P2P risolvono i backend dall'ambiente attivo a runtime. Gli host manuali possono pubblicare i propri provider allo stesso modo oppure fornire una sovrascrittura tramite `FBackendCatalog::Binding()`. Per una sovrascrittura, registra tutti i provider e poi chiama `Update`. Il binding è disponibile solo ai consumer. Ricompila le immagini partecipanti in seguito a modifiche di contratto, foundation o identità Core corrispondente.

`Public` · `Internal` (hook di provider versionati) · `Private` · `Resources/Docs` · `Resources/Examples` · `Resources/Localization` · `Resources/Tests` · `Resources/Tools/CMake`

`VeroScriptNetwork/Internal` → `VeroScript::NetworkProvider` (contesto/operazione opachi, quote, flussi e hook di upgrade).

`Modules/Network/Backend/VeroScriptBoost/Private/Runtime` → `VeroScriptBoostRuntime`; `Modules/Network/Backend/VeroScriptCurl/Private` → client HTTP. `VeroScriptNetwork/Resources/Tools/CMake` gestisce gli helper di build condivisi per frontend e provider. Network, Http e WebSocket possiedono ciascuno il proprio template di configurazione pacchetto sotto la rispettiva directory `Resources/Tools/CMake`; le radici di categoria coordinano esclusivamente i target CMake.

L'SDK installa gli header `Public` e gli hook opachi esplicitamente versionati sotto `include/VeroScript*/Backend`. I layout concreti di operazioni e contesti rimangono privati. Non includere mai la directory `Private` di un altro modulo. Ricompila provider e binding rispetto al Core corrispondente prima della pubblicazione; la qualificazione segue i risultati reali sulle piattaforme.

## Build e registrazione dei moduli nativi

La build root imposta per impostazione predefinita a `OFF` i frontend Network, Http e WebSocket tramite `VEROSCRIPT_BUILD_NETWORK`, `VEROSCRIPT_BUILD_HTTP` e `VEROSCRIPT_BUILD_WEBSOCKET`. Boost è `ON` per impostazione predefinita quando viene selezionata un'opzione di rete; Curl segue la selezione di HTTP. Seleziona i provider con `VEROSCRIPT_BUILD_BOOST` e `VEROSCRIPT_BUILD_CURL`. La build standalone di `Modules/Network` ha valori predefiniti diversi: Boost, HTTP e WebSocket sono abilitati. `VEROSCRIPT_NETWORK_BUILD_BINDINGS` è `ON` per impostazione predefinita solo quando il target Core esiste già; altrimenti abilitalo esplicitamente con un Core SDK installato esattamente corrispondente. Curl gestisce `VEROSCRIPT_CURL_USE_SYSTEM_LIBRARY` (`OFF` per impostazione predefinita), richiede curl 8.13 o successivo in tale modalità e compila la propria libreria statica inclusa con PIC. La configurazione Linux inclusa richiede i file di sviluppo di OpenSSL.

Registra Network prima dei moduli di protocollo e dichiara le dipendenze visibili. Gli host statici usano `QueryModule` / `GetImplementationIdentity` di ciascun modulo; i loader dinamici usano `veroscript_extension_query`. La `ContentIdentity` statica identifica l'implementazione. Non collegare una seconda copia di Core dentro un provider. `BoostRuntime` e la foundation del frontend devono corrispondere alle immagini partecipanti; simboli privati del backend e impostazioni di build rimangono fuori dall'SDK frontend.

<a id="network-execution-assembly"></a>

Core espone il contratto di esecuzione; la VM bytecode ufficiale è un backend separato. Gli host che selezionano l'esecuzione bytecode devono fornire una factory corrispondente tramite `LoadVmBackend` / `SetVmBackendFactory`, incluso `FCompileOptions::ScriptCompileExtensions.VmBackendFactory` quando la compilazione esegue estensioni script. I test standalone dei binding richiedono `-DVEROSCRIPT_TEST_VM_LIBRARY=<absolute VM library>`; un Core SDK completo include la libreria della piattaforma sotto `bin/Vm`. `BUILD_TESTING=OFF` compila i binding senza eseguire i test; le build solo-dati non richiedono alcuna VM.

Verifica separatamente SDK frontend privi di backend, funzionalità abilitate/disabilitate, servizi mancanti/incompatibili, selezione esplicita, lease dinamici/statici, risultati trattenuti, SDK rilocati e pin di dipendenza dei pacchetti. Esegui i gate nativi di protocollo, dispositivo e piattaforma quando l'esecuzione è autorizzata; i controlli statici della documentazione non stabiliscono l'accettazione a runtime.

<a id="cross-image-results"></a>

I risultati delle operazioni vengono estratti nell'immagine produttrice da `CreateTypedResult`/`OwnResult`, che trattiene `FOwnedResult`, il relativo contesto e la proprietà del payload. `FOperation::Result<T>()` verifica corrispondenza di nome del tipo, dimensione e allineamento del produttore; non dipende dall'identità dell'indirizzo RTTI cross-image di `std::any_cast`. Ciò richiede comunque build C++ ABI/foundation corrispondenti e non costituisce un ABI C portabile. Ricompila tutti i consumer e i provider dopo modifiche agli header o allo storage dei risultati. Preserva l'estrazione dei callback tramite swap in modo che una transizione terminale rilasci ciascun callback una sola volta.

L'output atomico POSIX senza sostituzione preferisce `renameat2(RENAME_NOREPLACE)` quando disponibile e ripiega sugli hard link solo nei casi in cui syscall o filesystem non lo supportano; preserva il fallimento esplicito e la pulizia dei file temporanei.

<a id="provider-facade-ownership"></a>

Il wrapping della facciata del provider riceve il contesto opaco proprietario e preserva l'ancora del ciclo di vita dell'immagine creatrice. Il frontend HTTP fornisce la factory tipizzata per gli exchange in modo che `shared_from_this()` e la proprietà dell'upgrade HTTP condividano lo stesso blocco di controllo. Un blocco di controllo allocato dal provider che memorizzi semplicemente un membro contesto non è sufficiente per uno scaricamento sicuro. Gli oggetti restituiti e i risultati trattenuti devono usare le factory condivise e gli helper di proprietà. Il catalogo dei backend mantiene una cache debole delle factory affinché la proprietà dell'ambiente non formi un ciclo di riferimenti; non trattenere tale catalogo nelle registrazioni dei provider.

## Staging della localizzazione

L'helper sorgente `Resources/Tools/CMake/VeroScriptLocalization.cmake` seleziona i profili `network`, `http`, `websocket`, `network-all` e il profilo indipendente `json`. I profili HTTP e WebSocket includono Network; `network-all` combina Network, HTTP e WebSocket. L'SDK e il pacchetto P2P distribuiscono le proprie risorse di localizzazione. Questi sono input di build e distribuzione, non API runtime dell'SDK. Lo staging sostituisce il profilo di destinazione e rimuove le voci obsolete; seleziona l'insieme completo di radici di risorse prima dello staging anziché sovrapporre profili in sequenza. Il montaggio delle risorse lato consumer è documentato nel riferimento diagnostico per l'utente.

[P2P](../../../../../VeroScriptP2P/Resources/Docs/Developer/it-IT/index.md) · [DataChannel](../../../../../Backend/VeroScriptDataChannel/Resources/Docs/Developer/it-IT/index.md)

<!-- docs-navigation -->

---

[Utente](../../User/it-IT/index.md) · [VeroScript](../../../../../../../Resources/Docs/Developer/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
