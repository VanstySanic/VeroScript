# Installare e gestire pacchetti di estensione

Una sorgente radice esplicita di progetto vincola anche le dipendenze transitive con lo stesso nome che omettono una sorgente. I loro vincoli di versione e digest continuano ad applicarsi; sorgenti esplicite in conflitto restano errori. L'installazione offline dei protocolli dichiara quindi esplicitamente l'archivio locale `vs-network` prima di installare `vs-http` o `vs-websocket`.

`veroscript-project.json` memorizza dipendenze del progetto, abilitazione dei pacchetti e configurazione. La radice della distribuzione contiene `veroscript-package.json`; i grafi di build usano `veroscript-build.json`. Ogni file viene validato rispetto al proprio formato e schema.

Usare il gestore pacchetti opzionale per installare librerie script, risorse ed estensioni native in un progetto esplicito o in un Runtime/Core SDK. Una distribuzione è un archivio ZIP denominato .vspkg o .zip, con veroscript-package.json alla radice. È distinta da una libreria script .vslib, da un'applicazione .vsapp e da una cache .vsbc.

## Selezionare l'ambiente

I comandi usano la directory di avvio come radice del progetto. --path seleziona un altro progetto; --root seleziona il Runtime/Core SDK verificato della CLI in esecuzione e --root --path seleziona un altro componente verificato. I percorsi relativi usano la directory di avvio. Lo storage di progetto/SDK usa per impostazione predefinita .veroscript/packages; lo storage Runtime usa Packages. Non esiste un ambito di installazione utente, alcuna unione implicita né alcuna installazione automatica durante l'esecuzione degli script.

## Comandi

```sh
veroscript env --json
veroscript install ./library.vspkg --path ./app
veroscript install --path ./app --locked --offline
veroscript list --path ./app --json
veroscript show example-math --path ./app
veroscript disable example-math --path ./app
veroscript enable example-math --path ./app
veroscript verify --path ./app
veroscript uninstall example-math --path ./app
veroscript clean --path ./app
veroscript pack ./library --output ./library.vspkg
veroscript --path ./app ./app/main.vs
veroscript deploy --path ./app --output ./deployment
```

install risolve e installa; --locked preserva il lock e --offline vieta l'accesso alla rete. Gli artefatti remoti richiedono la propria cache completa; le sorgenti di archivi locali devono continuare a esistere. Uno snapshot bloccato esistente di una directory può sopravvivere alla rimozione della sorgente originale. --upgrade seleziona nuove versioni e non può combinarsi con --locked. list/show ispezionano; verify controlla l'integrità; disable mantiene file e blocchi di versione, ma non può rompere dipendenze attive; enable ripristina la selezione. clean rimuove solo generazioni proprietarie non referenziate senza lease attivi.

pack non sovrascrive un output esistente. Usare un nuovo percorso di output oppure spostare il vecchio archivio prima di generare la sua sostituzione.

## Aggiornamento, disinstallazione e installazione ripetuta

```sh
veroscript install example-math --path ./app --upgrade
veroscript install --path ./app --upgrade
veroscript uninstall example-math --path ./app
```

Il primo comando riconsidera la dipendenza radice nominata; il secondo riconsidera l'intero grafo delle dipendenze. Non esiste un sottocomando `update` separato. `--upgrade` rispetta i vincoli di versione e la sorgente dichiarati e non può combinarsi con `--locked`. L'aggiunta di una dipendenza da registro senza versione fissa inizialmente la versione esatta selezionata; modificare il requisito o installare esplicitamente `name@version` per superare tale vincolo. Una dipendenza locale da directory/archivio continua a usare quella sorgente locale. Gli [esempi locali](../../../Examples/README.md) mostrano entrambi i comandi di aggiornamento senza richiedere un registro.

Senza `--upgrade`, l'installazione preferisce una versione bloccata ancora valida e riutilizza contenuti di pacchetto identici. Modificare requisiti, sorgenti o contenuti locali può richiedere una risoluzione diversa. L'installazione ripetuta crea comunque una nuova generazione ed esegue nuovamente azioni di installazione, processori fidati e hook consentiti; non è un'operazione che salta ogni elaborazione quando il pacchetto esiste già. Gli hook richiedono comunque `--allow-hooks` a ogni invocazione. `--locked` vincola il risultato del lock e `--offline` vieta la rete; nessuno dei due sopprime l'elaborazione dell'installazione.

`uninstall` accetta dipendenze radice dichiarate. Rimuove il requisito radice ed elimina le dipendenze non più necessarie alle radici rimanenti, preservando le dipendenze condivise. Rimuovere o aggiornare una radice dipendente anziché disinstallare per nome una dipendenza solo indiretta. Le generazioni di installazione non referenziate possono essere recuperate separatamente con `clean` una volta terminati tutti i lease attivi.

Durante la risoluzione di un'installazione non bloccata, il risolutore può provare un altro candidato che soddisfi i vincoli se l'elenco pacchetti di una dipendenza è confermato mancante dal proprio registro oppure assente dalla cache offline. Se non rimane alcuna soluzione, la diagnostica di elenco mancante identifica il pacchetto, la sorgente e la catena di dipendenze. Un errore di trasporto o un archivio mancante resta un errore. `--locked` richiede l'identità del pacchetto registrata e fallisce se i suoi dati richiesti non sono disponibili.

<a id="retarget-upgraded-core"></a>

Per aggiornare da un formato di pacchetto precedente, preparare una directory di progetto pulita come `./app-new`. Copiare i sorgenti, le risorse richieste, `veroscript-project.json` e l'eventuale `veroscript-build.json`. Mantenere `veroscript.lock`, `.veroscript/` e le distribuzioni generate nel vecchio ambiente. Nella configurazione di progetto copiata, aggiornare i vecchi vincoli di versione e le sorgenti locali affinché puntino a pacchetti nel formato `0.2.1` corrispondenti al target del nuovo Runtime e ai requisiti di build Core. Se il progetto imposta una `packageManager.directory` personalizzata, usare una directory pulita per la nuova copia.

Dalla directory padre, usare il nuovo Runtime. Se sono presenti più installazioni in `PATH`, usare il percorso completo del nuovo eseguibile nei comandi seguenti. Verificare che `--version` riporti la versione prevista prima di eseguire `install`.

```sh
veroscript --version
veroscript install --path ./app-new
veroscript verify --path ./app-new
```

La prima installazione crea un nuovo lockfile e stato di installazione. Se si distribuisce uno snapshot di distribuzione, rigenerarlo con `veroscript deploy --path ./app-new --output ./deployment-new`, usando una nuova directory di output.

Usare il comando seguente per riassociare un ambiente i cui dati di pacchetto usano già i formati correnti.

Dopo aver cambiato la versione o la build di Core sullo stesso sistema operativo, architettura e ambiente, eseguire `veroscript install --path ./app` usando il nuovo Runtime. Un'installazione riuscita rivalida le dipendenze e aggiorna il lock per quel Core. Gli archivi compatibili possono essere riutilizzati con i loro digest esistenti. Omettere `--locked` per questa operazione perché richiede il target originale. Usare un lockfile separato per un target diverso.

## Esecuzione e distribuzione

Run/check/eval/REPL/watch, packaging bytecode e AOT sorgente supportato consumano l'ambiente installato selezionato. Senza selettori espliciti, le esecuzioni di script scoprono un progetto dal punto di ingresso, eval/REPL dalla directory di avvio, quindi ricadono sul componente in esecuzione. L'integrazione LSP/DAP/Interop è specifica dell'adattatore; queste interfacce non condividono automaticamente i selettori di pacchetto della CLI. DAP rifiuta selettori espliciti non supportati. AOT richiede comunque i bridge nativi del target.

deploy richiede una nuova directory di output e copia la chiusura delle dipendenze runtime abilitate, risorse, licenze e snapshot di caricamento portatile. Le dipendenze solo-compilazione/sviluppo vengono escluse. L'applicazione/.vsapp viene fornita separatamente. L'installazione cross-target valida e copia i dati di target senza eseguire librerie del target; ogni piattaforma richiede la propria accettazione.

Per esportare un target esterno installato, passare il suo descrittore di target esatto a `deploy --target <file>` o chiamare `FInstalledEnvironment::DeployForTarget`. L'esportazione valida e copia la chiusura come dati. Il caricamento di una distribuzione per l'esecuzione richiede comunque un target host corrispondente.

## Configurazione, errori e lingua

`recovery-conflict` indica che un file di gestione differisce da entrambi i valori registrati in una transazione interrotta. Viene preservato con `transaction.json`; un rollback bloccato può segnalare `recovery-required`. Eseguire il backup del file in conflitto e risolvere il journal conservato prima di riprovare. Non eliminare semplicemente il journal.

--packages-dir, --cache-dir e --lockfile sovrascrivono esplicitamente lo storage. Non spostare un'installazione esistente modificandone il percorso di storage; reinstallare in un nuovo ambiente o distribuirla. environment-changed preserva le modifiche concorrenti: rileggere e riprovare. layout-conflict significa che i percorsi di stato/lock/proprietà si sovrappongono. restart-required significa che un'implementazione nativa attiva non può coesistere con la sostituzione.

Le opzioni pacchetto --lang e la ripetibile --fallback-lang selezionano il testo visualizzato del pacchetto indipendentemente dalla locale diagnostica del compilatore. La diagnostica integrata del gestore pacchetti trasporta attualmente messaggi in inglese e campi code stabili; basare la logica su code, non sul testo visualizzato tradotto. --json mantiene separati i risultati leggibili dalla macchina dai messaggi. I comandi pacchetto non sono disponibili nelle build che disabilitano il gestore opzionale.

[Creare distribuzioni](authoring.md) · [Consumare ambienti installati da C++](embedding.md)

## Installare un elenco di dipendenze

```sh
veroscript install -r requirements.txt
veroscript install --requirement "config/dependencies.txt" --path ./app
veroscript install -r requirements.txt --root
veroscript install -r requirements.txt --locked --offline
```

`-r FILE`, `-rFILE`, `--requirement FILE` e `--requirement=FILE` sono opzioni ripetibili valide solo per install. Possono accompagnare singoli argomenti di pacchetto. Il nome del file è arbitrario; non è richiesto alcun suffisso `.txt`. I percorsi dei file da riga di comando vengono risolti dalla directory di avvio, indipendentemente da `--path` / `--root`. All'interno di un elenco, gli elenchi annidati e le distribuzioni locali vengono risolti dalla directory del file contenitore. Sono supportati percorsi assoluti, percorsi UTF-8 e spazi; racchiudere tra virgolette i percorsi contenenti spazi o caratteri di commento. I backslash nei percorsi Windows tra virgolette restano letterali; funzionano anche gli slash.

Esempio di elenco UTF-8 (sono accettati LF/CRLF e un BOM UTF-8 opzionale):

```text
# Registry requirements use VeroScript versions.
gui==0.1.1
math >= 0.1.1, < 0.2.0 # both comparisons apply
widgets@0.1.1-beta.1
-r "lists/common.txt"
"../archives/local library.vspkg"
tools @ "../tools"
assets @ https://example.com/assets/download
```

Ogni riga logica contiene una dipendenza o un'inclusione locale `-r` / `--requirement`. Righe vuote e commenti `#` vengono ignorati; i commenti inline richiedono uno spazio bianco prima di `#` fuori dalle virgolette. Un backslash finale non sottoposto a escape unisce la riga fisica successiva con uno spazio; i commenti vengono rimossi successivamente. Nomi di pacchetto ripetuti intersecano i requisiti di versione; sorgenti o impostazioni esplicite divergenti falliscono anziché sovrascrivere silenziosamente una voce precedente. I riferimenti diretti con nome verificano il nome effettivo nel manifest del pacchetto. Le sorgenti locali relative vengono ricalcolate nel `veroscript-project.json` del progetto selezionato; gli hash risolti di URL/archivi vengono registrati normalmente. Le dipendenze esistenti del progetto vengono conservate e le voci esplicite dell'elenco aggiornano i corrispondenti requisiti radice. Tutte le voci usano una sola risoluzione delle dipendenze e transazione di installazione. `--locked`, `--offline`, `--upgrade` e gli hook opt-in mantengono la loro semantica abituale. Un batch fallito non conferma un set parziale di dipendenze. Modifiche concorrenti agli elenchi di input invalidano il commit pendente.

Gli operatori di versione sono `==` / `=`, `<`, `<=`, `>` e `>=`; i confronti separati da virgole o spazi bianchi indicano AND. `name@<requirement>` accetta anche la sintassi VeroScript esistente, incluso `name@*`. Un nome semplice mantiene un requisito di progetto esistente; una nuova radice di registro senza versione viene fissata alla versione selezionata. `name @ <path-or-URL>` usa spazi bianchi attorno a `@` e seleziona una sorgente diretta. I percorsi senza slash dovrebbero usare `./directory` o virgolette per distinguerli dai nomi di pacchetto.

Questo è un formato VeroScript per elenchi di dipendenze ispirato a pip, che usa nomi e versioni di pacchetto VeroScript. Extra specifici di Python, marker di ambiente, installazioni VCS/editable, file di vincoli, `~=`, `!=` e opzioni pip non sono accettati. Le inclusioni devono essere file locali; il contenuto dell'elenco non espande variabili d'ambiente, `~`, escape di shell o glob. Configurare registri, mirror, credenziali e permessi di installazione tramite le opzioni CLI/host esistenti. Cicli di inclusione, UTF-8 malformato e sintassi non valida producono diagnostica con file/riga. Letture, profondità/numero di inclusioni, numero di voci, metadati aggregati, cancellazione e scadenze usano i limiti client esistenti. Il file dei requisiti è un input esplicito; il normale `install` continua a usare `veroscript-project.json` e non scopre automaticamente gli elenchi di testo.

### Esempio offline

Copiare la directory `library` dall'[esempio locale di pacchetto](../../../Examples/README.md) in `workspace/vendor/library`. Creare i due file seguenti, quindi eseguire i comandi da `workspace`. Il risultato elenca `example-math`; i requisiti vengono salvati nel veroscript-project.json e nel lockfile dell'app selezionata.

`workspace/requirements.txt`:

```text
# Local package list
-r lists/local.txt
```

`workspace/lists/local.txt`:

```text
"../vendor/library"
```

```sh
mkdir app
veroscript install -r requirements.txt --path ./app --offline
veroscript install --requirement=requirements.txt --path ./app --locked --offline
veroscript list --path ./app --json
```

Cicli di inclusione, codifica non valida e violazioni dei limiti di risorse vengono rifiutati. La diagnostica riporta il file sorgente e la riga fisica iniziale quando disponibili. `requirements-changed` significa che un elenco è cambiato prima del commit; rileggere i file e riprovare.

Per una voce URL esplicita, `--locked` o `--offline` riutilizza un digest già registrato per lo stesso URL (e nome pacchetto, per un riferimento con nome). I byte in cache vengono comunque verificati; un URL sconosciuto o modificato non può prendere in prestito l'identità in cache di un altro URL. Una ripetizione offline richiede sia i requisiti di progetto salvati sia il contenuto completo verificato dell'archivio.

Un'installazione incompleta restituisce `recovery-required`, anche quando la prima transazione si è fermata prima di creare i record di progetto/stato; usare un'operazione esplicita di scrittura pacchetti per ripristinarla. Un journal `committed` valido e completamente applicato non blocca la lettura. `combine-processing` indica che gli output generati o i caricatori nativi sono stati preparati per dipendenze/configurazioni diverse: installare il grafo di pacchetti desiderato in un unico ambiente. `pack` non sostituisce mai un output esistente, incluso uno creato concorrentemente.

Lo storage dei pacchetti e i file di gestione rifiutano i collegamenti simbolici e le voci speciali. macOS consente gli alias di sistema `/tmp`, `/var` e `/etc` di proprietà di root solo con i loro target attesi `/private/...`, in modo che un normale progetto temporaneo o una cache possa usare tali antenati. Le voci di archivio dei pacchetti e i collegamenti sotto lo storage selezionato mantengono le rispettive regole di rifiuto esistenti.

<!-- docs-navigation -->

---

[VeroScript](../../../../../Resources/Docs/User/it-IT/index.md) · [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)