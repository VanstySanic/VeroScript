# Manutenzione dell'integrazione editor

Questa guida definisce il confine comune tra client editor e host nativi di esecuzione/protocollo. L'implementazione specifica del client e i formati delle risorse restano nelle guide dei moduli elencate di seguito.

Mantenere i client editor responsabili di configurazione, trasporto e presentazione IDE; semantica del compilatore, LSP e contratti DAP appartengono a Tooling/Core nativo. I cataloghi di binding nativi sono metadati, mai binding eseguibili. I test di dominio usano fixture di protocollo; il loro superamento non valida i safe point reali della VM né un host applicativo/UE. Installare il bridge di Session prima dell'esecuzione; l'host serializza il proprio singolo contesto di debug attivo e gestisce l'annullamento. `jitCapability` del Core è un contratto di servizio; il normale Run può passare un percorso di modulo compatibile esplicito oppure ereditare la selezione dell'ambiente moduli CLI (se non impostato usa `auto`). LSP/Check/debug VM locale non caricano JIT.

Mantenere insieme tutte le lingue registrate di UI e documentazione; preservare opzioni di comando, ID di messaggio e valori di protocollo. Validare i segnaposto con il formattatore effettivo del client. Le guide User coprono le operazioni; le guide Developer coprono architettura del client, build e rilascio. Verificare la compatibilità dichiarata di SDK, Runtime e piattaforma rispetto alle versioni selezionate e alle evidenze di accettazione reali.

## Implementazione specifica del client

- [VS Code](../../../../Extensions/Editor/VSCode/VeroScriptVSCode/Resources/Docs/Developer/it-IT/index.md)
- [JetBrains](../../../../Extensions/Editor/JetBrains/VeroScriptJetBrains/Resources/Docs/Developer/it-IT/index.md)
- [VS Code GUI](../../../../Extensions/Editor/VSCode/VeroScriptGuiVSCode/Resources/Docs/Developer/it-IT/index.md)
- [JetBrains GUI](../../../../Extensions/Editor/JetBrains/VeroScriptGuiJetBrains/Resources/Docs/Developer/it-IT/index.md)

<a id="vscode-localization"></a>

## Localizzazione VS Code

Mantenere `manifest.json` e `messages.json` sotto `Resources/Localization/<tag>/` di ciascuna estensione usando il tag di lingua del progetto. Il catalogo manifest traduce comandi e impostazioni registrati. Il catalogo messaggi fornisce le stringhe visualizzate a runtime.

La build consulta l'[elenco delle lingue di visualizzazione di VS Code](../../../Tools/Packaging/VSCodeDisplayLocales.json), prima per il tag completo in minuscolo e poi per la lingua primaria. Genera `package.nls*.json` e `dist/l10n/bundle.l10n*.json`. Ad esempio, `fr-FR` viene mappato a `fr`, `zh-CN` a `zh-cn`, mentre `en-US` produce i file senza suffisso. Una lingua host mancante o due tag mappati alla stessa lingua host interrompono la build. Gli archivi VSIX includono le traduzioni generate. Il controllo dell'archivio verifica i cataloghi inglesi predefiniti, gli insiemi di lingue corrispondenti, le chiavi dei messaggi e i segnaposto. Quando il repository è disponibile, verifica inoltre le lingue registrate e confronta i byte dei cataloghi con i rispettivi sorgenti.

## Contratti nativi condivisi

- [Tooling / LSP / DAP](../../../../VeroScriptTooling/Resources/Docs/Developer/it-IT/workspace-and-debug.md)
- [Session C++ / DAP](../../../../Extensions/Language/Cpp/Resources/Docs/User/it-IT/session-debugging.md)

<a id="acceptance-evidence"></a>

Per ogni esecuzione di accettazione, registrare OS/architettura, versioni di editor e Runtime, identità completa dei sorgenti, hash dei pacchetti, risultati reali e casi saltati. L'esecuzione nativa richiede una propria accettazione con il Runtime corrispondente. I risultati storici si applicano solo agli artefatti e all'ambiente registrati.

<a id="editor-icon-inputs"></a>

## Input condivisi delle icone

Il profilo mantenuto e le relative famiglie di output sono definiti da `Resources/Tools/Assets/generate-icons.cjs`. La grafica prodotto usa `#60A5FA`, i simboli file usano `#5D75AE` e i glifi editor conservano colori del tema e allineamento nativo. La rigenerazione completa aggiorna risorse prodotto/file SVG, PNG, ICO e ICNS e gli SVG editor. `--brand-only` aggiorna la famiglia prodotto. Seguire la [procedura di rigenerazione delle risorse](../../../Assets/icons/README.md#regeneration) per Node.js, `sharp` e `--sharp-module`. Il packaging Runtime consuma i file mantenuti.

I PNG di visualizzazione di VS Code vengono aggiornati dal PNG prodotto a ogni build dell'estensione. Gli SVG JetBrains con la V provengono dal generatore condiviso e Gradle colloca le icone dell'elenco plugin in `META-INF` preservando le altre risorse icona sotto `Icons`. Mantenere stabili percorsi delle risorse, suffissi tema e riferimenti nei manifest in tutte le lingue UI. Testi specifici del client e dettagli di packaging appartengono alle guide dei moduli.

VS Code impacchetta il README nella radice del modulo come pagina Dettagli dell'estensione, mentre JetBrains usa i campi description e vendor del descrittore plugin. Mantenere concisa la presentazione del prodotto e collegare il selettore della documentazione localizzata. I manuali pubblici e le procedure di manutenzione conservano i rispettivi originali e ruoli di pubblicazione.

<!-- docs-navigation -->

---

[Manutenzione della documentazione](index.md)

[en-US](../en-US/editors.md) · [de-DE](../de-DE/editors.md) · [es-ES](../es-ES/editors.md) · [fr-FR](../fr-FR/editors.md) · [it-IT](editors.md) · [ja-JP](../ja-JP/editors.md) · [ko-KR](../ko-KR/editors.md) · [pt-BR](../pt-BR/editors.md) · [ru-RU](../ru-RU/editors.md) · [zh-CN](../zh-CN/editors.md) · [zh-TW](../zh-TW/editors.md)
