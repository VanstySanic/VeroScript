# Localizzazione delle diagnostiche

Questa pagina tratta la lingua delle diagnostiche e l'interfaccia utente degli strumenti host. I cataloghi caricati selezionano il testo visualizzato senza modificare la semantica degli script. Il testo applicativo utilizza l'[API std::i18n](standard-library/i18n.md) separata; modificare un contesto applicativo non cambia la lingua delle diagnostiche del processo.

La selezione della lingua si applica alle diagnostiche presenti nei cataloghi caricati. La guida della CLI e alcuni messaggi di validazione degli argomenti rimangono attualmente in inglese; i messaggi assenti dai cataloghi mantengono il loro testo originale.

## Politica di supporto

I pacchetti standard includono i cataloghi diagnostici pubblicati del progetto. Le lingue disponibili per la tua applicazione dipendono dai cataloghi effettivamente caricati; usa `GetAvailableLanguageTags` (o l'API SDK corrispondente) per ispezionarli. Una directory di cultura aggiuntiva valida può fornire un'altra lingua. Distribuisci tale directory con la tua applicazione o carica esplicitamente la sua radice del catalogo.

Le applicazioni devono utilizzare tag BCP 47 canonici come `en-US`, `zh-CN` e `zh-TW`. Il runtime normalizza anche forme comuni del sistema operativo come `ja_JP.UTF-8`, tag con un `@modifier` e `C`/`POSIX`; la forma risolta utilizza trattini, lingua in minuscolo, script con iniziale maiuscola e sottotag di regione alfabetici in maiuscolo.

La normalizzazione rimuove gli spazi bianchi circostanti e i suffissi di codifica e modificatore prima di risolvere `C`/`POSIX` in `en-US`; ciò copre anche `C.UTF-8` e `POSIX.UTF-8@modifier`.

## Corrispondenza e fallback

La risoluzione della lingua procede come segue:

1. corrispondenza esatta con un tag canonico già caricato;
2. rimozione ripetuta dell'ultimo sottotag e tentativo con i tag padre;
3. scelta di un candidato deterministico dalla stessa lingua primaria;
4. se non esiste alcun candidato, un'API di selezione esplicita segnala errore, mentre l'inizializzazione esegue il fallback su `en-US`.

Lo script del cinese viene preservato: `zh-Hant-HK` può corrispondere a `zh-TW` e `zh-Hans` può corrispondere a `zh-CN`. Un sottotag esplicito `Hans` o `Hant` ha priorità sull'inferenza della regione; i sottotag di estensione e uso privato non selezionano lo script. Con i cataloghi predefiniti, `zh-Hans-TW` corrisponde a `zh-CN` e `zh-Hant-CN` corrisponde a `zh-TW`. Una richiesta per cinese semplificato o cinese tradizionale non viene mai abbinata silenziosamente allo script opposto. Quando manca un file tradotto o una chiave di messaggio, il runtime esegue il fallback sul corrispondente testo `en-US` purché la baseline inglese contenga tale voce.

Dopo che `TrySetLanguageFromTag` ha esito positivo, la lingua attiva è il tag canonico che ha effettivamente corrisposto. Una selezione fallita lascia invariata la lingua corrente. `GetAvailableLanguageTags` restituisce le lingue attualmente caricate dai cataloghi.

Una diagnostica assente dalla baseline inglese mantiene il suo testo originale. Caricare un catalogo tradotto non traduce l'output degli script né stringhe applicative arbitrarie.

## Selezione della lingua

La CLI usa `--lang`; la variabile d'ambiente è `VERO_LANG`:

```powershell
veroscript --lang zh-CN --check script.vs
$env:VERO_LANG = "en-US"
veroscript --check script.vs
```

La CLI inizializza l'ambiente e i cataloghi prima di analizzare gli argomenti della riga di comando, quindi `--lang` ha precedenza su `VERO_LANG`. `VERO_LANG` ha precedenza sulla lingua del sistema operativo; se uno dei due valori non può essere risolto, l'inizializzazione usa `en-US`. Un `--lang` esplicitamente non supportato viene segnalato come errore di argomento.

Per una sessione del server del linguaggio gestita da un editor, imposta la preferenza BCP 47 in
`initialize.locale` prima di aprire i documenti. `workspace/didChangeConfiguration`
può modificare le impostazioni di analisi, ma la preferenza della lingua deve essere applicata
alla successiva inizializzazione in modo che ogni documento aperto parta con lo stesso catalogo.
`veroscript-lsp` utilizza gli stessi cataloghi `tooling.json` e del compilatore della CLI;
i client devono utilizzare gli ID delle diagnostiche anziché i messaggi tradotti per la propria logica.
Le diagnostiche di dichiarazione del parser, inclusi i vincoli di `static class` e
`static struct`, utilizzano gli stessi ID stabili e lo stesso percorso del catalogo. CLI e LSP
selezionano quindi lo stesso messaggio localizzato per lo stesso errore sorgente.

## Layout delle directory

Una radice di localizzazione deve contenere una baseline `en-US` completa. Ogni altra directory immediata è una directory di cultura e il suo nome deve essere un tag BCP 47 canonico qualificato. VeroScript richiede attualmente un nome di cultura qualificato con trattino, quindi una directory `zh`, `ja` o non canonica come `zh_cn` viene rifiutata.

Il layout predefinito del catalogo è:

```text
localization/
  en-US/
    embedding.json
    host-binding.json
    interop.json
    i18n.json
    memory.json
    language.json
    runtime.json
    shared.json
    tooling.json
    lsp.json
    dap.json
  <culture>/
    embedding.json
    host-binding.json
    interop.json
    i18n.json
    memory.json
    language.json
    runtime.json
    shared.json
    tooling.json
    lsp.json
    dap.json
```

L'albero può aggiungere altre culture o suddividere i file JSON in sottodirectory mantenendo le stesse regole:

```text
localization/
  en-US/
    runtime.json
    tooling/compiler.json
  <culture>/
    runtime.json
    tooling/compiler.json
```

Il caricatore individua i file `.json` ricorsivamente e li unisce per percorso relativo. Per ogni cultura tradotta:

- ogni file tradotto deve avere lo stesso percorso sotto `en-US`;
- un file tradotto non può aggiungere un ID messaggio assente dalla controparte inglese;
- un file o una chiave tradotta mancante utilizza il testo inglese;
- i file all'interno di una stessa cultura non possono definire ID messaggio duplicati;
- una directory di cultura non può essere duplicata, vuota, non canonica o non qualificata.

Ogni file JSON deve essere un oggetto piatto UTF-8 le cui chiavi e i cui valori sono stringhe:

```json
{
	"diag.example": "Example message",
	"diag.with_argument": "Value: {0}"
}
```

Il testo può utilizzare da `{0}` a `{9}` per ricevere argomenti diagnostici. Il JSON deve essere un oggetto completo senza chiavi duplicate, escape non validi, UTF-8 non valido, contenuto finale extra o valori non stringa.

## Caricamento, sostituzione e unione

`VERO_LOCALIZATION_DIR` seleziona una radice di localizzazione completa. Impostala prima di avviare lo strumento o inizializzare l'SDK. Senza un albero esplicito valido, il runtime tenta le risorse pacchettizzate accanto all'eseguibile (`localization` e `../assets/localization`) prima delle risorse nella directory di lavoro. Per selezionare in modo affidabile i propri cataloghi, fornisci la variabile d'ambiente o chiama esplicitamente `LoadCatalogDirectory`. La scoperta automatica viene eseguita solo finché non è stato caricato alcun albero di cataloghi.

`LoadCatalogDirectory` valida e sostituisce l'intero albero di cataloghi a livello di processo; se il caricamento fallisce, l'albero precedentemente caricato rimane attivo. `MergeCatalogDirectory` richiede che il suo argomento sia un albero di cataloghi completo e valido, poi unisce ogni cultura nel set attivo: gli ID messaggio esistenti vengono preservati per impostazione predefinita e sostituiti solo quando la sovrascrittura è esplicitamente abilitata. Entrambe le operazioni usano lo stato di localizzazione thread-safe a livello di processo del core.

Una radice della libreria standard, una radice di pacchetto libreria o la directory adiacente a un file modulo può contenere una directory `localization/`. Il caricatore di moduli unisce questi alberi senza sovrascrivere gli ID esistenti, consentendo a una libreria di aggiungere i propri messaggi senza modificare inaspettatamente il testo dell'host. Gli overlay sorgente mantengono il proprio percorso logico di modulo, quindi i cataloghi adiacenti rimangono individuabili.

## Confini degli SDK

- Un host C++ utilizza direttamente l'API `VeroScript::Locale`; lo stato della lingua e dei cataloghi è a livello di processo nel core.
- Interop espone la stessa policy tramite `vs_interop_locale_set_language`, `vs_interop_locale_get_language`, `vs_interop_locale_get_available_languages`, `vs_interop_locale_load_catalog_directory` e `vs_interop_locale_merge_catalog_directory`.
- Una build WebAssembly/WASM incorpora l'intero albero `localization` di build-time nel proprio filesystem virtuale; `setLanguage` può selezionare solo le culture incluse in tale build, mentre `language` e `availableLanguages` riportano la lingua canonica corrente e i cataloghi disponibili.

Vedi [Strumento a riga di comando](../../../../../VeroScriptCli/Resources/Docs/User/it-IT/index.md) per opzioni CLI e variabili d'ambiente, [Integrazione host](../../../../../Extensions/Language/Cpp/Resources/Docs/User/it-IT/embedding.md) per host C++, [SDK Interop](../../../../../VeroScriptInterop/Resources/Docs/User/it-IT/index.md) per l'ABI C e [SDK WebAssembly/WASM](../../../../../Extensions/Platform/WebAssembly/Resources/Docs/User/it-IT/index.md) per il confine Web.

Gli strumenti autonomi Python Frontend, BindGen, Transpiler e AOT selezionano i messaggi `python_tools.*` indipendentemente dal runtime nativo. La loro opzione `--lang` ha precedenza su `VERO_LANG` e sulla locale di sistema. Normalizzano i tag del sistema operativo, preservano lo script del cinese e risolvono i cataloghi con corrispondenza esatta, padre e poi deterministica nella stessa lingua, con fallback sull'inglese. Ciò non modifica la lingua dell'SDK nativo a livello di processo. Vedi [Frontend Python](../../../../../Extensions/Language/Python/Resources/Docs/User/it-IT/frontend.md).


## Localizzazione mobile esplicita

L'AAR Android nativo e l'SDK ABI C iOS forniscono cataloghi localizzati e richiedono un caricamento esplicito. Copia l'intero albero in una directory reale di proprietà dell'app prima di eseguire gli script; i percorsi degli asset APK non sono directory del filesystem. Le risorse AAR Android si trovano in `veroscript/localization`; le risorse dell'SDK iOS si trovano in `assets/localization`. Android espone `VeroScriptEngine.loadCatalogDirectory(path)` e `setLanguage(tag)`; entrambi restituiscono un booleano di esito. L'ABI C iOS espone `vs_interop_locale_load_catalog_directory` e `vs_interop_locale_set_language`; rilascia i buffer di errore con `vs_interop_buffer_destroy`. Controlla ogni valore di ritorno.

Le applicazioni mobili C# installano prima le risorse con `VeroScriptMobileResources.InstallAsync`, quindi chiamano `VeroScriptRuntime.LoadCatalogDirectory` e impostano `VeroScriptRuntime.CurrentLanguage`. Python carica l'albero `veroscript/localization` adiacente durante l'importazione di `veroscript`; preserva tale albero nel pacchetto distribuito, quindi chiama `veroscript.set_language`. Vedi [Integrazione mobile C#](../../../../../Extensions/Language/CSharp/Resources/Docs/User/it-IT/mobile.md) e [Integrazione mobile Python](../../../../../Extensions/Language/Python/Resources/Docs/User/it-IT/mobile.md).

La selezione della lingua è a livello di processo, non per singolo engine. Una selezione fallita preserva la lingua corrente. L'output degli script rimane invariato. I messaggi assenti dai cataloghi mantengono il testo originale; anche gli errori di allocazione possono mantenere il testo inglese.

<!-- docs-navigation -->

---

[Documentazione utente](index.md) · [VeroScript](../../../../../Resources/Docs/User/it-IT/index.md)

Lingua: [en-US](../en-US/localization.md) · [de-DE](../de-DE/localization.md) · [es-ES](../es-ES/localization.md) · [fr-FR](../fr-FR/localization.md) · [it-IT](localization.md) · [ja-JP](../ja-JP/localization.md) · [ko-KR](../ko-KR/localization.md) · [pt-BR](../pt-BR/localization.md) · [ru-RU](../ru-RU/localization.md) · [zh-CN](../zh-CN/localization.md) · [zh-TW](../zh-TW/localization.md)
