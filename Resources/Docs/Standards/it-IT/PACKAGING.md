# Standard di packaging e rilascio

Ambito: [Sviluppo e contribuzione al progetto VeroScript](README.md). Questo standard definisce le raccolte di rilascio ufficiali, le build candidate e l'accettazione della pubblicazione; non modifica la licenza né il packaging di progetti esterni.

## Stato dello standard e dell'implementazione

Directory, categorie e nuovi formati sono implementati dal registro unificato dei prodotti e dagli script di rilascio; la sola pianificazione e le regressioni statiche non sostituiscono una build reale riuscita e la verifica dell'integrità dei payload; l'esecuzione sul target e l'accettazione del ciclo di vita dell'installazione registrano separatamente i risultati reali, inclusi fallimenti e verifiche non eseguite. È accettato solo il nuovo contratto, senza compatibilità, conversione, doppia scrittura o migrazione per i vecchi formati; ripulire i vecchi artefatti e ricostruire interamente dai sorgenti.

L'implementazione deve mantenere sincronizzati registro prodotti, risoluzione delle versioni, pianificazione statica, produttori, payload di installazione, manifest, validazione, transazioni di pubblicazione, pulizia e CI. I formati usano un `schemaVersion` esplicito e i nuovi lettori accettano solo il nuovo contratto; i vecchi formati vengono rifiutati in sicurezza senza rami di compatibilità. La versione di prodotto e la versione di formato sono indipendenti; la versione di prodotto fa riferimento al registro di rilascio. Per i dettagli implementativi vedere il [layout di rilascio](../../../../VeroScriptInstaller/Resources/Docs/Developer/it-IT/release-layout.md). Il vecchio `migrate-layout` non fa parte del nuovo flusso.

## Directory e responsabilità

La radice ufficiale è `Release/` sotto la radice dei sorgenti, senza dipendere dal nome della directory esterna `Script` o `VeroScript`. Spostando o rinominando la directory di checkout basta preservare i percorsi relativi interni; le cache di compilazione vanno ricostruite in base alle loro dipendenze di percorso. Candidati, cache di build e log di accettazione risiedono in una directory temporanea dedicata fuori da `Release/`.

```text
Release/
  release-index.json
  indexes/<target>.json
  Runtime/<target>/<version>/
  CoreSDK/<target>/<version>/
  Interop/<target>/<version>/
  Resources/any/<version>/Resources/
  Modules/
    Execution/{Jit,Vm}/<target>/<version>/
    Network/{Json,Network,Http,WebSocket,P2P}/<target>/<version>/
    Network/Backend/{Boost,Curl,DataChannel}/<target>/<version>/
    Multimedia/{Platform,Graphics,Audio,Image,Font,Gui,Media,CEF,WebView,GuiMedia,GuiCEF,GuiWebView}/<target>/<version>/
    Multimedia/Backend/{Sdl3,Stb,FontBackend,RmlUi,MediaGStreamer,WebViewBackend}/<target>/<version>/
  Extensions/
    Language/{Cpp,CSharp,Python,JavaScript,TypeScript,Lua,Rust,VisualBasic,Java}/<target>/<version>/
    Editor/VSCode/{VSCode,GuiVSCode}/<target>/<version>/
    Editor/JetBrains/{JetBrains,GuiJetBrains}/<target>/<version>/
    Platform/Mobile/{Android,iOS}/<target>/<version>/
    Platform/WebAssembly/<target>/<version>/
```

`<business-route>` comprende il percorso di categoria aziendale registrato e il nome del componente; `<target>` indica l'ambito di distribuzione, che può essere un target nativo/mobile, `any` o `wasm32`, non l'host di build. `{A,B}` indica la creazione di directory distinte.

Ogni directory di versione di prodotto crea solo le categorie effettivamente necessarie; manifest e checksum si trovano nella radice della directory di versione:

| Percorso | Scopo |
| --- | --- |
| `archives/` | Archivi di distribuzione runtime pronti per l'estrazione diretta |
| `sdks/` | Archivi SDK contenenti interfacce di sviluppo, export di build e dipendenze necessarie |
| `packages/` | Pacchetti di ecosistema come `.vspkg`, `.vsix`, ZIP di plugin, `.nupkg`, wheel, sdist, AAR |
| `installers/` | Programmi di installazione supportati e il relativo contenitore di download selezionato |
| `symbols/` | Pacchetti di simboli del componente corrispondente, inclusi `.snupkg` |
| `Resources/` | Albero non compresso di Assets, Docs, Scripts, Examples usato solo dal componente Resources |
| `release-manifest.json`, `checksums.txt` | Manifest e digest per quel componente, ambito e versione |

La categoria è determinata dallo scopo e dal ruolo nel manifest, mai dedotta dalla sola estensione. I pacchetti di ecosistema non vengono più avvolti meccanicamente in un ulteriore ZIP con lo stesso contenuto; gli SDK che richiedono header aggiuntivi o risorse di build possono mantenere un archivio completo. I contenitori di download Unix preservano i permessi di esecuzione e i collegamenti alle librerie necessari; per impostazione predefinita si pubblica una sola forma di download per l'installer, pubblicando file nudo e archivio compresso insieme solo in presenza di un'esigenza di consumo indipendente. I percorsi interni di installazione dell'installer non cambiano automaticamente al variare della categoria nella directory di rilascio.

Runtime, CoreSDK, Interop e Resources risiedono direttamente nella radice della raccolta; Cpp, CSharp, Python, JavaScript, TypeScript, Lua, Rust, VisualBasic, Java, WebAssembly, i quattro prodotti editor e Android/iOS risiedono sotto Extensions; backend di esecuzione, moduli di rete e multimediali risiedono sotto Modules. Il client del gestore pacchetti è distribuito con Runtime/CoreSDK senza introdurre un componente separato. La registrazione deve coprire nuovi prodotti, dipendenze, ruoli, capacità di target e motivazioni di esclusione; la completezza è valutata in base al target e al profilo di rilascio selezionati, senza pretendere che ogni piattaforma includa tutti i componenti.

I nomi delle directory sono fissi: `archives`, `sdks`, `packages`, `installers`, `symbols`, `indexes` sempre al plurale. Modules, Extensions e le categorie Execution, Network, Multimedia, Language, Editor, Platform, Backend mantengono l'ortografia dei sorgenti; gli ID prodotto e i nomi pacchetto restano stabili.

## Ambito di destinazione e artefatti condivisi

Gli artefatti nativi si distinguono per sistema operativo e architettura, ad esempio `win-x64`, `win-x86`, `win-arm64`, `linux-x64`, `linux-arm64`, `macos-x64`, `macos-arm64`. Altre architetture registrate devono comunque dichiarare i profili di rilascio effettivamente supportati e non permettono di presumere la disponibilità dell'intera suite. `android` è una distribuzione multi-ABI; `ios` include dispositivo fisico e simulatore, e iPadOS usa lo stesso SDK; l'SDK WebAssembly usa `wasm32`, mentre il suo installer host resta nel target host.

`any` indica una posizione di distribuzione condivisa non suddivisa per singolo target nativo. Può ospitare file puramente indipendenti dalla piattaforma oppure lo stesso pacchetto di ecosistema che copre più target, ma deve dichiarare con precisione `supportedTargets`, ABI, TFM, dipendenze runtime e limiti. `any` non significa supporto universale; l'AAR multi-ABI Android e l'XCFramework iOS restano nelle rispettive piattaforme.

Ogni distribuzione condivisa è memorizzata una sola volta per componente e versione, e riutilizzata dai target tramite riferimenti nel manifest. I quattro plugin editor esistenti, Resources indipendente dalla piattaforma, lo sdist Python ripulito, le distribuzioni desktop di ecosistema linguistico (`JavaScript`, `TypeScript`, `Lua`, `Rust`, `VisualBasic`, `Java`) e il medesimo NuGet C# che copre Android/iOS usano la posizione condivisa `any`; le distribuzioni linguistiche mobile diverse da `Rust` usano il rispettivo ambito mobile (`android` o `ios`). L'SDK JS/WASM di WebAssembly viene generato una volta e riutilizzato; non contrassegnare mai gli installer nativi come pacchetti generici. I componenti ibridi possono avere sia `any` sia directory native; ad esempio Python pubblica lo sdist in `any` e i wheel per piattaforma e ABI effettivi.

Unire artefatti duplicati solo quando componente, versione, scopo, ambito di supporto, dipendenze, contratto ABI e digest finale del file coincidono esattamente. Nome o estensione uguali non giustificano la deduplicazione. I file condivisi producono prima byte canonici univoci secondo un contratto di generazione esplicito, poi generano manifest, firme e digest; i file di testo proprietari usano UTF-8/LF preservando i BOM necessari e le eccezioni batch. Binari, file firmati, testi originali di terze parti e fixture sensibili ai byte non vanno riscritti meccanicamente. La distribuzione ufficiale non si affida a collegamenti simbolici o hard link tra directory per riferirsi ai pacchetti condivisi.

Installer autonomi, wheel e SDK offline continuano a includere le dipendenze runtime dichiarate necessarie. L'utilizzabilità autonoma dell'archivio prevale sulla deduplicazione su disco; non spostare librerie necessarie in directory Release adiacenti assumendo che chi scarica disponga di quella directory.

Gli ambiti di supporto sono registrati separatamente: `supportedTargets` descrive i target reali del payload, `consumerTargets` descrive i target di rilascio autorizzati a referenziarlo; ad esempio l'SDK wasm32 può essere referenziato dagli indici di rilascio degli host nativi. La combinazione di componenti nativi e distribuzioni condivise preserva le versioni reali dell'ecosistema senza mescolare versioni incompatibili.

## Versioni indipendenti e dipendenze

Ogni componente e target può avere versioni indipendenti; `ReleaseVersions.json` fornisce la configurazione predefinita, non una versione unica dell'intera raccolta. Anche le distribuzioni condivise hanno una propria versione esplicita; gli aggiornamenti di piattaforma non devono sovrascrivere silenziosamente contenuti condivisi ancora referenziati da altri target. Gli indici fissano la versione effettivamente selezionata e il digest del manifest, senza risolvere implicitamente «latest». NuGet, wheel, sdist, plugin e binari conservano la versione reale; è vietato rinominare semplicemente file o falsificare etichette di piattaforma.

Versione nativa, versione del componente, ABI pubblica, identità di build e versione del formato pacchetto vengono registrate separatamente. Cpp/Core, add-on GUI/plugin base e dipendenze dei moduli vengono verificati su versione reale, ABI, identità di build o digest delle librerie. Un'identità di pacchetto già pubblicata esternamente non deve essere sostituita silenziosamente con contenuto diverso; la ricostruzione di candidati locali non pubblicati richiede aggiornamento dei digest e riesecuzione dell'accettazione interessata, mentre la politica di versionamento di prodotto resta da definire esplicitamente.

Quando nuove serie di formati dati VeroScript adottano `major.minor.patch`, il numero di patch parte da `1`. Le ABI e i protocolli di servizio esistenti continuano a seguire le rispettive regole di versionamento.

Una stessa identità di pacchetto di ecosistema deve corrispondere a un contenuto univoco: non collocare NuGet o sdist diversi con lo stesso ID/versione in più directory di piattaforma affidandosi al nome directory per distinguerli. Le differenze multi-target vanno espresse tramite TFM, RID, ABI o tag di piattaforma propri dell'ecosistema; se non unificabili, definire identità di distribuzione distinte senza rompere i contratti esistenti di ID e versione.

Prima di sigillare un manifest condiviso `any` o `wasm32`, raccogliere tutti gli artefatti condivisi. Qualsiasi modifica di contenuto a una combinazione gestita di componente, ambito e versione richiede una nuova versione del componente, inclusa l'aggiunta/rimozione di simboli facoltativi o la modifica dell'ambito supportato dichiarato.

Per artefatti locali non ancora distribuiti, dopo la pulizia esplicita dei vecchi output locali è possibile ricostruire da zero con la versione registrata. Le voci locali non distribuite di `Resources/any` possono essere sostituite sul posto anche tramite `--rebuild-local-resources`, usando un candidato completo dedicato a Resources e aggiornando nella stessa transazione tutti gli indici che lo referenziano, per poi verificare i nuovi digest e rivalidare l'accettazione interessata. I pacchetti già distribuiti agli utenti mantengono il contenuto originale per quella versione.

I manifest `any`/`wasm32` non registrano la versione nativa dell'host di pubblicazione. Il contesto di versione nativa di C# è registrato nella voce del componente dentro ciascun indice di target, mentre l'identità del pacchetto condiviso dipende solo dal proprio contenuto e contratto.

## Indici, manifest e riferimenti

`release-index.json` usa la versione di formato **1** con identificatore prodotto `VeroScript Release Set`; `indexes/<target>.json` usa la versione **5** e il `release-manifest.json` di componente usa la versione **3**. Il manifest temporaneo candidato usa la versione **2** e identificatore `VeroScript Release Candidate`. `checksums.txt` è generato per componente, ambito e versione. `manifests[]` nell'indice registra per ogni voce ambito, versione reale, percorso relativo e SHA-256; categorie e ruoli degli artefatti provengono dal registro unificato dei prodotti.

Il file radice `release-index.json` è il punto di ingresso della raccolta: registra versione di layout/formato, identificatore di generazione e percorso relativo + SHA-256 di ogni `indexes/<target>.json`, senza affermare che tutti i componenti condividano una sola versione di prodotto. Gli indici di target registrano indipendentemente la selezione corrente del target; gli indici condivisi gestiscono le distribuzioni condivise.

Lo stesso componente in un indice di target può referenziare più manifest di componente, ad esempio il manifest dei wheel del target e il manifest sdist `any` di Python. Ogni riferimento deve includere `target`, `version`, percorso relativo del manifest e SHA-256 espliciti, eliminando il vecchio assunto «un componente equivale a un solo manifest dello stesso target». Componenti e target diversi possono scegliere versioni indipendenti; componenti condivisi e nativi combinati per lo stesso prodotto nello stesso indice devono mantenere coerente la versione di ecosistema/prodotto e superare insieme i controlli di compatibilità e integrità.

Il manifest di componente registra componente, ambito di distribuzione, versione reale, identità di build/sorgenti, `supportedTargets`, dipendenze, ruoli e inventario completo dei file. Ogni file include almeno percorso relativo categorizzato, dimensione e SHA-256; gli artefatti nativi registrano OS, architettura, ABI, OS/API minimo, toolchain e slice incluse; i pacchetti di ecosistema aggiungono criteri di selezione come ABI Python o TFM. `checksums.txt` è generato dallo stesso inventario. Selezione target, percorsi file, metadati di ecosistema e identità binaria devono coincidere.

Tutti i percorsi si risolvono rispetto alla radice prevista: i file nel manifest rispetto alla radice della versione del componente, i percorsi dei manifest nell'indice rispetto alla radice `Release`. Rifiutare attraversamento di percorsi, percorsi assoluti, fuga via link, alias di maiuscole/minuscole o nomi riservati, voci duplicate, file sconosciuti e cicli di riferimento. I riferimenti cross-ambito possono puntare solo a manifest gestiti che supportino quel target; la validazione completa copre l'intera chiusura di dipendenze e riferimenti senza inferire contenuti dai nomi di directory.

L'inventario copre gli artefatti reali e le risorse non compresse, escludendo il manifest stesso e `checksums.txt` per evitare autoreferenzialità dei digest; l'indice superiore fissa il digest del manifest e la radice fissa il digest dell'indice. File non compressi e archivi devono inoltre registrare o verificare tipo di file, permessi di esecuzione e collegamenti relativi sicuri alle librerie per non perdere l'eseguibilità confrontando solo il contenuto dei file. La verifica dei digest non sostituisce l'identità del publisher né la politica di firma reale.

Gli indici distinguono tra componenti selezionati pubblicati e rilascio completo dell'intera piattaforma, registrando l'insieme richiesto dal profilo, le voci mancanti, `partial` e gli elementi non accettati; il successo di un singolo componente non certifica l'intera piattaforma. I target privi di artefatti ufficiali non devono fabbricare un indice di successo; le lacune restano nei report dei candidati.

## Payload funzionali e pacchetti sorgente

Runtime, SDK, Extensions, Modules e installer includono per impostazione predefinita solo funzionalità, risorse runtime, metadati e avvisi legali, senza README, manuali, tutorial, esempi, test, benchmark o cronologie. Resources centralizza la documentazione utente integrata e le relative risorse; Standards è destinato solo a sviluppo e contribuzione, fornito tramite la documentazione `All` e assente da `User` e dai pacchetti funzionali. Si conservano licenze, NOTICE, localizzazioni necessarie, icone, grammatiche, snippet e dati runtime. Gli strumenti di generazione icone in fase di sviluppo come Node.js/Sharp non diventano dipendenze runtime di Runtime/SDK.

`extension/readme.md` nella radice del VSIX di VS Code fa parte dei metadati della pagina dettagli dell'estensione. Questo file di presentazione specifico può accompagnare il pacchetto, deve coincidere con il testo autorevole del README del modulo e collegare risorse interne al pacchetto o guide online. Altri README, manuali e directory Developer/Tutorials continuano a non entrare nei pacchetti funzionali.

Tutti i Modules, inclusi Jit e moduli futuri, non generano installer di prodotto separati; i simboli di debug risiedono nella distribuzione simboli separata del proprio componente. L'installer non offre opzioni per installare documentazione o esempi; procedura guidata a pagine fisse e regole di proprietà continuano a valere; annullamento e disinstallazione di associazioni di file, icone e PATH facoltativi ripuliscono solo le impostazioni appartenenti a quell'installazione.

Lo sdist è l'eccezione esplicita di distribuzione sorgente compilabile: deve contenere il minimo indispensabile di sorgenti, header, script di build, metadati e avvisi legali per compilare da una directory estratta autonomamente, senza guide o esempi estranei alla build. Il packaging deve escludere e verificare l'assenza di `.cxx`, `.gradle`, `.externalNativeBuild`, cache CMake, file oggetto, artefatti compilati e percorsi locali, senza affidarsi solo a `.gitignore` o a un workspace host casualmente pulito. Verificare sempre i membri effettivi dell'archivio e, se necessario, ricompilare un consumer dal pacchetto sorgente isolato.

Installazione di moduli, abilitazione di pacchetti e selezione di backend di esecuzione/provider di servizio sono operazioni distinte. La configurazione host segue la regola unificata omesso/`auto`/`none`/selezione esplicita; `auto` può scegliere automaticamente tra candidati compatibili installati e abilitati. Pubblicazione e installazione preservano la configurazione backend e le disabilitazioni dell'host, senza aggiungere silenziosamente Jit o provider facoltativi al payload base di Runtime/CoreSDK.

Le icone provengono dalla directory ufficiale Assets e dal manifest automatico delle risorse; i nuovi file entrano nel controllo di versione e negli input CI senza fissare conteggi storici. Risorse binarie o sorgenti SVG/PNG/ICO/ICNS si verificano elemento per elemento sui sorgenti; le icone referenziate dall'installazione devono trovarsi in percorsi stabili del payload. Dopo la modifica di icone incorporate occorre ricompilare i binari o l'installer che le referenziano, senza sostituire un ICO esterno al posto della ricompilazione dell'EXE; associazioni, aggiornamento e disinstallazione seguono il contratto di proprietà dell'installer.

La validazione dei sorgenti verifica inoltre fotogramma per fotogramma le icone incorporate negli EXE Windows di CLI, Runtime, launcher, LSP, DAP e installer, e anche le build riutilizzate devono superare questo controllo. I PNG di prodotto dichiarati da VS Code vengono verificati direttamente rispetto alle risorse ufficiali.

## Android, iOS e SDK dei moduli

L'SDK principale Android integra Core/Interop, adattamento comune Mobile, JNI, AAR, libreria standard, risorse necessarie e licenze; l'SDK principale iOS integra l'adattamento statico corrispondente e l'XCFramework. Lo strato comune Mobile non è un prodotto separato che l'utente debba installare a parte, né l'SDK principale include automaticamente tutti i moduli facoltativi.

`Modules/<category-route>/<business>/<android|ios>/<version>/sdks/` è la distribuzione di sviluppo CMake nativa facoltativa del modulo, non un secondo SDK principale Android/iOS né l'equivalente di un `.vspkg` desktop. Conserva header necessari, export CMake e chiusura delle dipendenze dichiarate, distinguendo dipendenze incorporate ed esterne per evitare conflitti o collegamenti duplicati nella stessa app. L'esistenza dell'AAR principale non giustifica la rimozione di API C++ o del supporto di sviluppo modulo che devono essere offerti indipendentemente.

Un rilascio mobile completo copre i contratti di adattamento piattaforma, CoreSDK, Cpp, Interop, Vm, CSharp, Python e dei moduli facoltativi o distribuzioni linguistiche mobile selezionati (`JavaScript`, `TypeScript`, `Lua`, `Rust`, `VisualBasic`, dove i pacchetti mobili non Rust usano il rispettivo ambito `android`/`ios`). Le applicazioni ordinarie consumano l'SDK principale e i soli moduli necessari senza scaricare tutte le distribuzioni di sviluppo. Android include attualmente `arm64-v8a`/`x86_64`; iOS include `device-arm64`, `simulator-arm64`, `simulator-x86_64`. Verificare binari reali e collegamento consumer per singola slice: stessa CPU non significa stesso OS né stessa ABI dispositivo/simulatore. iOS esclude il JIT nativo non disponibile senza simularne il supporto tramite rinomina.

I pacchetti multi-target C# selezionano effettivamente per TFM, librerie native e risorse; Python seleziona secondo la matrice CPython corrente e le slice mobile dichiarate. Usare versioni corrispondenti di .NET, Xcode, NDK e dipendenze target; registrare separatamente la versione SDK di compilazione e la versione minima di sistema eseguibile.

## Cross-build e accettazione

La pipeline distingue pre-verifica sorgenti/configurazione, build reale, assemblaggio candidato, validazione statica, accettazione di esecuzione sul target, pubblicazione e riesame finale. I target che supportano la cross-compilazione devono produrre artefatti target reali; l'assenza di un ambiente di esecuzione locale non impedisce la compilazione. I pacchetti compilati con successo che superano la verifica di integrità possono entrare in Release anche se non ancora accettati o con accettazione di esecuzione fallita, purché mantengano uno stato di accettazione esplicito senza equiparare la riuscita della build all'accettazione.

Identità dell'host di build e del target vanno registrate separatamente. Le cross-build usano compilatore target, sysroot, header e dipendenze complete; i generatori da eseguire durante la build usano la versione dell'host di build. Programmi nativi, C# AOT, wheel Python, installer e librerie di terze parti confermano ciascuno il proprio supporto senza limitarsi a cambiare RuntimeIdentifier, nome file o etichetta. ARM64 su Windows/macOS/Linux non condivide i risultati di accettazione con ARM64 mobile.

Le registrazioni di accettazione distinguono `passed`, `failed`, `not-run` e `not-applicable`, indicando motivo, ambiente di esecuzione, toolchain, configurazione e riepilogo delle evidenze. Cross-compilazione/link, simulatore, dispositivo fisico, desktop grafico, ciclo di vita dell'installazione, firma/notarizzazione, C# AOT/trimming e app Python vengono tracciati separatamente. Build reale e verifiche su corpo del pacchetto, architettura, provenienza, dipendenze, manifest e SHA-256 sono prerequisiti alla distribuzione; le lacune di esecuzione o dispositivo non bloccano più la distribuzione congiunta degli artefatti compilati. Controlli non eseguiti, falliti, non firmati o privi di toolchain non vanno mai registrati come superati. `qualification` nei componenti dell'indice registra le verifiche in versione 1 legandole a percorsi e digest di `manifests[]`; qualsiasi modifica al payload invalida i record precedenti. `complete` nell'indice target indica solo la completezza dell'inventario artefatti richiesto, `qualificationStatus` riepiloga lo stato di accettazione e `qualified` è `true` solo se l'inventario è completo e tutti i controlli obbligatori sono `passed`. L'assenza di record è `not-recorded` e non permette di presumere il successo.

L'installer macOS usa un `.dmg` contenente una `.app` standard con ICNS ufficiale, Info.plist e payload eseguibile; Linux usa `.tar.gz` preservando i permessi di esecuzione; Windows usa `.exe`. Il formato degli archivi compressi SDK è indipendente dalla forma dell'installer. Completare la firma del codice prima di impacchettare e verificare l'immagine disco; la firma ad-hoc non equivale a Developer ID né alla notarizzazione. L'audit dei DMG su host non macOS richiede lo strumento di build 7-Zip (`VEROSCRIPT_7ZIP` o PATH) senza aggiungere dipendenze runtime ai prodotti.

Il punto di ingresso per il packaging cross-desktop è `Resources/Tools/Packaging/package-veroscript-desktop-cross.py`. La stringa ABI viene valutata dal compilatore target sulle espressioni degli header ufficiali, senza copiare l'ABI dell'host. Quando il target non è eseguibile, il catalogo dichiarativo neutro può essere riutilizzato solo se i sorgenti dichiarativi coincidono file per file e almeno due piattaforme native esportano un catalogo identico; i target a 32 bit devono esportare il proprio catalogo. Strumenti target eseguibili o emulatori possono essere collegati tramite `--target-tool`, fermo restando che l'interrogazione del catalogo non sostituisce l'accettazione runtime completa. Lo strumento installer host può eseguire build cross-target, verifica digest e impacchettamento, mentre l'installazione effettiva continua a richiedere corrispondenza di piattaforma e architettura.

Firma, notarizzazione e qualsiasi post-elaborazione che modifichi i byte dei file devono completarsi prima di registrare i digest finali di distribuzione e associare le evidenze di accettazione; l'inventario interno del payload resta verificato in modo indipendente. Non riutilizzare digest pre-firma per certificare file firmati. Dopo la pubblicazione ricontrollare directory finali, archivi, percorsi referenziati e payload incorporati: ogni variazione di byte invalida l'evidenza corrispondente.

## Pubblicazione, annullamento e pulizia

Tutte le operazioni di pubblicazione e pulizia condividono il lock di raccolta. Prima si validano candidati, ambiti supportati, chiusura dei riferimenti e provenienza; poi si preparano file, manifest e indici nell'area di staging gestita e si esegue il commit tramite transazione recuperabile per contenuto del componente, indice di target e radice, con la radice per ultima. In caso di errore si ripristinano contenuti e riferimenti modificati. I lettori usano il lock di raccolta o controlli di generazione/digest ritentando in caso di incoerenza durante gli aggiornamenti, senza dichiarare uno scambio atomico istantaneo dell'intera raccolta.

L'annullamento deve arrestare i sottoprocessi di build e i servizi di trasferimento dell'operazione corrente, non pubblicare candidati incompleti e non sovrascrivere artefatti ufficiali esistenti, conservando la diagnostica necessaria e ripristinando le impostazioni temporanee d'ambiente. Prima di riavviare, verificare sorgenti, configurazione, toolchain e digest del candidato senza riutilizzare accettazioni scadute.

La pulizia si basa sulla chiusura dei riferimenti di tutti gli indici di target e delle dipendenze dei manifest. Per impostazione predefinita non si conservano vecchie versioni non referenziate, ma le versioni ancora referenziate da altre piattaforme, Cpp o add-on GUI devono essere preservate. Un pacchetto condiviso può essere ripulito solo dopo la scomparsa dell'ultimo riferimento; fermarsi davanti a file sconosciuti, non gestiti o errori di validazione dei percorsi senza dedurre la proprietà da età o nome file. Pulire solo directory temporanee dedicate e verificate, mai sorgenti, file utente o directory di dipendenze esterne.

Nel ripulire il vecchio formato, verificare prima proprietà, perimetro di protezione dei sorgenti, processi in uso e toolchain riutilizzabili, quindi rimuovere i vecchi artefatti Release e candidati/cache non più utili. Conservare la diagnostica necessaria, senza mantenere copie di ripristino dei vecchi pacchetti né continuare a risolvere dipendenze dei vecchi indici. Ricostruire, accettare e pubblicare integralmente da un'area di staging pulita secondo le nuove regole, con versioni di prodotto dal registro di rilascio. All'interno della raccolta nel nuovo formato, le versioni valide ancora referenziate da target o dipendenze correnti restano protette dalla chiusura dei riferimenti; ciò non costituisce compatibilità col vecchio standard.

## Gate di implementazione

La nuova implementazione deve fornire: pianificazione pura con regole condivise coi produttori reali; riferimenti a pacchetti condivisi e selezione versioni; validazione di categorie e metadati di ecosistema; test per dipendenze cross-ambito, lock, rollback transazionale e pulizia basata sui riferimenti; rifiuto di pacchetti sorgente contaminati e vecchi formati; capacità e registrazioni di accettazione per target; verifica di ricostruzione pulita e ripristino da errore. Finché produttori e validatori non soddisfano questi requisiti, non pubblicare nuovi artefatti né certificare il nuovo layout con l'output della vecchia pianificazione.

L'aggiornamento esclusivo degli standard non avvia compilazione, generazione di installer né packaging di rilascio. Sincronizzare le lingue registrate, la navigazione e le note di implementazione correnti, quindi eseguire i seguenti controlli documentali (che effettuano solo verifiche integrate temporanee e non pubblicano artefatti in Release):

```text
python Resources/Tools/Packaging/veroscript_docs.py check
python Resources/Tools/Packaging/veroscript_docs.py check-collection
```
