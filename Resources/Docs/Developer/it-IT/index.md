# Manutenzione della documentazione

[Codice sorgente su GitHub](https://github.com/VanstySanic/VeroScript)

<a id="documentation-ownership"></a>

## Sorgenti autorevoli e proprietà

| Contenuto | Originale mantenuto |
| --- | --- |
| Introduzione del repository e avvio rapido | [README del repository in inglese](../../../../README.md) e traduzioni in `Resources/Docs/Repository/` |
| Integrazione comune degli editor | [Manutenzione integrazione editor](editors.md) |
| Percorsi di lettura condivisi, relazioni tra moduli, tutorial e standard di sviluppo e contribuzione del progetto | `Resources/Docs` nella radice |
| Comportamento dei moduli, API pubbliche, valori predefiniti e limiti; architettura, build e manutenzione dei moduli | `Resources/Docs/User/<locale>` e `Developer/<locale>` del modulo proprietario |
| Manutenzione condivisa dei provider nei moduli multimediali | [Manutenzione multimediale](multimedia.md) |
| Alberi All/User esportati e archivi ZIP | Output generato; modificare l'originale referenziato e ripubblicare |

Mantenere un solo originale per ogni argomento e lingua. Le pagine di ingresso possono riassumere e collegare il proprietario; contratti completi, procedure e valori predefiniti soggetti a variazione appartengono al proprietario. Aggiornare in parallelo gli originali in tutte le lingue registrate. Le procedure condivise tra moduli appartengono a questa sezione; i dettagli di protocollo e SDK appartengono al rispettivo modulo. Le revisioni precedenti della documentazione restano nel controllo di versione.

`documentation.json` registra i manifest dei moduli e le risorse di supporto. Il `manifest.json` di ciascun modulo mappa i propri originali User su percorsi di pubblicazione stabili; le pagine Developer restano con il modulo. Un sorgente può essere pubblicato una sola volta nella raccolta All. Il pacchetto User proietta da essa lo stesso contenuto User/Tutorials. Le copie impacchettate non sono sorgenti di manutenzione aggiuntivi.

## Localizzazione e percorsi

<a id="official-locale-registry"></a>

Registrare ogni lingua ufficiale una sola volta in [Resources/locales.json](../../../locales.json). Inserire il tag canonico, il nome visualizzato nativo e le etichette tradotte della documentazione. Aggiungere la documentazione e i cataloghi di messaggi corrispondenti nelle rispettive directory proprietarie. Mantenere allineati nomi file, ID di messaggio e argomenti di formato rispetto agli originali. Usare l'originale in cinese semplificato per gli standard del progetto e `en-US` per i contratti dei messaggi diagnostici.

Dalla radice del repository, eseguire `python Resources/Tools/Packaging/veroscript_docs.py sync-navigation` per aggiornare i selettori di lingua nei sorgenti. Verificare quindi la raccolta e gli inventari delle risorse localizzate prima della pubblicazione. Il sincronizzatore aggiorna il selettore alla fine di un piè di pagina `<!-- docs-navigation -->`. Per un selettore collocato altrove, inserire `<!-- locale-navigation -->` immediatamente prima della relativa riga.

Mantenere allineati il selettore di lingua e i passaggi di avvio rapido del README del repository in tutte le versioni localizzate. `documentation.json` registra queste pagine come punti di ingresso sorgente per la validazione dei collegamenti. Sono mantenute nel repository, al di fuori dei pacchetti di documentazione All e User.

Mantenere allineati nomi file e semantica delle pagine in tutte le lingue registrate, inclusa Overview. Conservare nomi API, ID diagnostici, chiavi JSON, comandi e codice eseguibile. I risultati di accettazione precedenti si applicano solo ai sorgenti, artefatti e ambienti registrati.

I manifest dei moduli mappano gli originali User su percorsi di pubblicazione stabili. Riscrivere i collegamenti a pagine/risorse incluse come URL relativi, preservando lingue, ancore, percorsi codificati, query, immagini e collegamenti di riferimento; lasciare intatti codice e commenti HTML. I riferimenti solo sorgente aprono il repository online. La documentazione storica si recupera tramite controllo di versione, non copiandola nelle pubblicazioni.

Per il formato sorgente della documentazione e dei file di localizzazione mantenuti, seguire le [regole condivise di fine riga dei file](../../Standards/it-IT/GENERAL.md). Queste regole del repository lasciano invariato il supporto di linguaggio e strumenti per l'input CRLF. La pubblicazione genera copie normalizzate senza riscrivere gli originali mantenuti né le risorse binarie.

## Validazione e pubblicazione

Eseguire i comandi seguenti dalla radice del repository. Ogni pubblicazione ricostruisce dagli originali correnti; le normali modifiche di testo entrano direttamente nella pubblicazione successiva. Eseguire il commit solo degli originali mantenuti. L'assemblaggio della raccolta rifiuta modifiche ai sorgenti effettuate durante la generazione e pulisce la propria directory temporanea in caso di successo o errore. La CI verifica parità delle lingue, inventari dei file, byte esatti di pubblicazione e collegamenti. Il testo Markdown/JSON pubblicato usa LF; avvisi di licenza originali, risorse binarie e originali degli autori conservano i propri byte.

```powershell
python Resources/Tools/Packaging/veroscript_docs.py check
python Resources/Tools/Packaging/veroscript_docs.py check-collection
python Resources/Tools/Packaging/veroscript_docs.py publish --audience All --output .tmp/docs-preview
python Resources/Tools/Packaging/veroscript_docs.py verify-publication --audience All --output .tmp/docs-preview
./Resources/Tools/Packaging/package-veroscript-docs.ps1 -OutRoot .tmp/docs-collection-package
./Resources/Tools/Packaging/package-veroscript-docs.ps1 -Audience User -OutRoot .tmp/docs-user-package
```

`build` e `publish` richiedono una sottodirectory di output vuota dedicata dentro `.tmp` o `dist` del repository. L'output diretto sotto `Release` sorgente o in una raccolta gestita esistente viene rifiutato; la pubblicazione di Resources passa attraverso il publisher transazionale di prodotto. Usare una nuova directory di anteprima a ogni esecuzione. Per esportazioni ZIP autonome ripetute, usare `package-veroscript-docs.ps1`, che prepara e valida il nuovo pacchetto prima di sostituire l'artefatto precedente.

<a id="integrated-publication-views"></a>

`package-veroscript-docs.ps1` usa per impostazione predefinita All, con Overview, User, Developer, Standards, Tutorials, note di rilascio e risorse collegate. `-Audience User` pubblica i riferimenti in `docs/User/<locale>/...`, i tutorial completi in `docs/Tutorials/<locale>/...` e le note di rilascio in `docs/Releases/<locale>/...`, con le relative dipendenze. In entrambe le viste, i collegamenti dalle note di rilascio verso pagine User incluse, tutorial e altre note di rilascio funzionano offline. Le pagine Developer e i riferimenti solo sorgente aprono il repository. Nessuna vista include History.

Questo script esporta documentazione autonoma e non pubblica nella raccolta di prodotti gestita. Il suo output predefinito è `dist/docs/<Audience>/<version>/`, oppure `dist/docs/Custom/<version>/` con `-SourceRoot`. Usare `-OutRoot` per una directory di output alternativa dedicata. I rilasci completi di Resources assemblano la vista User tramite il publisher di prodotto.

I rilasci completi pubblicano la vista User tramite Resources in `Release/Resources/any/<version>/Resources/Docs/`, accanto a `Resources/Scripts` e `Resources/Assets`. Gli archivi Runtime/SDK/estensioni e gli installer attuali omettono documentazione ed esempi scritti manualmente. Leggere [release-layout.md](../../../../VeroScriptInstaller/Resources/Docs/Developer/it-IT/release-layout.md) nella guida Developer dell'installer per la politica sui payload.

Gli [standard di sviluppo e contribuzione del progetto](../../Standards/it-IT/README.md) si applicano solo al lavoro sul repository VeroScript, non all'uso dell'SDK, e non aggiungono condizioni alla licenza MIT. In `documentation.json`, `standardsAudience` deve essere `Developer`: Standards è incluso solo in `All` come materiale per sviluppatori, non in `User`, nella documentazione utente in Resources, negli archivi Runtime/SDK/estensioni o negli installer. Gli avvisi di copyright e licenza dei sorgenti restano intatti.

Gli standard di sviluppo e contribuzione del progetto sono mantenuti in `Resources/Docs/Standards/<locale>`: `zh-CN` definisce le regole e le altre lingue registrate restano equivalenti. La pubblicazione legge direttamente questi originali. Questo repository autonomo non ha alcun mirror di standard IDE. `sync-standards` aggiorna un riferimento gestito solo quando un consumer ValenceStudio viene rilevato tramite il suo catalogo documentale; altrimenti non crea alcun mirror.

È richiesto Python 3.11+. `check` valida i sorgenti ed eventuali consumer di standard rilevati; `check-collection` valida una raccolta completa temporanea; `build/verify` produce un'anteprima dell'estrazione User; `publish/verify-publication` pubblica e verifica All o User dagli originali correnti. Un `-SourceRoot` personalizzato esporta l'albero esplicitamente fornito e non può essere combinato con `-Audience`. Collegamenti mancanti o in fuga, ancore mancanti, alberi vuoti, collegamenti del filesystem e voci speciali vengono rifiutati; sorgente e output non possono sovrapporsi. Lo ZIP include risorse nascoste e directory vuote; una sostituzione fallita ripristina l'artefatto precedente, conservando una copia di ripristino se il rollback fallisce. I riferimenti online ai sorgenti richiedono accesso alla rete; i renderer HTML devono convertire i collegamenti `.md` e preservare gli ID delle intestazioni. Per build di prodotto, controlli dei payload e registrazioni di accettazione runtime, seguire la [Procedura di validazione del rilascio](../../../../VeroScriptInstaller/Resources/Docs/Developer/it-IT/release-validation.md).

## Manifest del modulo

Nel file radice `Resources/Docs/documentation.json`, il prefisso `$module/` indica la radice del modulo sorgente proprietario. Mantenere invariati i nomi di directory prodotto come `VeroScript`; i manifest dei moduli continuano a usare percorsi relativi alla propria directory Docs. Dopo aver spostato o rinominato la directory esterna, aggiornare i comandi letterali nella documentazione scritta e i percorsi reali nei workflow del repository. Gli script PowerShell usati con Windows PowerShell 5.1 devono conservare il BOM UTF-8 quando contengono testo non ASCII.

```json
{
  "schemaVersion": 1,
  "module": "VeroScriptCli",
  "user": [
    {
      "source": "User/{locale}/index.md",
      "output": "{locale}/toolchain/cli.md"
    },
    {
      "source": "User/{locale}/packages.md",
      "output": "{locale}/toolchain/packages.md"
    }
  ],
  "developer": true
}
```

## Scopo dei documenti

User descrive attività per l'utente, comportamento delle API pubbliche, configurazione e limiti. Developer descrive architettura, proprietà dell'implementazione, build, test e pubblicazione. Tutorials insegna un'attività attraverso prerequisiti, passaggi e risultati attesi. Standards contiene solo le regole approvate dal manutentore per lo sviluppo e i contributi a questo progetto. Piani precedenti ed evidenze di validazione appartengono al controllo di versione o agli output temporanei e non certificano mai un workspace modificato.

Mantenere corpi dei documenti, titoli e nomi file privi di date di calendario e identificatori personali non essenziali. Le spiegazioni generali descrivono il comportamento senza ripetere il numero di versione corrente. Conservare versioni esatte dove richiesto da compatibilità, requisiti degli strumenti, contratti ABI o di formato, esempi eseguibili, selezione artefatti o avvisi di licenza originali. Collegare i metadati mantenuti invece di copiare identificatori soggetti a cambiamento. Collocare log datati e snapshot di accettazione negli output temporanei ignorati. Le pagine User non ripetono la metodologia di test né dettagli interni di implementazione.

## Collegamenti e confini di pubblico

I collegamenti relativi nelle pagine User devono risolversi all'interno della vista User, di Tutorials o delle risorse di supporto registrate. Un collegamento relativo da User verso Developer o Standards impedisce la pubblicazione sia di All sia di User. Mantenere implementazione del server, manutenzione e procedure di accettazione nelle pagine Developer e descrivere l'utilizzo osservabile in User. Le pagine Developer possono collegare il contratto User pertinente. Verificare la raccolta sorgente ed entrambi i pacchetti di pubblico dopo aver modificato collegamenti tra moduli.

## Riferimenti dei moduli

| Area | Riferimenti |
| --- | --- |
| Linguaggio e strumenti | [VeroScript](../../../../VeroScript/Resources/Docs/Developer/it-IT/index.md) · [CLI](../../../../VeroScriptCli/Resources/Docs/Developer/it-IT/index.md) · [Tooling](../../../../VeroScriptTooling/Resources/Docs/Developer/it-IT/index.md) |
| SDK host | [Interop](../../../../VeroScriptInterop/Resources/Docs/Developer/it-IT/index.md) · [C++](../../../../Extensions/Language/Cpp/Resources/Docs/Developer/it-IT/index.md) · [Python](../../../../Extensions/Language/Python/Resources/Docs/Developer/it-IT/index.md) · [C#](../../../../Extensions/Language/CSharp/Resources/Docs/Developer/it-IT/index.md) · [Java](../../../../Extensions/Language/Java/Resources/Docs/Developer/it-IT/index.md) · [Adattatori di linguaggio](source-adapters.md) · [WebAssembly](../../../../Extensions/Platform/WebAssembly/Resources/Docs/Developer/it-IT/index.md) |
| Motori di esecuzione | [Bytecode VM](../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/Developer/it-IT/index.md) · [AsmJit](../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/Developer/it-IT/index.md) |
| Pacchetti e applicazioni | [PackageManager](../../../../VeroScriptPackageManager/Resources/Docs/Developer/it-IT/index.md) · [Application](../../../../VeroScriptApplication/Resources/Docs/Developer/it-IT/index.md) · [Build](../../../../VeroScriptBuild/Resources/Docs/Developer/it-IT/index.md) · [Installer](../../../../VeroScriptInstaller/Resources/Docs/Developer/it-IT/index.md) |
| Editor | [VS Code](../../../../Extensions/Editor/VSCode/VeroScriptVSCode/Resources/Docs/Developer/it-IT/index.md) · [VS Code GUI](../../../../Extensions/Editor/VSCode/VeroScriptGuiVSCode/Resources/Docs/Developer/it-IT/index.md) · [JetBrains](../../../../Extensions/Editor/JetBrains/VeroScriptJetBrains/Resources/Docs/Developer/it-IT/index.md) · [JetBrains GUI](../../../../Extensions/Editor/JetBrains/VeroScriptGuiJetBrains/Resources/Docs/Developer/it-IT/index.md) |
| Piattaforme embedded | [Mobile](../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/Developer/it-IT/index.md) · [Android](../../../../Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Docs/Developer/it-IT/index.md) · [iOS](../../../../Extensions/Platform/Mobile/VeroScriptIOS/Resources/Docs/Developer/it-IT/index.md) |
| Dati e rete | [JSON](../../../../Modules/Network/VeroScriptJson/Resources/Docs/Developer/it-IT/index.md) · [Network](../../../../Modules/Network/VeroScriptNetwork/Resources/Docs/Developer/it-IT/index.md) · [HTTP](../../../../Modules/Network/VeroScriptHttp/Resources/Docs/Developer/it-IT/index.md) · [WebSocket](../../../../Modules/Network/VeroScriptWebSocket/Resources/Docs/Developer/it-IT/index.md) · [Boost](../../../../Modules/Network/Backend/VeroScriptBoost/Resources/Docs/Developer/it-IT/index.md) · [Curl](../../../../Modules/Network/Backend/VeroScriptCurl/Resources/Docs/Developer/it-IT/index.md) · [P2P](../../../../Modules/Network/VeroScriptP2P/Resources/Docs/Developer/it-IT/index.md) · [DataChannel](../../../../Modules/Network/Backend/VeroScriptDataChannel/Resources/Docs/Developer/it-IT/index.md) |
| Multimedia e GUI | [Platform](../../../../Modules/Multimedia/VeroScriptPlatform/Resources/Docs/Developer/it-IT/index.md) · [Graphics](../../../../Modules/Multimedia/VeroScriptGraphics/Resources/Docs/Developer/it-IT/index.md) · [Audio](../../../../Modules/Multimedia/VeroScriptAudio/Resources/Docs/Developer/it-IT/index.md) · [Image](../../../../Modules/Multimedia/VeroScriptImage/Resources/Docs/Developer/it-IT/index.md) · [Font](../../../../Modules/Multimedia/VeroScriptFont/Resources/Docs/Developer/it-IT/index.md) · [Gui](../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/Developer/it-IT/index.md) · [Sdl3](../../../../Modules/Multimedia/Backend/VeroScriptSdl3/Resources/Docs/Developer/it-IT/index.md) · [Stb](../../../../Modules/Multimedia/Backend/VeroScriptStb/Resources/Docs/Developer/it-IT/index.md) · [FontBackend](../../../../Modules/Multimedia/Backend/VeroScriptFontBackend/Resources/Docs/Developer/it-IT/index.md) · [RmlUi](../../../../Modules/Multimedia/Backend/VeroScriptRmlUi/Resources/Docs/Developer/it-IT/index.md) · [Media](../../../../Modules/Multimedia/VeroScriptMedia/Resources/Docs/Developer/it-IT/index.md) · [MediaGStreamer](../../../../Modules/Multimedia/Backend/VeroScriptMediaGStreamer/Resources/Docs/Developer/it-IT/index.md) · [CEF](../../../../Modules/Multimedia/VeroScriptCEF/Resources/Docs/Developer/it-IT/index.md) · [WebView](../../../../Modules/Multimedia/VeroScriptWebView/Resources/Docs/Developer/it-IT/index.md) · [WebViewBackend](../../../../Modules/Multimedia/Backend/VeroScriptWebViewBackend/Resources/Docs/Developer/it-IT/index.md) · [GuiMedia](../../../../Modules/Multimedia/VeroScriptGuiMedia/Resources/Docs/Developer/it-IT/index.md) · [GuiCEF](../../../../Modules/Multimedia/VeroScriptGuiCEF/Resources/Docs/Developer/it-IT/index.md) · [GuiWebView](../../../../Modules/Multimedia/VeroScriptGuiWebView/Resources/Docs/Developer/it-IT/index.md) |

Usare collegamenti relativi tra guide correnti dello stesso repository. Gli URL del repository online non devono aggirare i confini di pubblico né trasformare la documentazione inclusa in una dipendenza di rete; i controlli sui sorgenti e sulla pubblicazione li rifiutano. I riferimenti al codice sorgente mantengono il loro comportamento esistente.

<a id="current-publication-policy"></a>

Sia All sia User pubblicano esclusivamente documentazione corrente. Le directory History, i vecchi piani e gli snapshot di validazione non sono input di pubblicazione; conservare le revisioni precedenti nel controllo di versione e le evidenze di validazione esatte negli output temporanei ignorati. Un sorgente o un SourceRoot personalizzato contenente un percorso History viene rifiutato, incluse le varianti di maiuscole/minuscole. Pubblicare Overview, User, Developer, Standards, Tutorials completi e le relative dipendenze secondo il pubblico selezionato.

<a id="module-entrypoints"></a>

Il README nella radice del modulo ne presenta scopo, moduli correlati, documentazione e collegamenti alle licenze. Il suo `Resources/Docs/README` è il selettore di lingua e pubblico usato dalla pubblicazione della raccolta. L'utilizzo dettagliato appartiene a User, implementazione/build/verifica a Developer e lezioni passo passo a Tutorials. I sottomoduli degli strumenti di linguaggio collegano gli originali della guida del proprio gruppo. Mantenere queste voci concise e aggiornarne i collegamenti relativi quando si spostano file; non mantenere un secondo manuale né registrazioni di accettazione in un README.

[Manutenzione degli adattatori di linguaggio sorgente](source-adapters.md) · [Registro di versioni e contratti](version-contracts.md)

<!-- docs-navigation -->

---

[Guida per gli sviluppatori](index.md)

Lingua: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
