# VeroScript GUI per IDE JetBrains

## Installazione e configurazione

Installa prima **VeroScript**, poi un plugin **VeroScript GUI** compatibile. Usa **Settings → Plugins → Install Plugin from Disk** e riavvia quando richiesto. Per le build IDE supportate e la configurazione del Runtime, consulta la guida del plugin di base di seguito.

Seleziona un Runtime VeroScript corrispondente in **Languages & Frameworks → VeroScript** seguendo la
[guida del plugin di base](../../../../../VeroScriptJetBrains/Resources/Docs/User/it-IT/index.md).
Installa e abilita `vs-gui` nel progetto. Per l'esecuzione e l'anteprima, installa e abilita anche
i pacchetti backend compatibili richiesti dall'applicazione. I plugin IDE non installano questi
pacchetti. L'evidenziazione locale di markup e stili e i suggerimenti integrati funzionano senza Runtime.

## Modifica di markup e stili

I suggerimenti integrati coprono tutti i 53 controlli GUI integrati — inclusi `ListView`,
`TreeView`, `TableView`, `TableGroupHeader`, `ComboBox`, `TabView`, `Menu`,
`Dialog`, `ImagePreview`, `FormField`, `DatePicker`, `TimePicker`, `ColorPicker`,
`RichText`, `ToolBar`, `StatusBar`, `DockPanel` e `DockWorkspace` — con proprietà ereditate
di selezione/popup, eventi personalizzati e proprietà di stile. Configura i dati degli elementi e
la virtualizzazione tramite l'API script GUI. Usa una versione compatibile di `vs-gui` che fornisca
questi controlli.

`.vswml` utilizza la sintassi GUI nativa; `.vswcss` è il linguaggio di stile GUI. Non si tratta di
HTML o CSS senza restrizioni. `bind:` e `on:` non richiedono alcuna dichiarazione `xmlns`.
Il completamento offre controlli integrati, proprietà ereditate, binding dei getter, eventi,
proprietà di stile e pseudo-stati supportati. Rispetta maiuscole/minuscole e le impostazioni di
selezione del primo elemento di Rider. I valori `src` delle direttive supportano navigazione soft
nel filesystem e completamento dei percorsi. I percorsi relativi usano il file dichiarante; i
percorsi riconosciuti come assoluti dal sistema operativo in uso utilizzano la sua radice del
filesystem. I separatori seguono tale sistema operativo; i caratteri letterali nei nomi di file
come `?` restano intatti. Identità di risorse host opache e percorsi con spazi circostanti
rimossi dall'SDK o escape di entità (`&...;`) non vengono trattati come percorsi locali. I
riferimenti per percorsi semplici partecipano alle rinomine di file/cartelle in Rider; i nomi
inseriti ricevono l'escape per il markup.

Accetta un attributo con `=` o una proprietà di stile con `:` per inserirne il valore senza
duplicare la punteggiatura esistente. I valori esistenti vengono preservati. Tab sostituisce il
nome completo, inclusi nomi con trattino e prefissi `bind:`/`on:`.

I corpi inline `<script>` e `<style>` dispongono di evidenziazione lessicale, incluso CDATA.
Per la normale modifica semantica VS, inserisci il codice in un file `.vs` esterno e fai
riferimento ad esso tramite `<script src="logic.vs" type="App::Logic" />`. Gli script esterni
mantengono le funzionalità LSP del plugin di base. La risoluzione delle API GUI e il debug
dipendono dagli strumenti nativi e dall'host configurati; il componente aggiuntivo non genera
binding eseguibili per LSP/DAP. La semantica inline di script/binding, gli schemi di widget
personalizzati, la formattazione e la diagnostica automatica del compilatore non sono implementati
da questa estensione. Esegui **Check GUI** per la validazione nativa.

Quando il Runtime supporta i pacchetti di progetto e `vs-gui` è installato e abilitato, Rider
invia le modifiche `.vswml` non salvate al language server che analizza i file `.vs` importatori.
Ciò aggiorna l'analisi degli script prima del salvataggio. La modifica locale del markup resta
disponibile con Runtime precedenti.

Esempio `page.vswml`:

```xml
<Stack Width="100%" Height="100%">
	<style src="page.vswcss" />
	<Text Text="Hello, VeroScript GUI!" />
</Stack>
```

Esempio `page.vswcss`:

```css
:root {
    padding: 16px;
    gap: 12px;
    color: #edf4fc;
    background-color: #101927;
    font-size: 18px;
}
```

Consulta la [guida al framework](../../../../../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/User/it-IT/Reference/Framework.md)
nativa e [Showcase](../../../../../../../../Modules/Multimedia/VeroScriptGui/Resources/Examples/Showcase/page.vswml).
I controlli personalizzati sconosciuti non vengono contrassegnati come non validi semplicemente
perché assenti dal catalogo di completamento integrato.

## Verifica, anteprima e compilazione (bake)

Fai clic destro su un ingresso locale `.vswml`, `.vs` o `.vsapp` e apri **VeroScript GUI**.
`.vswcss` viene verificato tramite il proprio ingresso markup proprietario, non eseguito direttamente.

| Task | Comportamento |
| --- | --- |
| Check GUI | Chiama `gui-check`; verifica/compila senza chiamare l'ingresso applicativo né aprire una finestra di anteprima. |
| Preview GUI | Chiama `gui-preview`; esegue l'ingresso in una finestra nativa separata. Interrompi da Rider o chiudi la finestra. |
| Configure GUI Application Baking | Apre una configurazione di compilazione. Verifica l'output `.vsapp` e gli asset, quindi usa Run per chiamare `gui-compile`. |

La verifica o la compilazione (bake) dei sorgenti può eseguire processori di compilazione basati su
script. Usa un Runtime completo corrispondente con la sua VM e abilita il pacchetto `vs-gui`
installato nel progetto. Questi task non richiedono un provider JIT di esecuzione.

Il selettore di esecuzione può creare una configurazione **VeroScript GUI**. Le configurazioni
prodotte dal contesto sono offerte per `.vswml`; il normale Run/Debug `.vs` rimane gestito dal
plugin di base. I task GUI forniscono attualmente **Run**, non un avvio DAP consapevole della GUI.
Per un dominio di debug preparato dall'host, usa il flusso di attach documentato del plugin di base.
L'anteprima è esplicita e non esiste un designer incorporato nell'editor; il Runtime corrispondente
supporta snapshot di ispezione in sola lettura `gui-preview --inspect` e l'hot reload dei file
`.vswcss` esterni senza ricompilazione degli script.

## Dettagli di configurazione

- Le azioni contestuali ereditano il modello di configurazione GUI e azzerano le opzioni che non
  si applicano al task/ingresso scelto. Un output di baking personalizzato applicabile viene conservato.
- Runtime, lingua e opzioni del compilatore del progetto vengono ereditati. Il JSON del compilatore
  specifico dell'esecuzione non modifica le impostazioni di modifica. I percorsi ereditati mantengono
  la loro origine nel progetto; gli override relativi di esecuzione usano la directory di lavoro.
- Gli ingressi contestuali usano `$PROJECT_DIR$`. Lascia vuota la directory di lavoro per usare la
  radice del progetto. I riferimenti a file relativi all'interno di ML/CSS usano il sorgente dichiarante.
- **Package environment** seleziona `--path`. Campi backend vuoti omettono l'override ed ereditano
  i valori predefiniti di Runtime/pacchetto. `auto` delega la selezione del provider all'host nativo;
  `none` disabilita il servizio. Disabilitare un servizio di anteprima obbligatorio segnala un errore.
  Un valore backend esplicitamente vuoto memorizzato nell'ambiente nativo significa `none`, a
  differenza di un campo vuoto qui. Installa e abilita i pacchetti backend compatibili richiesti
  nell'ambiente di progetto selezionato.
- La factory standard `Context` effettua il fallback a `rmlui` solo quando costruttore, invocazione
  e valori predefiniti della factory non forniscono alcuna scelta GUI. `auto` e `none` espliciti
  vengono preservati. Questi sei campi backend coprono i servizi GUI; le opzioni di esecuzione
  VM/JIT sono separate.
- Check e Bake usano l'esecuzione VM; Preview mantiene i valori predefiniti di esecuzione nativi.
- I percorsi di ingresso memorizzati normalizzano solo i separatori nativi; i backslash nei nomi di
  file POSIX rimangono letterali.
- Gli argomenti di anteprima seguono `--`. Il limite opzionale positivo `int64` di frame vale solo
  per `.vswml`; vuoto o `0` significa illimitato. Gli script e gli artefatti `.vsapp` gestiscono
  autonomamente i propri cicli di esecuzione.
- Il baking accetta `.vswml` o `.vs`, un output terminante in `.vsapp`, un nome opzionale e un array
  JSON di asset come `["assets/logo.png"]`. L'output non può sovrascrivere l'ingresso o un asset
  elencato. L'output predefinito della configurazione è sotto `.tmp/gui/`; modificalo per un
  artefatto persistente. Un nome di pacchetto esplicito inizia con una lettera ASCII e ha al massimo
  255 caratteri tra `A–Z`, `a–z`, `0–9`, `.`, `_` o `-`.
- L'ambiente è un oggetto JSON di valori stringa. L'ereditarietà dell'ambiente padre è configurabile.
  Gli errori sorgente nativi forniscono link alla riga quando il file esiste localmente. I comandi
  Runtime non supportati e gli errori dei provider rimangono visibili nella console.

Con l'ereditarietà dell'ambiente padre disabilitata su Linux o macOS, imposta una variabile assoluta `XDG_CACHE_HOME` o `HOME` nell'ambiente della configurazione se il Runtime richiede una directory cache per i pacchetti.

<!-- docs-navigation -->

---

[Documentazione utente](../../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
