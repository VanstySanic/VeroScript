# Documentazione per sviluppatori — VS Code

Le responsabilità condivise tra editor e strumenti nativi e la manutenzione localizzata sono mantenute in [Integrazione comune degli editor](../../../../../../../../Resources/Docs/Developer/it-IT/editors.md).

Mantieni Core, Tooling, VM, JIT e provider GUI provenienti da una configurazione sorgente/build nativa corrispondente, inclusa la modalità del linguaggio C++; la stessa versione di prodotto da sola non dimostra la compatibilità ABI. I casi di integrazione SDK coprono ricevitori statici generici, handle e tipi annidati tramite completamento e hover. Gli snapshot opzionali `GetLastJitDiagnostics` appartengono all'API host C++ e non sono esposti dal protocollo wire LSP/DAP corrente.

Usa `vscode.l10n.t` per i messaggi UI a runtime. La [guida condivisa alla localizzazione](../../../../../../../../Resources/Docs/Developer/it-IT/editors.md#vscode-localization) descrive i sorgenti di traduzione e i file generati. Preserva gli ID dei messaggi, gli indici degli argomenti e i riferimenti del manifesto.

Usa Node.js 22.18.0+ e VS Code desktop 1.106.0+. Esegui i comandi seguenti dalla directory di questo modulo. I test unitari verificano configurazione e risorse UI; i test di integrazione richiedono Electron/VS Code desktop e il Runtime corrente. Le fixture del protocollo di dominio non eseguono codice VM. Verifica `package:contents` e le licenze del VSIX; l'accettazione nativa, gli host remoti e i domini applicativi reali richiedono report separati.

```sh
npm ci
npm run typecheck
npm run build
npm run test:unit
npm run test:integration
npm run package
npm run package:contents
```

Esegui le suite desktop Extension Host una alla volta. Finestre di test VS Code simultanee possono contendersi il focus dell'editor usato dai casi di accettazione del completamento, undo e Invio.

I test nativi argv concedono 180 secondi per chiamata CLI ed evitano macro host inutilizzate, mantenendo l'inoltro degli argomenti indipendente dalla compilazione GUI completa a freddo. La configurazione delle macro resta coperta da test dedicati di configurazione/protocollo; la compilazione GUI reale ha i propri gate di accettazione. Questi budget di test non modificano le scadenze LSP o di debug. Normalizza i percorsi delle fixture JIT prima di confrontare gli argomenti effettivi del processo.

[Standard](../../../../../../../../Resources/Docs/Standards/it-IT/GENERAL.md)

## Integrazione host e protocollo di dominio

C++, UE e altri host devono fornire un endpoint DAP TCP compatibile e binding reali. L'esempio di embedding `RunDapTcp` usa `VeroScriptDapTcp::Run` con `Stdio.LiveBindings`. L'host possiede la durata dei binding, i thread di esecuzione e la durata del listener dopo la disconnessione. Il plugin esegue il debug della VM degli script; il codice nativo usa il proprio debugger corrispondente. È supportato l'avvio di una nuova sessione script in un host in esecuzione; il collegamento a un dominio richiede un bridge preparato dall'host; una VM JIT già in esecuzione non può essere rilevata. Configura metadati `bindingCatalogPaths` corrispondenti per la modifica e mantieni import, macro e versioni della libreria standard coerenti con l'host. I metadati non registrano callback host eseguibili nel Runtime locale. Il comando lascia le opzioni di compilazione all'host; sovrascrivile esplicitamente in `launch.json` quando necessario. Salva autonomamente le dipendenze solo-host al di fuori degli ambiti sorgente/import configurati. Gli indirizzi di connessione si risolvono sull'extension host, incluse le sessioni remote.

L'host deve fornire `IVeroScriptLiveDebugDomain` e dichiarare `veroscriptSupportsDomainAttach: true` in initialize. Dichiarazioni mancanti o false interrompono il collegamento senza ricorrere alla modalità programma; la scadenza iniziale di connessione/inizializzazione è di 10 secondi. L'output registra identità di host/dominio e revisioni opache di sorgenti/binding; il confronto automatico dei sorgenti e la sincronizzazione LSP non sono forniti. La modifica delle variabili segue `veroscriptCanSetVariable` e le richieste di pausa/modifica non supportate falliscono esplicitamente. La disconnessione invia `terminateDebuggee: false` e la perdita di connessione termina la sessione senza riconnessione automatica. L'host possiede annullamento, cicli di vita e scheduling dei safe-point, prepara il bridge prima dell'esecuzione e serializza le chiamate sottoposte a debug per il singolo contesto attivo corrente. L'integrazione effettiva con host UE richiede una validazione separata.

I flag dell'host controllano anche stepping, valutazione di espressioni e breakpoint condizionali; i flag omessi indicano funzionalità non supportate. Il plugin aggiorna le capacità VS Code corrispondenti ove disponibili e rifiuta esplicitamente le richieste non supportate. I breakpoint ordinari restano disponibili. Stop/disconnect preserva comunque la proprietà host dell'annullamento, anche quando l'host segnala `veroscriptCanTerminate`. Gli eventi `terminated` dell'host consentono comunque l'handshake finale `disconnect` dell'editor con `terminateDebuggee: false`. Le operazioni in sospeso falliscono una sola volta, le risposte tardive e gli eventi di terminazione duplicati vengono ignorati e un trasporto chiuso conferma localmente il disconnect finale.

[DAP](../../../../../../../../VeroScriptTooling/Resources/Docs/Developer/it-IT/workspace-and-debug.md)

## Contratto di ispezione della memoria

Mantieni i campi DAP `memoryReference` e `veroMemory` come stringhe decimali opache, inclusi valori oltre l'intervallo di interi sicuri di JavaScript. I figli di ispezione in Variables sono in sola lettura e usano handle legati allo stop corrente. Inoltra le capacità dell'host; non dedurre il supporto per `readMemory`/`writeMemory` dai metadati. I test di integrazione coprono modifica/run/check/debug nativi della memoria e inoltro dei metadati di dominio; le fixture di dominio non validano una VM host reale.

## Scheduling del client e DAP bidirezionale

Le raffiche di eventi dell'editor condividono un'unica riconciliazione dello stato più recente del documento. Gli eventi che arrivano durante la riconciliazione e le richieste esplicite di riavvio rimangono in sospeso per il passaggio successivo, anche dopo un passaggio fallito. Il DAP di dominio aggiunge eventi locali e rinumera i messaggi in uscita; le risposte a richieste inverse devono rimappare `request_seq` alla sequenza originale dell'host, incluse le risposte fuori ordine. Le fixture di protocollo verificano questa mappatura senza eseguire avvii di terminale o sessioni di debug figlie.

## Integrazione nativa dei sorgenti di modulo

`ModuleSources` applica i convertitori URI al confine del language client e chiama il `moduleSourceMethod` annunciato. Gli URI dell'editor mantengono l'URI wire originale, la durata del server e l'impronta di compilazione; viene rinviato solo l'URI originale. Le viste in sola lettura non diventano mai overlay sorgente o target di modifica scrivibili. Rifiuta snapshot mancanti, ritirati, annullati o modificati, incluse le modifiche avvenute durante l'attesa di una risposta. Simboli e diagnostica del modulo restano presso il client proprietario. I riavvii automatici creano una nuova durata sorgente anche quando l'oggetto client e l'impronta di compilazione rimangono invariati.

Imposta `VEROSCRIPT_TEST_MODULE_LSP` sull'eseguibile assoluto `VeroScriptModuleEnvironmentToolingTests` per la fixture nativa ad ambiente fisso. Imposta `VEROSCRIPT_TEST_READER_PROJECT` sul percorso assoluto di un progetto Reader preparato per verificare diagnostica GUI e navigazione alla definizione rispetto al Runtime candidato selezionato e ai pacchetti installati. Le fixture non impostate vengono saltate.

Il language server del Runtime scopre gli ambienti di pacchetti installati. Il client passa solo la propria cartella workspace o un elenco vuoto esplicito per un file fuori dal workspace. Annuncia `experimental.veroscriptModuleEnvironment.dynamicModuleSources` e inoltra gli eventi dei file di input dei pacchetti ai server che accettano tale capacità. Le risposte per i sorgenti dinamici vengono confrontate rispetto a URI, progetto, generazione e impronta di compilazione. Una modifica a `veroscript.lsp.environmentPath` reinizializza il client interessato affinché la directory selezionata abbia effetto. `sourceReference` DAP continua attraverso la gestione standard di VS Code.

Il signature help nativo possiede la corrispondenza dei nomi delle annotazioni, la grafia canonica e il parsing dei parametri, incluse etichette multilinea, generici annidati e letterali contenenti virgole. Inoltra i suoi risultati tramite l'SDK. I test di integrazione modificano la policy `caseSensitive` dello stesso catalogo di binding senza sostituire il client e applicano le modifiche `source.organizeImports` tramite VS Code verificando intervalli esatti, conservazione CRLF e idempotenza.

## Presentazione delle variabili e tipi numerici esatti

Preserva il `presentationHint` completo di ogni variabile DAP, in particolare `attributes: ["readOnly"]`, attraverso l'SDK e il bridge di dominio. `supportsSetVariable` e `veroscriptCanSetVariable` descrivono le operazioni di sessione; non rendono scrivibile ogni variabile. I controlli nativi restano autorevoli. I casi di regressione coprono figli immutabili di `variant`, payload annidati, figli di watch e variabili locali ordinarie modificabili, più l'inoltro degli hint con entrambi i valori della capacità di modifica del dominio.

I tipi numerici esatti mantengono nomi nativi e valori testuali. I test contestuali TextMate coprono `std::bigint`, `std::rational` e `std::numeric::rounding_mode` senza riservare i loro nomi foglia come parole chiave. I casi di test nuovi o modificati restano non verificati finché non vengono eseguiti il type-checking e i gate reali Extension Host/VSIX con strumenti corrispondenti; report precedenti non validano sorgenti nativi più recenti.

## API strumenti per estensioni aggiuntive

`Public/api.d.ts` definisce l'API strumenti 1. `getToolchain(scopeUri, sourceFile?)` risolve lo stesso Runtime, i flag del compilatore, l'ambiente, il backend/argomenti di esecuzione e gli ambiti sorgente dell'estensione di base. Il file sorgente opzionale espande le variabili file mentre l'URI di ambito seleziona le impostazioni del workspace. La risoluzione può sondare la versione della CLI, quindi invocala solo per l'esecuzione esplicita. `compileArguments` non contiene comando, ingresso o backend di esecuzione; i client accodano il proprio contratto di comando. Check/compile GUI forzano VM e omettono moduli JIT. Mantieni le dichiarazioni `Public` nello staging VSIX; preserva le esportazioni esistenti `ready`/`snapshot` usate dai test di regressione. Valida questa API in un reale Extension Host e VSIX installato usando il Runtime corrispondente; l'esecuzione GUI nativa ha i propri gate di accettazione.

L'implementazione dell'interprete risiede nel modulo separato BytecodeVm. Preserva il Runtime impacchettato completo, inclusa `Vm/`, nelle fixture editor ricollocate. L'avvio nativo di LSP/DAP fornisce la propria factory predefinita; questo editor non aggiunge un nuovo campo wire né deduce una factory host personalizzata. I casi di regressione SDK coprono hover/completamento/firme/definizioni per catture di funzioni inferite, intervalli UTF-16 e hover su ricevitore live dopo una modifica incompleta.

Quando ricolloci la fixture nativa dei moduli, imposta anche `VEROSCRIPT_TEST_VM_BACKEND` sul percorso assoluto del modulo VM nativo corrispondente nella directory `Vm/` del Runtime. Ciò sovrascrive il percorso VM di build della fixture; i normali programmi Runtime LSP/DAP mantengono la propria factory predefinita nativa.

Rigenera le icone dei file con il [generatore di icone condiviso](../../../../../../../../Resources/Assets/icons/README.md#regeneration). Le build copiano il [PNG prodotto condiviso da 256px](../../../../../../../../Resources/Assets/icons/veroscript-icon-256.png) nell'icona di visualizzazione dell'estensione.

Usa il publisher dichiarato in `package.json`; la dipendenza GUI deve corrispondere all'identità dell'estensione di base. Distribuisci il README radice come pagina Details dell'estensione, senza link a file del repository esclusi. Solo `extension/readme.md` è esente dal filtro della documentazione del pacchetto funzionale. La pubblicazione sul Marketplace richiede l'accesso a quel publisher registrato e il completamento dei gate di accettazione; una modifica al manifesto non registra il publisher.

<!-- docs-navigation -->

---

[Documentazione per sviluppatori](../../../../../../../../Resources/Docs/Developer/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
