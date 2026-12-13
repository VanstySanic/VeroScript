# Estensioni di compilazione degli script

Le estensioni di compilazione sono normali moduli VeroScript che utilizzano `std::compiler` per registrare documentazione delle annotazioni e processori. Il Core le carica prima dell'elaborazione dei sorgenti applicativi. L'esecuzione a runtime utilizza il bytecode applicativo generato.

## Caricamento e registrazione

Posiziona un'importazione letterale dell'estensione all'inizio del file di ingresso applicativo, dopo eventuali commenti, spazi bianchi, BOM o precedenti importazioni del compilatore:

```vs
import compiler "builder.vs";
```

Un `import` ordinario fornisce codice helper; `import compiler` esegue la registrazione ed esprime le dipendenze di registrazione. I cicli vengono rifiutati. I moduli applicativi successivi possono utilizzare solo estensioni già caricate dal punto di ingresso o dalla configurazione host. Le estensioni non possono fare affidamento sulla propria sintassi non ancora registrata.

Gli host forniscono `FCompileOptions::ScriptCompileExtensions.Roots` (`Path` e `RegistrationEntry` opzionale). Il caricatore, la Sessione C++ e Codegen condividono questa configurazione. `bAllowSourceImports=false` disabilita l'attivazione da sorgente mantenendo le radici configurate. Overlay sorgente, percorsi di importazione e radici della libreria standard usano il caricatore esistente.

Un'estensione importa `compiler.vs` ed esporta il proprio punto di ingresso di registrazione radice:

```vs
import "compiler.vs";
export void register_extension(std::compiler::registration reg) {}
```

Una factory di processore non accetta argomenti e restituisce `fn(std::compiler::context,std::compiler::output)->void`. Ogni task di compilazione crea uno stato VM nuovo, registra una volta e crea le proprie factory una volta. I callback mantengono il proprio stato di task attraverso le fasi. I processori nativi e script condividono i controlli di ordinamento e conflitto. La sola registrazione della documentazione non ha alcun comportamento eseguibile.

## Servizi e ownership

Il contesto espone fase, evento, modulo, dichiarazioni, tipi, parametri, valori predefiniti, modificatori, generici, annotazioni, commenti e intervalli sorgente. L'output supporta `add_declaration`, `edit_source`, `replace_declaration`, `complete_body`, `replace_body`, `set_metadata`, `report_diagnostic` e `submit_operation`. L'operazione completa trasporta metadati figli e mappature di origine. Viene comunque sottoposta ai controlli core di permessi, snapshot, conflitti e semantica.

Registrazione, accesso ai servizi di contesto e output sono validi solo durante le rispettive chiamate. I valori di sola lettura di proprietà possono essere trattenuti; scope obsoleti non possono modificare batch successivi. Gli intervalli di byte UTF-8 non possono spezzare i caratteri. I generici vengono elaborati una volta al momento della dichiarazione, poi sostituiti normalmente. Implementazioni utente, override virtuali e corpi predefiniti seguono la pipeline comune.

Inizializzazione, registrazione, factory e callback condividono un budget totale di istruzioni/tempo e il controllo di cancellazione. Le VM di compilazione vietano console, accesso diretto a file/ambiente, task, cambio di directory, indirizzi nativi e orologi. Gli host forniscono esplicitamente eventuali binding nativi aggiuntivi; il non determinismo non dichiarato disabilita il riutilizzo dei risultati preparati. Questa non è una sandbox completa per codice nativo non attendibile.

La configurazione e `read_dependency` restituiscono valori di sola lettura di proprietà. I percorsi delle risorse sono relativi alla radice dell'estensione attiva. Sorgenti, byte del pacchetto, configurazione, contratti di servizio e dipendenze presenti o mancanti entrano nella validazione della cache.

## Pacchetti e integrazione

`CompileScriptCompileExtensionSource` compila un'estensione senza eseguire la registrazione. Crea un pacchetto Libreria e copia `CompileExtensionManifest` nelle opzioni del pacchetto. Il caricamento valida il punto di ingresso, la versione, il fingerprint del servizio, i binding e le dipendenze prima dell'inizializzazione. I pacchetti applicativi con generici aperti rieseguono le operazioni generate senza eseguire l'estensione produttrice.

Gli host C++ usano le opzioni `ScriptCompileExtensions`; C usa `vs_interop_session_set_script_compile_options`; C# usa `SetScriptCompileExtensions` e Python `set_script_compile_extensions`. Le modifiche alla configurazione della sessione richiedono una sessione inattiva sul thread creatore. La CLI supporta `--compiler-extension`, `--compiler-config`, `--no-compiler-imports`, `--compiler-instructions`, `--compiler-timeout` e `compiler-package source.vs output.vslib`.

Strumenti e AOT da sorgente condividono il programma preparato del Core; l'output standalone non conserva la VM del processore. Il JIT esegue il programma applicativo, mentre le estensioni di compilazione usano sempre la VM. Le cache preparate rivalidano la configurazione di elaborazione e le dipendenze oltre alla chiave sorgente/importazione propria dell'host.

Per il bootstrap solo da sorgente con evidenza completa delle letture sorgente e delle importazioni risolte, la corrispondenza della cache può ignorare il contenuto degli overlay che il bootstrap non ha letto. Il riutilizzo verifica comunque i sorgenti effettivamente letti e risolve nuovamente le importazioni registrate. Se l'evidenza è incompleta o il bootstrap ha dipendenze binarie, tutti i contenuti degli overlay devono corrispondere. Un hit addebita comunque il lavoro di bootstrap al budget corrente di valutazione delle costanti.

Esempi: [builder.vs](../../../Examples/ScriptCompileExtensions/builder.vs), [main.vs](../../../Examples/ScriptCompileExtensions/main.vs).

<!-- docs-navigation -->

---

[Documentazione sviluppatori](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/it-IT/index.md)

Lingua: [en-US](../en-US/script-compile-extensions.md) · [de-DE](../de-DE/script-compile-extensions.md) · [es-ES](../es-ES/script-compile-extensions.md) · [fr-FR](../fr-FR/script-compile-extensions.md) · [it-IT](script-compile-extensions.md) · [ja-JP](../ja-JP/script-compile-extensions.md) · [ko-KR](../ko-KR/script-compile-extensions.md) · [pt-BR](../pt-BR/script-compile-extensions.md) · [ru-RU](../ru-RU/script-compile-extensions.md) · [zh-CN](../zh-CN/script-compile-extensions.md) · [zh-TW](../zh-TW/script-compile-extensions.md)
