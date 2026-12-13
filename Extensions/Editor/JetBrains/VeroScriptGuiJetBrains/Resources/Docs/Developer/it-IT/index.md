# Sviluppo dell'estensione GUI per JetBrains

## Proprietà e dipendenze

Il [descrittore del plugin](../../../META-INF/plugin.xml) possiede l'identità del plugin e la dipendenza obbligatoria dal plugin di base. Il progetto VeroScript di base fornisce la risoluzione del Runtime, le impostazioni del compilatore e l'evidenziazione lessicale VS; le sue classi non vengono reimpacchettate. La [dipendenza di progetto Gradle localPlugin](https://plugins.jetbrains.com/docs/intellij/tools-intellij-platform-gradle-plugin-dependencies-extension.html#local-plugin) fornisce l'integrazione di sviluppo, test e sandbox IDE. I due ZIP di installazione rimangono separati.

Usa JDK/JVM 21, Gradle 9.5.0, Kotlin 2.4.0 e IntelliJ Platform Gradle plugin
2.19.0. SDK: Rider 2026.1.2, build minima `261.24374.151`, ramo superiore
`262.*`. Altri rami richiedono una propria verifica. Non viene incluso alcun eseguibile nativo
o provider. La licenza MIT principale è inclusa come `META-INF/LICENSE`;
le note del wrapper Gradle sono in `Resources/Licenses`.

## Progettazione e contratti

`gui-compile` produce il contenitore applicativo standard `.vsapp`. Check e Preview
lo passano alla CLI nativa, che legge il contenitore e il bytecode del Core.
Usa insieme il Runtime corrispondente, le librerie VM e i provider GUI.

- `language/`: lexer indipendenti case-sensitive per markup e stili e PSI piatto;
  nessuna ispezione di namespace XML né semantica CSS del browser. L'evidenziazione a livelli
  riutilizza il lexer VS di base per gli script inline e il lexer GUI per gli stili inline.
- `GuiMarkupModel`: dati strutturali memorizzati nella cache per file per completamento,
  riferimenti sorgente e documentazione. Non esegue il type-checking. Durante la modifica non
  viene avviata alcuna scansione ricorsiva del workspace, verifica nativa automatica o anteprima.
  Le comodità di digitazione vengono saltate oltre 1 MiB e con più cursori.
- `Resources/Catalog/gui.json`: suggerimenti integrati dai metadati sorgente GUI.
  Rigenera con `python Resources/Tools/update-catalog.py`; esamina il diff.
  Gli hash sorgente evidenziano eventuali disallineamenti; questo catalogo non sostituisce `FGuiSchema`.
  Gli schemi personalizzati sconosciuti vengono validati dallo strumento nativo, mai rifiutati
  da questo elenco finito. Preserva le grafie Original/Mark e i binding/eventi ereditati.
  L'estrazione segue gli import locali da `VeroScriptGui.vs`, inclusi i file di supporto transitivi.
  I valori Mark omessi usano i nomi delle dichiarazioni. I confini delle classi e commenti/letterali
  mascherati mantengono indipendenti i metadati di ciascuna dichiarazione.
  Lo schema di catalogo 2 preserva il `qualifiedName` di ciascuna dichiarazione, inclusi gli
  ambiti `VS::Gui::Internal`. La ricerca e la documentazione dei widget usano tale nome;
  i nomi foglia e gli alias Mark restano disponibili. Genera e impacchetta il catalogo
  insieme al suo consumer.
- `run/`: eredita le impostazioni di base di Runtime/lingua/compilatore, quindi risolve ogni
  percorso rispetto alla propria origine. L'ordine CLI è: opzioni globali di compilatore/ambiente
  incluso `--path`, opzioni di backend GUI, task `gui-*`, opzioni del task, poi `--` e gli
  argomenti dello script di anteprima. Preserva `--asset` ripetuti e i limiti di frame `int64`.
- Check/compile non eseguono l'inizializzazione dello script. Preview possiede un solo processo
  nativo; il gestore di processi di Rider fornisce arresto/terminazione. Gli ID dei backend sono
  opzionali. Non esiste un adattatore di avvio DAP consapevole della GUI. Il collegamento a host
  preparati esistenti è responsabilità del plugin di base. I link file/riga nella console non
  reinterpretano le colonne native ML in code point come offset UTF-16.

L'estrazione dei metadati accetta spazi bianchi del linguaggio tra `@` e i nomi delle annotazioni, inclusi `@GuiWidget` e `@ GuiWidget`, con gli stessi risultati per proprietà/eventi ed ereditarietà. Le modifiche agli hash sorgente richiedono comunque l'aggiornamento e la revisione del catalogo anche quando i tipi esposti rimangono invariati.

## Verifica e rilascio

Invarianti dell'editor: ogni lexer possiede i propri token del linguaggio e rispetta intervalli
di scansione limitati, inclusi marcatori di chiusura parziali. I corpi inline si fermano al
successivo confine raw/CDATA senza cercare ripetutamente nel resto del file. Un caso di
regressione sul conteggio delle letture sorgente protegge la scansione lineare indipendentemente
dai tempi della macchina. Il completamento consuma i commit `=`/`:`, preserva i valori esistenti
e sostituisce l'intero nome con Tab. I riferimenti `src` locali semplici usano
`GuiStringLiteralManipulator` per rinomina e modifiche di percorso; eseguono l'escape del markup
inserito e preservano virgolette non chiuse. I percorsi con escape di entità rimangono fuori
dalla navigazione locale. I percorsi nativi assoluti si risolvono dalla radice del sistema
operativo e si ricollegano con il prefisso nativo completo, invece della semantica della radice
di progetto SDK. I percorsi relativi mantengono il contesto del file dichiarante. La conversione
di percorso rispetto alla radice di progetto SDK è disabilitata. Normalizza solo i separatori
nativi, preservando i backslash letterali POSIX. La decodifica dei riferimenti conserva i
caratteri `?` nei nomi di file e la normalizzazione NFC su macOS dell'SDK. Il rebinding relativo
mantiene il comportamento SDK: quando non è possibile formare un percorso relativo, il testo del
riferimento resta invariato. Gli spostamenti tra volumi/filesystem richiedono revisione e
accettazione separate; non vengono dichiarati come supporto alla migrazione automatica.
I target di documentazione rifiutano snapshot modificati; la documentazione di stile è limitata
ai token di proprietà. Le azioni contestuali azzerano le opzioni di template di task/ingresso
incompatibili e preservano gli output personalizzati applicabili. Il controllo statico esamina gli
input di proprietà anziché le cache SDK di Gradle o le sandbox.

Dalla directory di questo modulo:

```sh
python -B Resources/Tests/test_catalog.py
python -B Resources/Tools/check-static.py
./gradlew :test :verifyPluginProjectConfiguration :verifyPluginStructure :buildPlugin
./gradlew :veroscript:buildPlugin
./gradlew :verifyPlugin
```

Windows: `gradlew.bat`; POSIX: `bash ./gradlew` se necessario. Un SDK installato può essere
selezionato con `-PlocalIdePath=/absolute/path/to/Rider`. I percorsi di task dalla radice evitano
la selezione involontaria di tutti i task di test fratelli. Gli output sono ZIP separati
`VeroScriptGuiJetBrains-0.7.1.zip` e lo ZIP del plugin di base. Il packager IDE aggregato
registra GuiJetBrains indipendentemente, compila il suo plugin di base e verifica entrambi gli
ZIP locali insieme rispetto alle rispettive versioni. I comandi precedenti restano disponibili
per build di sviluppo autonome.

Quando il plugin di base non è pubblicato, `:verifyPlugin` da solo non può risolvere la dipendenza
richiesta dal Marketplace. Valida entrambi gli ZIP insieme con la CLI ufficiale di Plugin Verifier:
inserisci i loro percorsi assoluti su righe separate in `plugins.txt`, quindi esegui il comando
seguente. Questo fornisce il plugin di base locale per la risoluzione delle dipendenze; valida
entrambi i risultati riportati prima della pubblicazione.

```sh
java -jar /absolute/path/to/verifier-cli.jar check-plugin @/absolute/path/to/plugins.txt /absolute/path/to/Rider
```

I test coprono riavvii del lexer e modifiche incomplete, ereditarietà del catalogo e restrizioni
di stile, origini dei percorsi portabili, validazione di frame/ingresso, ordine delle opzioni CLI,
separazione degli argomenti, asset, sovrascritture, persistenza, registrazione e tutti i bundle di lingua registrati.
I test con fixture SDK non sostituiscono l'accettazione reale su Rider. Testa Check/Compile/Preview
con un Runtime reale abilitato alla GUI per ML/VS/artefatti, ricollocazione, provider installati,
percorsi con spazi/non-ASCII, annullamento/Stop e link agli errori nativi su ogni sistema operativo
target. Conferma evidenziazione inline, completamento/prima selezione, virgolette/tag, navigazione
`src` e normale comportamento `.vs` con entrambi i plugin installati.

Consulta [Manutenzione dell'integrazione editor](../../../../../../../../Resources/Docs/Developer/it-IT/editors.md#acceptance-evidence).

Le fixture dell'editor inizializzano normali soluzioni cartella di Rider tramite un modulo SDK
incluso solo per i test e usano file locali reali. ReSharper è disabilitato solo nella JVM di test;
la protezione contro il danneggiamento delle impostazioni dell'SDK usa i valori predefiniti
inizializzati di Rider.

L'interfaccia utente interattiva di Rider, Preview/Stop con finestra reale, la ricollocazione,
altri sistemi operativi e l'integrazione host reale richiedono ancora un'accettazione separata.
Questi risultati si applicano all'ambiente testato e non attestano i casi rimanenti.

Mantieni insieme i bundle UI localizzati e le localizzazioni parallele Utente/Sviluppatore. Il
manifesto del modulo è registrato nel catalogo condiviso; esegui i controlli di pubblicazione della
documentazione quando aggiorni la documentazione.

[Guida utente](../../User/it-IT/index.md) ·
[Standard](../../../../../../../../Resources/Docs/Standards/it-IT/GENERAL.md)

## Invocazione di Check/Bake e percorsi salvati

`GuiCommand.arguments()` antepone `--backend=vm` per `check` e `compile`, prima che `--path` possa preparare un ambiente di pacchetti, in modo che la selezione JIT di esecuzione sia soppressa per tali task. Preview non emette né un override del backend di esecuzione né un override JIT e mantiene i valori predefiniti nativi. I campi del backend GUI restano selezioni di servizio separate. `GuiCommand.persist()` converte solo `java.io.File.separatorChar` in `/` nei percorsi memorizzati relativi al progetto; preserva i backslash letterali nei nomi di file POSIX. Mantieni i test di regressione per l'ordine delle opzioni, i provider omessi/auto/none/personalizzati dopo la persistenza delle impostazioni e i round-trip dei nomi di file nativi. Verifica il comportamento dei percorsi su ogni sistema operativo target; i risultati Windows non validano il comportamento POSIX.

[SDK Rider](../../../../../VeroScriptJetBrains/Resources/Docs/Developer/it-IT/index.md#rider-platform-sdk)

<!-- docs-navigation -->

---

[Documentazione per sviluppatori](../../../../../../../../Resources/Docs/Developer/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
