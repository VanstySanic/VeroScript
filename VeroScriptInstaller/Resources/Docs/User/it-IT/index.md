# Installare e usare VeroScript

Scegliere il pacchetto per il proprio sistema operativo e architettura. Il Runtime esegue gli script e include CLI, LSP e DAP; i prodotti SDK consentono di integrare VeroScript in un'applicazione host. Gli installer installano i componenti selezionati. Gli archivi portatili possono essere estratti in una directory a scelta.

Gli installer Windows e gli eseguibili di manutenzione inclusi preparati per VeroScript 0.8.1 non sono firmati.

## Scegliere un prodotto

| Prodotto | Uso |
|---|---|
| Runtime | Eseguire script; CLI/LSP/DAP e libreria standard |
| Core SDK | Header, librerie e pacchetto CMake di Core C++ e Tooling |
| Interop SDK | ABI C per host nativi o in altri linguaggi |
| C++ SDK | Adattatore C++; richiede la build corrispondente di Core SDK |
| C# SDK | Adattatore .NET e runtime Interop nativo corrispondente |
| Python SDK | Adattatore CPython e strumenti Python |
| WebAssembly SDK | Runtime WebAssembly e API TypeScript per host JavaScript |

Il Runtime non installa un SDK. L'installer offre strumenti, AOT e simboli inclusi nel proprio pacchetto. Ottenere documentazione ed esempi separatamente da Resources. Le destinazioni degli SDK includono la versione per impostazione predefinita, consentendo installazioni parallele. Le versioni dei prodotti possono differire; seguire i requisiti di dipendenza e ABI di ciascun SDK.

In `Release/<business-route>/<target>/<version>/`, scegliere `installers` per gli installer desktop, `archives` per gli archivi portatili di Runtime o moduli, `sdks` per gli SDK di sviluppo, `packages` per i pacchetti dell'ecosistema e le estensioni dell'editor, e `symbols` per i simboli di debug. Le distribuzioni condivise usano `any`; l'SDK WebAssembly portatile usa `wasm32`. Ottenere i moduli opzionali separatamente; non dispongono di installer autonomi.

Per una raccolta di rilascio indicizzata, aprire `release-index.json` e seguire la voce del proprio target verso `indexes/<target>.json`. L'indice target elenca le versioni disponibili dei prodotti e i relativi manifest. Per la distribuzione condivisa Resources, seguire `any` nell'indice radice. Per l'SDK WebAssembly portatile, seguire `wasm32`. Scegliere le versioni e le build delle dipendenze dichiarate dal pacchetto che si intende utilizzare.

## Installare, aggiornare e rilocare

Su Windows, avviare l'installer `.exe`. Su Linux, estrarre il `.tar.gz` ed eseguire il relativo programma; su macOS, aprire il `.dmg` e avviare la relativa `.app`. Seguire la procedura guidata: scegliere i componenti funzionali, scegliere la destinazione, configurare le associazioni di file quando offerte, rivedere le scelte e quindi installare. Usare Avanti e Indietro per spostarsi tra le pagine; gli elenchi di componenti più estesi utilizzano pagine aggiuntive senza scorrere la finestra. Documentazione ed esempi non sono opzioni di installazione. L'installer è autonomo: la macchina di destinazione non richiede un .NET Runtime installato separatamente. L'integrazione di `PATH` del Runtime è disattivata per impostazione predefinita; aprire un nuovo terminale dopo averla abilitata.

L'installer controlla le radici selezionate e predefinite alla ricerca di record validi appartenenti allo stesso prodotto. Windows controlla inoltre le registrazioni VeroScript dell'utente corrente e i percorsi locali del Runtime. È possibile cercare manualmente un record `.veroscript-install.json`. Aggiorna un'installazione corrispondente nella destinazione selezionata, incluso un pacchetto ricompilato della stessa versione. Gli aggiornamenti preservano i file creati dagli utenti. Un conflitto tra un nuovo file del pacchetto e un file utente fallisce; spostare il file in conflitto prima di riprovare. Deselezionare un componente opzionale installato rimuove i suoi file gestiti ma preserva i file utente. Deselezionare l'opzione `PATH` rimuove solo le voci di proprietà del record di installazione.

Quando viene rilevata un'installazione esistente, il suo record fornisce valori predefiniti solo per le scelte relative a componenti, `PATH` e associazioni di file supportate non ancora modificate. Le pagine di conferma di aggiornamento e disinstallazione indicano esplicitamente la rimozione di una voce `PATH` di proprietà.

La radice di installazione è la directory padre selezionata nella procedura guidata, non una directory di componente come `SDK/Core/<version>`. I prodotti integrati usano directory di componenti con versione: una versione diversa del prodotto può essere installata accanto a una precedente anche sotto la stessa radice. Scegliere un'installazione esistente nella pagina della posizione per valutare di sostituirla o per aprire la relativa azione di disinstallazione o ripristino. Lasciare vuota quella scelta per mantenere una versione diversa accanto alla nuova. Conservare un backup dei propri file prima di cambiare la radice di installazione.

## File runtime nativi Windows

I pacchetti Windows includono le DLL runtime Visual C++ corrispondenti accanto ai programmi e alle librerie nativi. Estrarre l'intero archivio o usare l'installer, e mantenere queste DLL e il relativo `licenses/MicrosoftVisualCpp/NOTICE.txt` insieme al programma o alla libreria nativa corrispondente durante la distribuzione. Copiare solo un eseguibile nativo, la DLL Interop o l'estensione Python può lasciare indietro dipendenze richieste. Il sistema operativo deve comunque fornire la Universal CRT.

## Riparazione e disinstallazione

Ogni radice di componente installato contiene `.veroscript-install.json`, che registra tutte le posizioni dei componenti dell'installazione. È possibile utilizzare qualsiasi record valido all'interno di un componente. L'esempio seguente presuppone che la radice del Runtime sia `D:\Apps\VeroScript`; sostituire tale percorso e il percorso dell'EXE con le proprie posizioni effettive:

Scegliere una delle operazioni seguenti. Sostituire i percorsi di esempio dell'installer e del record con i propri. Ogni comando apre la rispettiva finestra e viene eseguito solo dopo conferma.

Solo riparazione:

```powershell
$installer = 'D:\Downloads\VeroScriptRuntimeInstaller-0.8.1-win-x64.exe'
$record = 'D:\Apps\VeroScript\Runtime\0.8.1\.veroscript-install.json'
& $installer --repair-record $record
```

Solo disinstallazione:

```powershell
$installer = 'D:\Downloads\VeroScriptRuntimeInstaller-0.8.1-win-x64.exe'
$record = 'D:\Apps\VeroScript\Runtime\0.8.1\.veroscript-install.json'
& $installer --uninstall-record $record
```

La riparazione deve utilizzare il pacchetto del prodotto originale: versione, piattaforma, architettura e impronta del manifest devono corrispondere al record installato. Conservare l'installer originale. La disinstallazione non rilegge il payload incorporato. Le modalità di riparazione e disinstallazione non possono essere specificate insieme.

Le nuove installazioni Windows compaiono per l'utente corrente in Impostazioni → App → App installate. Questa voce di disinstallazione funziona offline. Per un'installazione precedente priva di voce, usare la procedura guidata o il comando con record indicato sopra.

La disinstallazione rimuove solo i file gestiti, le voci `PATH` di proprietà dell'installer e i valori di associazione/icona ancora di proprietà di questa installazione; le directory contenenti file utente vengono conservate. Se un'operazione è stata interrotta, aprire la pagina della posizione dell'installer, selezionare l'installazione interessata e scegliere Ripristina installazione prima di riprovare. Non eliminare manualmente `.veroscript-transaction-*.json`, directory di staging o directory di backup per aggirare il ripristino.

<a id="older-installations"></a>

Gestire le installazioni precedenti con gli strumenti del rilascio originale. Anche la riparazione richiede il pacchetto del prodotto originale. Se la sua transazione è ancora in sospeso, scegliere una directory padre separata per la nuova installazione a meno che il nuovo installer non possa verificare che il vecchio journal protegga solo percorsi non correlati.

<a id="retained-original-files"></a>

Se l'installer conserva file originali non gestiti dopo il completamento o il ripristino di un'operazione, la procedura guidata mostra il percorso assoluto della directory di backup. Usare quel percorso per ritrovare i file originali.

## Usare il Core SDK da CMake

Aggiungere la radice dell'SDK estratto a `CMAKE_PREFIX_PATH`:

```cmake
find_package(VeroScript 0.8.1 CONFIG REQUIRED)
target_link_libraries(my_host PRIVATE VeroScript::VeroScript)
```

Il target importato del Core SDK fornisce le directory di inclusione, il requisito C++17 e le dipendenze di collegamento di sistema. Usare il target importato durante la configurazione del proprio host.

Il Core SDK fornisce `VeroScript::VeroScript` e `VeroScript::VeroScriptTooling`. I suoi target importati propagano i requisiti di compilazione degli header pubblici. Il backend JIT è un modulo separato; Core non esporta `VeroScript::asmjit`. Le librerie C++/AOT appartengono al prodotto C++ separato. Per un Core SDK distribuito tramite installer, aggiungere `<install-root>/SDK/Core/<version>` a `CMAKE_PREFIX_PATH`; `<install-root>` è la destinazione selezionata nella procedura guidata. Ottenere gli esempi separatamente; non sono inclusi nell'SDK portatile né nell'installer corrente.

<a id="linux-package-manager-prerequisites"></a>

Quando si utilizza il pacchetto CMake `VeroScriptPackageManager` installato dalla distribuzione Core SDK Linux, fornire gli header di sviluppo e le librerie di collegamento di OpenSSL 3 per l'architettura target. Ciò include l'esempio ufficiale `EmbedMinimal` quando abilita il target PackageManager. Su AlmaLinux o RHEL, installare `openssl-devel`. Per un'installazione OpenSSL in una posizione non standard, impostare `OPENSSL_ROOT_DIR` sul relativo prefisso di installazione.

## Usare il C++ SDK da CMake

Il C++ SDK è un prodotto separato, ma la sua libreria statica e il Core SDK condividono un'unica ABI C++ pubblica. Aggiungere sia la radice corrispondente del Core SDK sia la directory `Runtime` del prodotto C++ a `CMAKE_PREFIX_PATH`:

```cmake
find_package(VeroScriptCpp 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(my_host PRIVATE VeroScript::VeroScriptCpp)
```

`VeroScriptCppConfig.cmake` richiede la versione esatta del Core SDK registrata al momento della compilazione del pacchetto C++ e verifica l'identificatore di build SHA-256 della libreria Core. Tale versione di Core può differire dalla versione del prodotto C++. Usare la dipendenza Core registrata nel manifest di rilascio C++; la sola corrispondenza dei numeri di versione non può stabilire la compatibilità di build. Aggiungere `<cpp-package>/Runtime` per un pacchetto portatile, oppure `<install-root>/SDK/Cpp/<version>/Runtime` per il layout predefinito dell'installer. Richiedere `COMPONENTS Tools Aot` quando tali componenti opzionali sono installati.

Usare un solo set corrispondente di Core SDK e C++ SDK per directory di build CMake. Quando si passa a una diversa build dell'SDK, configurare una nuova directory di build con i nuovi prefissi dell'SDK.

Gli strumenti del Core SDK individuano le directory impacchettate `assets/stdlib` e `assets/localization` relativamente a `bin`. Per eseguire un esempio da una distribuzione Resources ottenuta separatamente, sostituire il percorso assoluto seguente con la posizione effettiva:

```powershell
.\bin\veroscript.exe --bc-cache=off 'D:\Packages\Resources\Scripts\examples\standard_library_algorithms.vs'
```

Quando il pacchetto desktop C++ include la libreria condivisa opzionale, la directory Runtime C++ funge anche da prefisso per l'[host C++ condiviso](../../../../../Extensions/Language/Cpp/Resources/Docs/User/it-IT/embedding.md#shared-cpp-host). Verificare nel pacchetto l'esportazione CMake per l'host condiviso prima di selezionare quel percorso di integrazione.

## Documentazione ed esempi offline

Ottenere separatamente la distribuzione Resources corrispondente. Aprire `Resources/Docs/README.md`, scegliere una lingua e seguire i collegamenti relativi al riferimento, ai tutorial e alle note di rilascio. Uno ZIP autonomo della documentazione usa `docs/README.md` all'interno del pacchetto estratto. Resources fornisce inoltre esempi di script in `Resources/Scripts/examples`. Gli archivi SDK e gli installer correnti non includono componenti di documentazione/esempi. I riferimenti online ai sorgenti richiedono accesso alla rete; gli esempi possono richiedere l'SDK corrispondente e le relative dipendenze.

## Lingua dell'installer

L'installer mette a disposizione inglese, tedesco, spagnolo, francese, italiano, giapponese, coreano, portoghese, russo, cinese semplificato e cinese tradizionale. Scegliere una lingua nella finestra oppure passare `--language` all'avvio. Inizialmente segue la lingua dell'interfaccia di sistema e usa l'inglese quando nessuna lingua supportata corrisponde. Questo controlla la UI dell'installer; usare separatamente `--lang` della CLI o le API linguistiche dell'SDK per la diagnostica degli script. In questo esempio Windows, sostituire il percorso e la versione dell'installer con il file scaricato:

```powershell
& 'D:\Downloads\VeroScriptRuntimeInstaller-0.8.1-win-x64.exe' --language en-US
```

## Installazione su Linux/macOS

Su Linux, estrarre l'installer `.tar.gz` corrispondente `linux-x64` o `linux-arm64` ed eseguire il relativo programma. Su macOS, aprire il `.dmg` corrispondente `macos-x64` o `macos-arm64` e avviare l'`.app` dell'installer contenuta al suo interno. È richiesto un ambiente desktop grafico. Riparazione e disinstallazione accettano le stesse opzioni di record di Windows. Gli esempi seguenti usano Linux; su macOS, impostare `installer` sul percorso originale `<installer>.app/Contents/MacOS/VeroScriptInstaller` e omettere `chmod` per un'app su un'immagine disco in sola lettura. Sostituire tutti i percorsi di esempio con i propri. Preservare i permessi di esecuzione quando si estraggono archivi portatili Runtime/SDK. Estrarre entrambi i file insieme se l'archivio include `VeroScriptInstaller.Payload.zip`.

Scegliere una delle operazioni seguenti. Sostituire i percorsi di esempio dell'installer e del record con i propri. Ogni comando apre la rispettiva finestra e viene eseguito solo dopo conferma.

Solo riparazione:

```bash
installer="$HOME/Downloads/VeroScriptRuntimeInstaller-0.8.1-linux-x64"
record="$HOME/Apps/VeroScript/Runtime/0.8.1/.veroscript-install.json"
chmod +x "$installer"
"$installer" --repair-record "$record"
```

Solo disinstallazione:

```bash
installer="$HOME/Downloads/VeroScriptRuntimeInstaller-0.8.1-linux-x64"
record="$HOME/Apps/VeroScript/Runtime/0.8.1/.veroscript-install.json"
chmod +x "$installer"
"$installer" --uninstall-record "$record"
```

## Avvisi di licenza

La [licenza MIT](../../../../../LICENSE) completa del progetto è inclusa in questa documentazione. Gli avvisi sulle dipendenze dell'installer sono disponibili tramite l'installer scaricato. Eseguire ciascuna opzione di avviso singolarmente; stampa l'avviso originale ed esce senza aprire la finestra di installazione. Sostituire il percorso di esempio con il file scaricato. Il testo dell'avviso mantiene la lingua originale; `--language` seleziona separatamente la UI di installazione.

L'esempio imposta temporaneamente UTF-8 affinché i caratteri dell'avviso vengano visualizzati correttamente in Windows PowerShell 5.1, quindi ripristina la codifica originale del terminale.

```powershell
$installer = 'D:\Downloads\VeroScriptRuntimeInstaller-0.8.1-win-x64.exe'
$noticeEncoding = [Console]::OutputEncoding
try {
	[Console]::OutputEncoding = [Text.UTF8Encoding]::new($false)
	& $installer --license | Out-Host
	& $installer --third-party-licenses | Out-Host
}
finally
{
	[Console]::OutputEncoding = $noticeEncoding
}
```

<a id="file-associations"></a>

## Associazioni di file su Windows

Quando un installer Windows include il Runtime e le icone corrispondenti, la selezione del Runtime abilita le scelte opzionali per le associazioni di file. Una nuova installazione le lascia disattivate. Registrare `.vs` e/o `.vsapp` per l'esecuzione con quel Runtime, oppure richiedere solo l'icona `.vspkg`. L'apertura di un file `.vs` o `.vsapp` associato lo esegue; l'opzione `.vspkg` non esegue né installa alcun pacchetto.

La registrazione aggiunge un gestore per utente e le icone. Scegliere personalmente l'applicazione predefinita nelle Impostazioni di Windows; la registrazione di un gestore non assegna l'applicazione predefinita di sistema. L'azione opzionale delle impostazioni richiede quella pagina dopo un'installazione riuscita, e la pagina dei risultati segnala se non è stato possibile aprirla o se la registrazione è incompleta. Windows può visualizzare l'icona dell'applicazione predefinita selezionata.

Gli aggiornamenti riutilizzano le scelte di associazione registrate a meno che non vengano modificate. Deselezionare un'opzione, riparare, eseguire il rollback e disinstallare preservano le registrazioni non correlate e le modifiche successive dell'utente; solo i valori invariati di proprietà di questa installazione possono essere rimossi o ripristinati. Altre piattaforme e pacchetti privi dei file Runtime richiesti non offrono queste scelte.

L'icona `.vspkg` viene aggiunta solo quando non è già registrata alcuna icona. Deselezionare l'opzione per le app predefinite annulla solo la richiesta di apertura delle Impostazioni di questa operazione; non ripristina una scelta già confermata in Windows. La disinstallazione non modifica i record protetti delle app predefinite né garantisce il ripristino di un'impostazione predefinita precedente. I vecchi record privi di proprietà sulle associazioni non eseguono alcuna pulizia delle associazioni.

<!-- docs-navigation -->

---

[Documentazione utente](index.md) · [VeroScript](../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
