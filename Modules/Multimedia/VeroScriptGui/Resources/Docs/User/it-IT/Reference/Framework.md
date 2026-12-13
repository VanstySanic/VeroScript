# Contratti del framework GUI

## Ambito

Il framework include alberi di widget nativi e script, ambiti di dichiarazione, generazione Schema, compilazione ML/CSS, factory tipizzate, binding/eventi, `Context`/`Application`, temi, animazione di presentazione di base, snapshot di frame i18n e preparazione offline (baking) delle applicazioni. Sono forniti controlli di base, di collezione e di navigazione, incluse le finestre di dialogo modali. Le estensioni opzionali per editor sono documentate separatamente.

Questo riferimento segue il codice sorgente attuale di Gui. Quando si utilizza un SDK installato, scegliere provider che corrispondano al contratto GUI e alla build di tale SDK.

## Compilazione degli script

Registrare i binding GUI nativi e configurare l’engine prima della compilazione. Il framework viene importato implicitamente. L’API nativa `VeroScript::Gui` e l’API script `VS::Gui` sono separate.

Una CLI abilitata per GUI configura automaticamente le dipendenze del framework script quando la compilazione ordinaria o `--check` richiede funzionalità GUI. I programmi GUI esistenti non richiedono flag aggiuntivi. I task espliciti `gui-*` e il metodo nativo `ConfigureGuiScriptEngine` mantengono l’importazione implicita del framework.

Una variabile, un campo o un parametro chiamato `Gui` da solo non importa il framework. I riferimenti a namespace, le annotazioni GUI, le macro e gli import che non possono essere ispezionati mantengono il comportamento di importazione richiesto o conservativo.

```cpp
@GuiWidget(Mark="frame")
export class Frame : public VS::Gui::Widget
{
public:
	Frame()
	{
		part = VS::Gui::Widget::Create();
		AddInternalChild(part);
	}
	@GuiMethod(Mark="advance")
	void Advance()
	{
		SetAmount(GetAmount() + 1);
	}
private:
	void OnAmountChanged()
	{
		part.SetGap(GetAmount());
	}

	@GuiProperty(Style, Mark="amount")
	std::attribute<double> Amount = std::attribute<double>(2);
	VS::Gui::Widget part;
};

void main()
{
	Frame frame = Frame::Create().Amount(4)[{
		VS::Gui::Widget::Create().Id("content")
	}];
}
```

GUI registra i nomi delle annotazioni per il confronto senza distinzione tra maiuscole e minuscole ASCII; il suo processore di compilazione riconosce anche i nomi dei parametri senza distinzioni di maiuscole/minuscole ASCII. I nomi delle annotazioni Core sono sensibili a maiuscole/minuscole per impostazione predefinita. La reflection tramite `find_arguments(name)` corrisponde comunque esattamente all’ortografia memorizzata del parametro, anche per le annotazioni GUI. I valori di Mark/Id, i tag/attributi ML e gli identificatori CSS restano sensibili a maiuscole/minuscole. Funzionano sia i nomi di dichiarazione originali sia i valori Mark opzionali. ML usa `id` e `class` minuscoli.

I builder mantengono configurazioni indipendenti e acquisiscono uno snapshot degli array di figli. La conversione crea un nuovo widget, applica il suo template, poi la configurazione del chiamante, quindi la sincronizzazione iniziale. I costruttori possono creare figli interni. La valutazione dei getter e gli hook di modifica vengono differiti fino al completamento della configurazione. Il contenuto esterno sostituisce solo i figli esterni.

Ogni tipo di widget dichiarante ha il proprio ambito di nomi interno. `elements.Find`/`Require` si risolvono all’interno di quell’ambito. Gli ambiti dei componenti annidati esistenti rimangono privati. Le pagine ordinarie detengono uno stato script interno separato e restituiscono il tipo radice effettivo del tag. `elements.Find("part")` restituisce `nullptr` quando non viene trovato alcun widget; `elements.Require("part")` asserisce che la ricerca abbia successo.

`AddInternalChildren(values)` aggiunge figli privati del componente in un unico batch, nell’ordine di input. Usarlo quando un componente crea più widget interni. `AddInternalChild` accoda un figlio e `PrependInternalChild` ne inserisce uno prima degli altri figli interni. La sostituzione del contenuto definito dall’utente con `SetChildren` preserva i figli interni. Eseguire modifiche strutturali al di fuori dei getter di proprietà.

## ML e CSS compilati

`page.vswml` può importare il tipo `Frame` mostrato sopra:

```xml
<Widget Layout="Vertical">
    <import src="frame.vs" />
    <style src="page.vswcss" />
    <script><![CDATA[
    public:
        double Counter = 3;
        @GuiMethod(Mark="read-amount")
        double ReadAmount() const { return Counter; }
        @GuiMethod void Increment() { Counter++; }
    ]]></script>
    <frame id="card" class="card"
           bind:amount="read-amount"
           on:pointer-down="Increment">
        <Widget id="extra" Height="20px" />
    </frame>
</Widget>
```

`page.vswcss`:

```css
:root { padding: 12px; gap: 8px; }
.card { amount: 5; }
.card:hover { background-color: #335577; }
```

Il binding ha precedenza sul valore `amount` dello stile. Gli elementi figli rimangono contenuto normale. L’evento modifica lo stato della pagina; un successivo aggiornamento GUI rivaluta il binding. `bind:` e `on:` sono prefissi integrati senza dichiarazioni `xmlns`. Le proprietà semplici accettano solo letterali fissi; le proprietà `Attribute` accettano anche getter con nome o binding `{ expression }`.

I gestori con nome usano `GuiMethod`; gli eventi delegati personalizzati usano `GuiEvent`. I gestori instradati nativi accettano nessun argomento, `Event`, un mittente compatibile oppure mittente più `Event`. Gli eventi personalizzati preservano i tipi di ritorno e dei parametri dichiarati. I blocchi evento inline usano `{ statements }`; attributi non riconosciuti e CSS non supportato vengono diagnosticati.

## Proprietà, aggiornamenti e ciclo di vita

Le sorgenti sono valori predefiniti del tipo, stili, valori/binding locali e una presentazione di animazione indipendente. `SetX` sostituisce un binding locale; `ClearX` rimuove la configurazione locale e mostra lo stile/valore predefinito corrente. Un `Getter` opzionale senza valore passa al livello successivo; le eccezioni fanno fallire l’aggiornamento.

I getter vengono valutati in round di sincronizzazione sicuri e memorizzati nella cache per round/revisione. Al di fuori di tali round, le proprietà associate restituiscono l’ultimo valore confermato. La ricorsione sulla stessa proprietà e la mutazione da un `Getter` falliscono. Gli hook di modifica personalizzati confermano la propria cache solo dopo il completamento riuscito.

L’inizializzazione esegue i figli prima dei genitori e si completa una volta per istanza; il montaggio esegue i genitori prima dei figli; lo smontaggio esegue i figli prima dei genitori. Le modifiche di stato dagli hook di montaggio si sincronizzano prima del layout; le modifiche dagli hook di layout si sincronizzano al successivo `Update`. Le notifiche di layout fallite o non recapitate rimangono in sospeso per un aggiornamento successivo; le notifiche riuscite non vengono ripetute senza un’altra modifica di layout. Le callback di layout possono leggere la geometria corrente completa, mentre input e rendering richiedono un aggiornamento riuscito.

`Context.Update` accetta secondi trascorsi in aumento monotonico. `Post` è thread-safe; le callback accettate e la loro pulizia vengono eseguite sul thread proprietario, in batch stabili. Il lavoro accodato da altro lavoro viene eseguito in un aggiornamento successivo. Le modifiche strutturali durante la valutazione o il ciclo di vita devono essere accodate tramite `Post`.

La chiusura rifiuta nuove operazioni anche se la pulizia del backend necessita di un nuovo tentativo. I riferimenti finali rilasciati su un altro thread vengono ritirati; chiamare la raccolta di `Context`/`Application`/adattatore sul thread creatore prima dello spegnimento dell’host.

`Application` converte le eccezioni di pulizia del provider in errori e conserva le risorse non completate e il proprio lease della pompa eventi. Un `Close` esplicito può essere ritentato; una pulizia fallita durante il rilascio finale viene ritentata tramite `CollectRetired` sul thread proprietario.

## Temi, animazioni e localizzazione

`Context.SetTheme` accetta CSS tipizzato; `ClearTheme` lo rimuove. I temi costituiscono il livello di stile più basso all’interno di ogni ambito di dichiarazione, inclusi gli ambiti privi di fogli di stile locali. Gli stili locali e i valori dei setter mantengono la precedenza. I candidati di stile non validi non pubblicano un round di stile parziale.

I metodi nativi `Animate`/`StopAnimation`/`GetPresentation` e quelli script `AnimateX`/`StopXAnimation`/`GetPresentedX` supportano `Width`, `Height`, `Padding`, `Gap`, `Opacity` e `Background`. Gli estremi di lunghezza devono condividere un’unità non `auto`. `AnimationOptions` fornisce `Duration`, `Delay`, `MaxStep`, `Easing` e `HoldEnd`. Il tempo parte al campionamento successivo; i widget scollegati vanno in pausa. Al completamento riappare la proprietà di base corrente a meno che non sia impostato `HoldEnd`. `GetX` continua a restituire la proprietà di base.

`Context.SetLocalization` allega un contesto i18n di Core. `GetLocalizationSnapshot` restituisce la vista immutabile acquisita una sola volta all’inizio del frame GUI. Le modifiche di lingua/provider diventano visibili al frame successivo. Le descrizioni testuali di Core e gli argomenti tipizzati vengono preservati; Gui non analizza la sintassi ICU né tratta le stringhe come chiavi di localizzazione.

## Factory e risorse

Importare una risorsa ML prima di caricarne la factory:

```cpp
import "page.vswml";
using namespace VS::Gui;

void main()
{
	auto factory = VS::Gui::LoadFactory<VS::Gui::Widget>("page.vswml");
	VS::Gui::Widget page = factory.Create();
}
```

`LoadFactory` convalida il tipo radice richiesto prima della costruzione. Una pagina può non avere contesto, avere un contesto esterno automatico oppure un contesto fornito obbligatorio. Queste modalità non possono essere combinate. I componenti usano se stessi come contesto. I contesti forniti sono attualmente incapsulati secondo il loro tipo statico esatto; eseguire l’upcast al tipo dichiarato prima di passare un oggetto derivato.

Un host può dichiarare contesti applicativi obbligatori e codec di valori in `FGuiCompilationConfiguration`. I parser di letterali/stili sono normali funzioni VS visibili da `string` al tipo di valore dichiarato; il profilo immutabile partecipa all’identità di compilazione.

I riferimenti del filesystem sono relativi al modulo ML/CSS/VS dichiarante. Le identità di risorsa opache di Core mantengono provider/modulo/gruppo/percorso e usano `ReadResource`. Non vengono mai normalizzate come percorsi del filesystem. Gli input mancanti partecipano al registro delle dipendenze di Core.

`BakeGuiApplication` produce un’immagine applicativa Core interna, conservando i metadati GUI. I consumer nativi di immagini usano `ReadPackage`, `RegisterGuiArtifactBindings` e `LoadPackage` di `Session` con quell’immagine. Il comando `gui-compile` usa inoltre il servizio Application per racchiuderla in un contenitore ZIP standard `.vsapp`; caricare tale contenitore tramite `FApplication`/`LoadApplication` di `Session`. Compilazione e caricamento del contenitore richiedono il supporto Application. Controllo e anteprima dei sorgenti rimangono disponibili senza quel servizio di contenitore.

`CompileGuiSource`/`CompileGuiFile` usano il compilatore completo senza eseguire gli inizializzatori utente né creare finestre o dispositivi. Per il caricamento diretto di immagini native, chiamare `RegisterGuiArtifactBindings` prima di `LoadPackage` di `Session`. Il manifest delle risorse conserva la risoluzione relativa al chiamante dopo la rimozione di sorgenti/debug; script e stili preparati (baked) non necessitano di file sorgente, mentre gli asset esterni richiedono comunque i propri provider.

La precedente API nativa `FMarkupProgram` resta supportata con profili nativi e `IMarkupScriptContext` opzionale. Usare il percorso del compilatore per tipi di componenti VS esportati, builder generati e Schema di proprietà/eventi personalizzati.

## Backend e input

`Application` accetta factory separate per Platform, Graphics e Gui. Un host con finestre esistenti usa `Context` direttamente. Una sorgente di eventi ha una sola pompa. `MakeRegisteredServiceFactories` può creare queste factory da provider nativi Core corrispondenti; il provider GUI restituisce `IBackendService`.

Il provider RmlUi conserva il proprio lease di servizio di proprietà di Core finché esiste un backend o una pulizia differita. L’host caricatore detiene Core. Le risorse del backend non chiudono mai il dispositivo o la destinazione presi in prestito.

`Visibility` e `HitTest` sono indipendenti. `Hidden` mantiene il layout e nasconde il proprio sottoalbero; `Collapsed` ha layout vuoto. L’input usa la stessa geometria confermata e lo stesso ordine del rendering. L’instradamento acquisisce uno snapshot del percorso antenati/listener; i listener scollegati o dismessi vengono saltati. I metodi di controllo degli eventi sono validi solo durante il dispatch; gli eventi conservati mantengono snapshot dell’input.

Le coordinate native usano unità GUI. `SetWindowMetrics` converte l’input della finestra tramite densità/`DisplayScale`; il disegno usa `DisplayScale`. Aggiornare le metriche dopo modifiche alle dimensioni in pixel o alla scala dello schermo. Non presumere che la densità coincida con la scala dell’interfaccia utente.

La convalida su Windows/Linux non certifica l’esecuzione su macOS, Android, iOS o browser. Tali target richiedono propri controlli di runtime, rendering, font/input e distribuzione.

## CLI e task host

Usare il Runtime corrispondente in un progetto con `vs-gui` abilitato. I comandi GUI disponibili sono `gui-check INPUT`, `gui-compile INPUT --output app.vsapp` e `gui-preview INPUT [--frames N] [--inspect] [-- SCRIPT_ARGS]`. Check e compile non eseguono inizializzatori né creano servizi UI. Un limite di frame è disponibile solo per il ciclo di anteprima ML generato; gli ingressi VS controllano il proprio ciclo di vita.

`--platform-backend`, `--graphics-backend` e `--gui-backend` precedono il comando/script e si applicano anche alle applicazioni script ordinarie. Le opzioni esplicite dello script sovrascrivono le scelte di invocazione/ambiente. Un’opzione vuota eredita; `auto` chiede alla factory di selezionare un provider disponibile; `none` disabilita un servizio. Disabilitare platform, GUI o graphics mentre il rendering è abilitato costituisce un errore. Gli host nativi senza una selezione predefinita per un servizio mantengono `sdl3`/`sdl3`/`rmlui` come fallback convenzionali. `--backend` mantiene il suo significato VM/JIT.

Collocare le opzioni dei backend GUI prima delle opzioni che caricano l’ambiente dei pacchetti; la CLI rifiuta una selezione di backend successiva dopo che tale ambiente è stato preparato.

Gli host di incorporamento usano `CreateCommandLineService`, conservando l’`Owner` di registrazione finché non scompaiono i descrittori presi in prestito. `SetEngineOptions`/`SetRuntimeServices` forniscono gli input di invocazione; `RegisterBindings`/`ConfigureEngine` preparano l’esecuzione ordinaria e `UseArtifact` installa il manifest delle risorse preparate. Evitare di memorizzare un ambiente che detiene questa registrazione di nuovo dentro il proprio stato.

Il modulo opzionale `VeroScriptGuiToolsModule` inoltra soltanto alla CLI host e ai servizi tipizzati di task GUI; non collega mai un altro Core. La sua query statica è `veroscript_gui_tools_query`. Una CLI con comandi GUI integrati detiene già quella registrazione.

Lo Schema distingue i delegati diretti dalle definizioni instradate native, dalle fasi e dalle azioni predefinite. `Style` non conferisce supporto all’animazione: le sei mappature di presentazione native portano identità di interpolazione, mentre le proprietà personalizzate non hanno interpolazione né mappatura di presentazione implicite.

Anche le scelte dei backend devono precedere le opzioni che caricano l’ambiente dei pacchetti. L’host le passa nella selezione dei provider dei pacchetti prima di pubblicare l’ambiente. Check/preview accettano input `.vsapp` GUI preparati oltre ai sorgenti. Un adattatore che incontra `HasHostRegistration` riutilizza la registrazione dei comandi dell’host.

Esempio sorgente condiviso: [main.vs](../../../../Examples/Framework/main.vs), [page.vswml](../../../../Examples/Framework/page.vswml), [page.vswcss](../../../../Examples/Framework/page.vswcss).

## Testo, font, immagini e disegno

Testo e font usano FreeType 2.13.3 e HarfBuzz 10.4.0. Il font latino regolare incorporato e non modificato Lato è disponibile come `Vero Sans`; sistemi di scrittura aggiuntivi richiedono font e face di fallback forniti dall’applicazione. `Context.LoadFont(source, family)` carica un face prima di aggiornare l’albero; l’overload a sei argomenti aggiunge peso, corsivo, fallback e indice del face nella collezione. I byte dei font restano di proprietà fino allo spegnimento dell’ultimo contesto RmlUi.

`Text` è UTF-8 letterale, mai interpretato come RML. Usare `Text="..."` o un binding di attributo stringa; il testo grezzo nel corpo ML e il markup inline misto rimangono non supportati. Famiglia/dimensione/peso/stile del font, colore/allineamento del testo, spazi bianchi, ellissi, altezza riga, spaziatura lettere, direzione e lingua si ereditano dal genitore se non configurati localmente. `Direction` imposta la direzione di base del paragrafo: `auto`/`ltr`/`rtl`. `auto` risolve il primo carattere forte di ciascun paragrafo, con LTR come fallback; `Language` seleziona solo lo shaping sensibile alla lingua. Il backend RmlUi risolve i run bidirezionali Unicode prima dello shaping e riordina ciascuna riga visualizzata. Il testo memorizzato rimane nel suo ordine UTF-8 logico originale; l’allineamento sinistra/destra mantiene il suo significato fisico.

<a id="image-resources"></a>

`Image` carica un’immagine di contenuto. `BackgroundImage` accetta `url(...)` e gradienti lineari/radiali/conici, inclusi i gradienti ripetuti. Le immagini relative si risolvono rispetto al loro sorgente VS/ML/CSS, inclusi i getter di attributi differiti. Gli host nativi configurano `FResourceReader` e opzionalmente `FImageDecoder`; i pixel decodificati usano sRGB RGBA8 con canale alfa non premoltiplicato. I formati supportati dipendono dal [servizio Image](../../../../../../VeroScriptImage/Resources/Docs/User/it-IT/index.md) selezionato; vedere [Stb](../../../../../../Backend/VeroScriptStb/Resources/Docs/User/it-IT/index.md) per `image/stb`. SVG e immagini animate richiedono un decodificatore/player host adeguato.

Il contenuto integrato immagine e testo precede i widget figli nel layout predefinito, nell’ordine immagine/testo/figli; modificare proprietà o ricostruire l’albero preserva questo ordine.

I getter `Image`, `BackgroundImage` e `MaskImage` restituiscono identità/URL risolti sia per valori letterali sia per valori associati, così l’inoltro a un altro modulo preserva l’origine della risorsa.

<a id="compositor-properties"></a>

`CornerRadius`, `ClipContent`, `Transform`, `Filter`, `BackdropFilter`, `MaskImage` e `BoxShadow` usano lo stesso percorso proprietà/binding/stile. Il backend selezionato determina le operazioni di composizione supportate e i limiti delle risorse; vedere [Composizione e risorse RmlUi](../../../../../../Backend/VeroScriptRmlUi/Resources/Docs/User/it-IT/index.md#composition-resources) per il provider RmlUi.

Sovrascrivere `OnPaint(PaintContext canvas)` per il disegno locale al contenuto dopo lo sfondo dell’elemento e prima dei suoi figli. `FillRect`, `DrawLine`, `DrawImage`, `PushClip`/`PopClip` e `GetWidth`/`GetHeight` sono disponibili in VS; l’`FPaintContext` nativo accetta inoltre mesh indicizzate e trasformazioni. I clip usano coordinate fisse del contenuto; le trasformazioni del canvas influenzano la geometria successiva. Il canvas scade al ritorno della callback e non può essere conservato né usato per mutare proprietà o albero GUI. Sono richiesti clip bilanciati. Le mesh GPU registrate vengono riutilizzate quando i comandi rimangono invariati.

Per asset portabili, usare `FGuiAssetOptions` con `BakeGuiApplication`, oppure ripetere `gui-compile main.vs --output app.vsapp --asset image.png --asset font.ttf`. I percorsi elencati si risolvono rispetto alla directory di lavoro del comando; i riferimenti dentro VS/ML/CSS rimangono relativi al modulo. Gli asset dinamici non elencati richiedono comunque il proprio provider host. L’installazione SDK include le note legali di FreeType, HarfBuzz, SheenBidi/Unicode, stb e Lato.

```cpp
@GuiWidget
export class CanvasView : public VS::Gui::Widget
{
protected:
	void OnPaint(VS::Gui::PaintContext canvas) override
	{
		canvas.FillRect(8, 8, 80, 24, VS::Gui::Color(0, 0.4, 1, 1));
		canvas.DrawLine(8, 40, 88, 40, 2, VS::Gui::Color(1, 1, 1, 1));
	}
};
// I getter di attributi stringa possono chiamare std::i18n usando lo snapshot di localizzazione del frame.
VS::Gui::Widget title = VS::Gui::Widget::Create().Text("Hello, VeroScript!").FontSize(24);
```

```xml
<Widget>
    <style>
        .title { font-size: 24px; color: #ffffff; }
        .surface { border-radius: 12px; clip-content: true;
                   background-image: linear-gradient(90deg, #173b70, #438bd0); }
    </style>
    <Widget class="title" Text="Hello, VeroScript!" />
    <Widget class="surface" Width="240px" Height="80px" />
    <Widget Image="assets/logo.png" />
</Widget>
```

<a id="native-resource-services"></a>

VeroScriptImage e VeroScriptFont definiscono interfacce di risorse comuni. VeroScriptStb fornisce `image/stb`; VeroScriptFontBackend fornisce `font/font-backend` e il servizio separato `text-layout/font-backend`. Gli host GUI nativi iniettano immagini e font tramite `FBackendOptions.Images` / `Fonts` / `TextLayouts`. Usare un host e un set di SDK che supportino i contratti Font e text-layout selezionati; installare i pacchetti di servizio/backend richiesti con le relative note legali.

`ApplicationOptions.FontBackend` e `TextLayoutBackend` selezionano i servizi indipendentemente. I valori vuoti ereditano le scelte host/CLI (`--font-backend`, `--text-layout-backend`); `auto` delega la selezione del provider e `none` disabilita quel servizio opzionale. Gli host nativi senza una selezione predefinita per un servizio usano `font-backend` come fallback convenzionale. Gli host nativi forniscono `FApplicationFactories.Font`/`TextLayout` o istanze `Fonts`/`TextLayouts`. Selezionare provider compatibili con la build Gui installata. I contratti di servizio Font e `text-layout` in questo sorgente sono rispettivamente `0.1.2` e `0.1.0`. Mantenere attivi i servizi font/layout finché esistono i loro contesti e chiudere tutti i contesti prima di sostituire la configurazione condivisa. Passare il servizio di layout selezionato come primo argomento di `FTextLayout::Create`.

## Controlli di base

`ProgressBar`, `Slider` e `ScrollBar` limitano `GetActualValue` agli ultimi limiti configurati prima di calcolare `GetNormalizedValue`. Ciò copre anche le modifiche di intervallo non ancora sincronizzate; gli intervalli non validi continuano a far fallire la sincronizzazione.

La libreria incorporata `VS::Gui` include `Text`, `Image`, `Border`, `Spacer`, `Separator`, `Stack`, `Overlay`, `Button`, `CheckBox`, `ToggleSwitch`, `ProgressBar`, `Slider`, `ScrollBar`, `ScrollView`, `TextBox` e `TextArea`. Ciascuno rimane un `Widget` con figli esterni. `Stack` usa `Layout=Vertical/Horizontal`; `Overlay` sovrappone i propri figli. `Border` aggiunge `BorderWidth` e `BorderColor`. `TextBox`/`TextArea` usano `Value` per il testo modificabile; il `Text` ereditato resta contenuto di visualizzazione opzionale.

Usare gli stessi builder generati, attributi, eventi e ML/CSS dei widget personalizzati. `Button` espone `Clicked` e `Click`; `CheckBox`/`ToggleSwitch` espongono `Checked`, `CheckedChanged` e `Toggle`. I controlli numerici espongono `Value`, `Minimum`, `Maximum`, `Step`, `PageSize` e `Vertical`. `Step=0` è continuo. Intervalli non validi o non finiti fanno fallire la sincronizzazione. I valori non associati vengono normalizzati nell’intervallo; le sorgenti associate rimangono intatte e `GetActualValue` restituisce il valore normalizzato renderizzato. `ProgressBar` è in sola lettura. `Slider`/`ScrollBar` segnalano `ValueChanged` solo per l’input utente.

L’input utente aggiorna una proprietà non associata ed emette il relativo evento tipizzato. Una proprietà associata mantiene il proprio `Getter` ed emette il candidato tramite lo stesso evento; il codice applicativo aggiorna il proprio modello se accetta tale candidato. I setter programmatici e i normali aggiornamenti dei binding non emettono eventi di modifica utente. Le proprietà attributo dichiarate con `@GuiProperty` espongono `IsXBound()`. Gli eventi ereditati di `ToggleSwitch` e `TextArea` mantengono le firme del mittente `CheckBox`/`TextBox`. Le callback dovrebbero trattenere gli altri widget in modo debole quando necessario per evitare cicli di proprietà.

L’attivazione con mouse/touch richiede un rilascio corrispondente all’interno del controllo. I gesti catturati si annullano in caso di reset, rimozione, occultamento o disabilitazione. I pulsanti supportano Spazio/Invio; Tab/Maiusc+Tab seguono l’ordine idoneo dell’albero. Gli intervalli supportano frecce, Inizio/Fine e PagSu/PagGiù. `PreventDefault` instradato sopprime la corrispondente azione predefinita del controllo. Gli stili supportano `:checked` e `:read-only` oltre a `hover`/`active`/`focus`/`disabled`.

`ScrollView` supporta rotella, trascinamento touch e scorrimento da tastiera. `ScrollX`/`ScrollY` sono gli offset logici richiesti; `GetActualScrollX`/`Y` e `GetScrollWidth`/`Height` leggono l’ultima geometria completata. `ScrollTo` sostituisce esplicitamente i binding locali. Clipping, hit testing e rendering usano la stessa geometria scorsa. `ScrollBar` può essere collegata tramite `ValueChanged`; non viene imposta la composizione automatica delle barre di scorrimento.

La modifica del testo usa il vero editor di testo del backend, con selezione, navigazione/modifica per cluster di grafemi estesi Unicode 17.0.0 UAX #29 (allineata a SheenBidi 3.0.0), offset logici per code point UTF-8 di `Select(start,end)`, appunti, annulla/ripeti limitato (128 snapshot, 8 MiB per cronologia), modifica su riga singola/multiriga, modalità sola lettura, segnaposto e preedit/commit IME. `TextChanged` segnala il testo confermato; `Submitted` viene inviato per Invio in `TextBox`. `Select(start,end)` usa un estremo finale esclusivo e offset logici per code point, anche quando una selezione copre più intervalli visivi. Navigazione con frecce, hit-testing del puntatore e posizionamento del cursore IME usano le stesse righe visive impaginate; Backspace/Canc mantengono l’ordine di eliminazione logico. Annulla, cambi di focus e ricostruzione preservano l’estremo attivo della selezione e l’affinità visiva del cursore. Ogni valore di testo è limitato a 1 MiB UTF-8. `Application` fornisce i propri servizi finestra/appunti; gli host `Context` incorporati installano `FTextInputServices`. Gli errori degli appunti vengono segnalati e la modifica viene annullata. IME fisico, accessibilità e piattaforme di destinazione aggiuntive richiedono convalida o implementazione separate.

Altri backend devono dichiarare le capacità di scorrimento/modifica testo e implementare i contratti corrispondenti prima di accettare tali controlli.

Esempi eseguibili: [ML/CSS](../../../../Examples/Controls/main.vs), [pagina](../../../../Examples/Controls/page.vswml), [stili](../../../../Examples/Controls/page.vswcss), [costruzione da codice](../../../../Examples/Controls/code.vs).

`Checked`, `Value`, limiti/passo dell’intervallo, `ReadOnly` e offset di scorrimento sono proprietà dati/configurazione impostate da codice o ML. Gli stili configurano aspetto e orientamento; i selettori di stato leggono solo lo stato del controllo. `TextBox` rimuove interruzioni di riga e tabulazioni dai valori non associati su riga singola; `GetActualValue` legge il testo normalizzato senza sostituire una sorgente associata.

Gli estremi dell’intervallo restano raggiungibili quando `Step` non divide l’intervallo. I trascinamenti touch di `Slider`/`ScrollBar` hanno precedenza sullo scorrimento degli antenati. `Select` usa indici di code point UTF-8 confermati; una selezione senza focus viene preservata fino al focus e una selezione valida annulla il preedit. Sostituire il testo o cambiare il tipo di editor azzera annulla/ripeti anche durante una ricostruzione dell’albero. La libreria completa di controlli aggiunge costo di compilazione dei sorgenti; usare il baking con `gui-compile` per evitare la compilazione dei sorgenti all’avvio dell’applicazione.

`ScrollWidth`/`Height` descrivono le estensioni del contenuto senza padding, quindi sottrarre la viewport del contenuto fornisce l’intervallo di scorrimento effettivo del backend. Per UI script incorporate, entrare nella sessione una volta per frame e chiamare `Context.Update` o `Application.Tick`/`Run` da quell’ingresso script. `FScriptServices.Invoke` è un fallback per singole callback guidate dall’host e comporta costi aggiuntivi di ingresso nella sessione. Il percorso `Context` solo nativo è indipendente da questo bridge script.

```cpp
// Assegnare gui durante l’inizializzazione dell’applicazione.
VS::Gui::Context gui = nullptr;
void UpdateGui(double elapsedSeconds)
{
	gui.Update(elapsedSeconds);
}
```

```cpp
auto result = session.CallFunction("UpdateGui", {elapsedSeconds});
```

Per ingressi indipendenti `VeroScriptSession::CallFunction`, abilitare lo stato persistente della sessione con `session.SetHotReloadEnabled(true)` prima dell’inizializzazione. Altrimenti il C++ Runtime assegna a ogni ingresso nuove variabili globali del modulo. Eseguire `Application.Run`/`Tick` da un unico ingresso script condivide già lo stato di quell’ingresso.

Quando un offset di scorrimento richiesto supera l’intervallo corrente del contenuto, gli input di rotella, tastiera e touch partono dall’offset limitato; più eventi prima del layout successivo si accumulano comunque. La rimozione del dispositivo mouse o touch che detiene un trascinamento di selezione del testo termina tale trascinamento senza annullare la pressione attiva di un altro dispositivo. L’input della rotella passa a un antenato scorrevole quando il contenitore interno non può muoversi; un delta zero non emette modifiche. La pulizia alla rimozione del dispositivo rilascia comunque la cattura se il servizio di input testuale dell’host restituisce un errore o solleva un’eccezione, segnalando tale errore.

## Layout, selezione, input numerico e controlli flottanti

`Grid` dispone i figli in colonne di uguale larghezza (`Columns`, `int64`, 1–4096), in ordine di dichiarazione. `Gap` separa righe e colonne. La larghezza del figlio è determinata dalla griglia; l’altezza della riga segue il figlio più alto. I figli compressi non occupano celle. `Wrap` usa per impostazione predefinita il flusso orizzontale e va a capo alla larghezza del contenuto; usare `Layout=Vertical` con `Height` vincolata per il flusso verticale. Questi contenitori riutilizzano padding, proprietà dei figli e stili di `Widget`. Oltre alle colonne di uguale larghezza (`Columns`), `Grid` supporta tracce e span responsivi 0.6.1 (`FGridTrack`, `FGridBreakpoint`, `column-tracks`/`row-tracks`, `breakpoints`, `ColumnSpan`/`RowSpan`).

`Splitter` accetta fino a due figli ordinari. `Value` è la frazione del primo pannello sull’estensione disponibile dopo aver sottratto `DividerSize` (predefinito 6). `Minimum`/`Maximum` vincolano questa frazione in `[0,1]`; `Step` è `0.01` per impostazione predefinita. `Vertical=false` divide sinistra/destra, `true` divide alto/basso. L’asse di divisione sovrascrive le dimensioni dei pannelli e l’asse trasversale riempie la viewport del contenuto. Il trascinamento del divisore con puntatore/touch e i controlli tastiera di intervallo emettono `ValueChanged(Splitter,double)`. `ReadOnly` impedisce modifiche utente. Eventuali figli flottanti aggiuntivi non contano come pannelli.

`RadioGroup.SelectedKey` detiene la selezione. Ogni `RadioButton` discendente richiede una `Key` non vuota, univoca all’interno del `RadioGroup` più vicino; i gruppi annidati sono indipendenti. Una `SelectedKey` vuota o senza corrispondenza non seleziona nulla. `RadioButton` espone `IsChecked()`, `Select()`, `Focus()` e `Selected(RadioButton)`; il gruppo emette `SelectionChanged(RadioGroup,string)`. Spazio/Invio e attivazione del puntatore selezionano un’opzione; i tasti freccia spostano focus e selezione tra le opzioni idonee, tornando all’inizio agli estremi. La configurazione programmatica non emette eventi utente. Una `SelectedKey` associata rimane associata e riceve eventi candidati.

`NumberBox` espone `double` `Value`/`Minimum`/`Maximum`/`Step` (predefiniti `0`/`0`/`100`/`1`), `ReadOnly`, `Placeholder`, `Focus()`, `Select()`, `GetActualValue()`, `ValueChanged(NumberBox,double)` e `Submitted(NumberBox,double)`. La modifica conserva bozze incomplete. Invio o cambio di focus conferma un numero decimale/esponenziale finito, lo limita all’intervallo e applica `Step`; una bozza non valida ripristina l’ultimo valore accettato. Su/Giù modifica il valore di `Step` (o 1 per `Step=0`); Esc scarta la bozza. Parsing e visualizzazione canonica usano un punto decimale indipendente dalla locale. Formattare separatamente le etichette di visualizzazione localizzate tramite i servizi di formattazione Core esistenti. `PasswordBox` eredita da `TextBox`, preservando `Value`, selezione, IME e i tipi mittente di `TextChanged`/`Submitted`, mentre il backend maschera i caratteri visualizzati. `GetValue`/`GetActualValue` continuano a restituire il testo effettivo.

`Popup` è un figlio flottante non modale ancorato sotto il proprio genitore logico. Conserva proprietà logica, binding e instradamento degli eventi, ma il suo elemento backend viene spostato nel layer del documento, sopra il contenuto ordinario e fuori dal clipping degli antenati. `OffsetX`/`OffsetY` regolano la posizione; lo spazio disponibile nella viewport la limita e può collocarlo sopra l’ancora. `Width`/`Height`, padding, bordo, sfondo e figli usano stili normali. `Open` è `false` per impostazione predefinita. Esc chiude il popup idoneo più in alto; `DismissOnOutside` è `true` per impostazione predefinita e consuma la pressione del puntatore che chiude il popup. `OpenChanged(Popup,bool)` segnala la chiusura da parte dell’utente; un `Open` associato mantiene la propria sorgente. Il focus è esplicito; la chiusura ripristina il widget idoneo precedentemente focalizzato quando il focus era all’interno di quel popup. Esc annulla prima un’eventuale composizione IME attiva. L’input modale e il confinamento del focus sono abilitati con `Modal=true`; `Dialog` fornisce quel valore predefinito.

`ToolTip` riutilizza il posizionamento di `Popup`, rimane non interattivo e segue l’hover sul proprio genitore dopo `Delay` (predefinito 0,5 secondi). `AutoOpen` è `true` per impostazione predefinita; impostarlo a `false` per controllare esplicitamente l’`Open` ereditato. Lasciare il genitore o azzerare lo stato del mouse nasconde un suggerimento automatico. Anche i discendenti del tooltip sono esclusi da input e focus. `IsActuallyOpen()` legge lo stato più recente del framework. Visibilità, hit testing e stato flottante sono combinati in modo coerente.

Gli stessi schema `@GuiWidget`/`@GuiProperty`/`@GuiEvent` generano builder e supporto ML/CSS. `Columns`, `DividerSize`, `Vertical`, `OffsetX`/`OffsetY` e `Delay` sono proprietà di stile; valori, chiavi, `Open` e politica di binding si configurano da codice/ML. I backend che implementano questi controlli dichiarano `bExtendedControls=true`.

Esempi: [ingresso](../../../../Examples/AdditionalControls/main.vs), [ML](../../../../Examples/AdditionalControls/page.vswml), [CSS](../../../../Examples/AdditionalControls/page.vswcss).

Il contenuto letterale `Image`/`Text` partecipa come cella prima dei figli definiti dall’utente. `Splitter` usa un’altezza predefinita di 120 unità.

Il divisore viene limitato all’estensione disponibile di divisione quando il contenitore è più piccolo di `DividerSize`. Le callback di `RadioGroup` osservano la selezione aggiornata completa; una callback può selezionare un’altra opzione senza un evento `Selected` obsoleto dalla richiesta originale. `NumberBox` conferma la propria bozza anche quando si perde il focus della finestra o lo stato di input. Un commit fallito preserva l’errore originale anche se fallisce la pulizia dell’input host; la pulizia viene ritentata a un `Update` successivo una volta che l’host si riprende. L’input numerico accetta al massimo un segno iniziale.

Quando si sostituisce `FTextInputServices`, il fallimento dell’arresto del vecchio servizio preserva quel servizio e il focus logico per un nuovo tentativo. I cambi di focus riconvalidano il contesto e il target dopo le callback di commit numerico, poiché tali callback possono chiudere il contesto o rimuovere il target.

## Visibilità del focus ed errori delle callback

Dopo il layout, Tab/Maiusc+Tab e `Focus()` usano l’ultima geometria completata per mostrare il target negli `ScrollView` antenati con il minimo movimento necessario, dall’interno verso l’esterno. I controlli sovradimensionati non oscillano tra i bordi. Il contenuto flottante non fa scorrere i propri antenati logici. `Scrolled` viene emesso solo quando un offset deve cambiare; le proprietà di scorrimento associate mantengono il proprio `Getter` e l’applicazione accetta gli offset candidati tramite l’evento. La geometria riflette la modifica al successivo `Update`. Il focus tramite puntatore non fa scorrere il contenitore, mantenendo fermo il controllo premuto sotto il puntatore.

Le chiamate dirette `Activate`/`Focus` e il dispatch degli input condividono la gestione delle eccezioni delle callback. Le eccezioni standard e altre eccezioni diventano errori `gui.callback_exception` invece di sfuggire da un’interfaccia che restituisce errori. I valori già confermati e gli effetti collaterali dell’applicazione non vengono annullati; gestire l’errore prima di ritentare.

Il framework conserva le ultime coordinate finestra di ogni mouse e riesegue l’hit-test dopo il layout. Gli stili hover e i `ToolTip` automatici si aggiornano a un `Update` successivo senza sintetizzare eventi di input del puntatore. Annullamento, rimozione del dispositivo, reset dell’input, perdita del focus e chiusura scartano le posizioni corrispondenti, evitando hover obsoleti quando i controlli si spostano sotto un mouse fermo.

## Cursori del mouse e cattura

`Cursor` è una proprietà ereditata e abilitata allo stile di tipo `VS::Gui::Cursor`. I builder in codice e `SetCursor` accettano un valore o `std::attribute<VS::Gui::Cursor>`; ML accetta `Cursor="pointer"` e CSS accetta `cursor: pointer`. `ClearCursor()` espone la sorgente ereditata/di stile. Un `Auto` esplicito seleziona di nuovo il comportamento del controllo.

`Auto` usa una mano per pulsanti, caselle di controllo, interruttori, pulsanti di opzione, slider e barre di scorrimento; un cursore di testo per input testo/numero/password; e il cursore di ridimensionamento appropriato solo sopra il divisore di uno `Splitter`. Il contenuto ordinario usa la freccia. I controlli disabilitati usano la freccia a meno che non abbiano stile esplicito, ad esempio `:disabled { cursor: not-allowed; }`. Il contenuto figlio usa il proprio antenato interattivo; il contenuto spostato in portale non eredita il cursore automatico della propria ancora.

Valori: `Auto`, `Default`, `Text`, `Wait`, `Crosshair`, `Progress`, `ResizeNWSE`, `ResizeNESW`, `ResizeEW`, `ResizeNS`, `Move`, `NotAllowed`, `Pointer`, `None`. I mark CSS sono `auto`, `default`, `text`, `wait`, `crosshair`, `progress`, `nwse-resize`, `nesw-resize`, `ew-resize`, `ns-resize`, `move`, `not-allowed`, `pointer`, `none`. `None` nasconde il cursore. Il grafico Showcase dimostra una sovrascrittura `crosshair`.

`Application` collega cursore e cattura del mouse tramite le capacità Platform annunciate. Gli host incorporati possono fornire `FContext::SetPointerServices(FPointerServices, Error)`; le callback vengono eseguite sul thread proprietario e non devono mutare lo stato GUI. Senza questi servizi opzionali, layout e instradamento interno del puntatore funzionano comunque. I cambi di cursore sono memorizzati nella cache e iniziano solo dopo l’input del mouse; l’input touch non richiede mai la cattura del mouse.

Il trascinamento con il mouse mantiene il proprio cursore e la cattura della finestra anche fuori dall’area client. Rilascio, annullamento, rimozione del dispositivo, reset di focus/ciclo di vita e chiusura rilasciano lo stato appropriato. Anche gli aggiornamenti di layout/stile aggiornano un cursore fermo. `MouseEntered`/`MouseLeft` di Platform sono notifiche a livello di finestra, esposte come eventi radice `mouse-entered`/`mouse-left`; l’uscita cancella hover e stato `ToolTip` senza annullare un trascinamento o il focus da tastiera. Gli host esterni inoltrano queste notifiche insieme ai normali eventi puntatore.

Gli errori e le eccezioni dei servizi vengono restituiti tramite la normale API degli errori. Un’acquisizione di cattura fallita esegue il rollback della cattura logica. Gli aggiornamenti falliti del cursore vengono ritentati da `Update`; sostituzione del servizio e `Close` preservano la pulizia incompleta per il nuovo tentativo. Lo scollegamento ripristina un cursore visibile predefinito e rilascia la cattura detenuta da questo contesto.

La sincronizzazione della cattura viene eseguita prima della valutazione del cursore, così un errore del cursore non può impedire il rilascio della cattura nativa del mouse. Un host che fornisce solo `SetMouseCapture` non valuta `Cursor` per quel servizio. Le operazioni pubbliche del puntatore mantengono vivo il contesto durante le callback dell’host, anche quando l’host rilascia il proprio ultimo riferimento.

Se la finestra nativa è già stata chiusa, `Application` considera completata la pulizia per disattivazione dell’input, rilascio della cattura e ripristino del cursore visibile predefinito. Le richieste di attivare l’input o applicare un altro cursore continuano a fallire.

`Application.Run` tratta `WaitMilliseconds` come intervallo massimo di frame inattivo (16 ms per impostazione predefinita), sottraendo il tempo precedente di aggiornamento e rendering prima di attendere; gli eventi in sospeso la risvegliano comunque in anticipo. `Tick` non aggiunge attesa ed è pianificato dall’host. Le proprietà native non configurate saltano il polling script; gli attributi configurati mantengono la normale semantica di sincronizzazione. Valori diretti e `Clear` scollegano il binding corrispondente.

`Run(beforeUpdate)` e `Tick(beforeUpdate)` invocano la callback prima della sincronizzazione GUI, normalmente dopo il recapito dell’input. Quando la radice non ha ancora un layout, anche un aggiornamento di bootstrap prima del recapito dell’input la invoca; la callback può quindi essere eseguita due volte durante il primo passo. Usare l’overload di `Run` per aggiornamenti di animazione/modello con il budget di attesa eventi esistente; `Tick` rimane un singolo passo senza cadenza. Le eccezioni si propagano normalmente e l’aggiornamento della vista radice viene comunque eseguito durante la pulizia.

I getter associati, inclusi i lettori opzionali che non restituiscono alcun valore, vengono valutati in ogni round di sincronizzazione richiesto. Setter diretti e `Clear` sostituiscono o rimuovono il binding locale. Le notifiche di modifica vengono confermate solo dopo un hook riuscito; gli hook falliti possono essere ritentati in un aggiornamento successivo. I valori delle proprietà personalizzate mantengono il normale comportamento di copia del linguaggio.

GUI eredita la configurazione di esecuzione dell’host. Usare `--backend=vm` o `--jit-backend="/path/to/Jit" --backend=jit`, posizionando queste opzioni prima di `gui-preview`. Gli host C++ impostano `FEngineConfig.ExecutionBackend` e `JitBackendFactory` (da `LoadJitBackend`). Esecuzione mista senza factory JIT, debug, inizializzazione conservata e pulizia limitata usano la VM. Le funzioni ordinarie in una sessione persistente possono usare il backend JIT selezionato. Verificare il valore di ritorno di `VeroScriptSession::ApplyConfig` e propagarne il motivo di rifiuto prima di caricare i sorgenti.

I pacchetti di rilascio sono `vs-gui` e `vs-rmlui`. Selezionare un set corrispondente di pacchetti per il proprio target utilizzando i rispettivi manifest di rilascio. Gui fissa Platform/Graphics/Image/Font; RmlUi fissa Gui. I backend rimangono selezionabili. I consumer nativi usano `find_package(VeroScriptGui)`; i consumer script aggiungono `COMPONENTS Bindings` e i prefissi Core/C++ Runtime corrispondenti. Il punto di ingresso di compatibilità `VeroScriptGuiFramework` rimane disponibile.

## Contratti script e host

I tipi chiusi di valore per proprietà ed eventi preservano gli argomenti template di tipo e scalari di Core, inclusi `bool`, interi a larghezza fissa ed enum. Il sorgente generato mantiene il tipo intero e l’intervallo esatti, decodifica i tipi annidati nei contenitori incorporati, i riferimenti e le firme di funzione, e preserva l’ordine nativo delle dimensioni degli array. `GuiWidget` richiede una classe chiusa e non statica in ambito namespace; dichiarazioni di widget locali e annidate vengono rifiutate. Anche `GuiMethod` e gli hook di modifica delle proprietà devono essere metodi di istanza non template; non sono accettati parametri template né di tipo né di valore.

`CompileGuiSource`/`File` preservano `FCompileOptions.ConstantEvaluationLimits` e usano la valutazione `constexpr` di Core. Gli attributi dinamici continuano a essere campionati nei normali round di sincronizzazione GUI.

`Context.Post` mantiene vive le callback accodate e le relative catture fino all’esecuzione o allo scarto. Gli oggetti catturati possono rimanere vivi fino all’esecuzione della pulizia differita. `Context.SetFocus` recapita le notifiche dei controlli in modo sincrono.

`TextArea` conserva CR, LF, CRLF, NEL (U+0085), separatore di riga (U+2028) e separatore di paragrafo (U+2029) logici; ciascun terminatore crea un’interruzione forzata visualizzata e CRLF viene consumato insieme da Backspace/Canc. Le selezioni per code point e il testo negli appunti continuano a contare e preservare la sequenza originale. I controlli su riga singola rimuovono questi separatori. Le tabulazioni mantengono il comportamento di filtro esistente; gli spazi bianchi del segnaposto vengono normalizzati per la visualizzazione senza modificare il valore.

L’affinità del cursore distingue le posizioni visive iniziale/finale sui confini direzionali. La navigazione orizzontale si sposta per cluster di grafemi estesi Unicode 17.0.0 UAX #29, attraversa le righe morbide nella direzione di base del paragrafo ed entra dal bordo visivo corrispondente, incluse le righe contenenti solo un run di direzione opposta. Questa politica non promette un comportamento identico a ogni editor di sistema. I cursori interni esatti alle legature restano una capacità separata.

Le callback del servizio di input testuale dell’host possono interrogare lo stato GUI. Le mutazioni di `Context` e dei widget montati, la sostituzione del servizio e `Close` vengono rifiutate finché la callback non ritorna.

Ricompilare `GuiScript` e i provider nativi con gli SDK Core e C++ Runtime corrispondenti dopo modifiche all’ABI pubblica di Core o al layout del bytecode. Le sole stringhe di versione prodotto corrispondenti non stabiliscono la compatibilità binaria; il bytecode pacchettizzato deve essere rigenerato per il layout corrispondente.

L’importatore su richiesta della CLI ispeziona le interfacce macro dei piccoli `.vslib` locali prima di aggiungere il framework GUI. Le dichiarazioni di libreria ordinarie e le macro non GUI non richiedono un’ulteriore importazione del framework; le macro GUI e gli import opachi mantengono il percorso conservativo. Ciò evita di ripetere una dichiarazione della libreria standard pacchettizzata.

## Binding di notifica e batch

`Observable<T>.Get()/Set()` memorizza dati osservabili. `Set` notifica solo quando `==` rileva un valore modificato; chiamare il metodo ereditato `Notify()` dopo aver modificato il contenuto di un oggetto mutabile. `ChangeSignal.Notify()` rappresenta anche input mantenuti da un altro servizio. Usare `AsBinding()` per un singolo osservabile oppure `Binding<T>(getter, inputs)` per un calcolo con un array esplicito di segnali. I segnali non rappresentano un tracciamento automatico di campi script arbitrari. Chiamate ripetute a `AsBinding` riutilizzano un binding attivo tramite una cache debole, senza trattenere un ciclo sorgente/binding.

I getter di notifica devono essere in sola lettura ed elencare ogni input soggetto a modifica. I risultati vengono memorizzati nella cache in base alle revisioni degli input, inclusi i risultati opzionali vuoti, e un’istanza condivisa di `Binding` calcola una sola volta per i propri consumer. `Binding<T>::FromAttribute(attribute, inputs)` aderisce esplicitamente a questo contratto di notifica per un attributo esistente; dipendenze sconosciute, tempo e scadenza di proprietari deboli richiedono comunque segnali adeguati. I binding diretti `std::attribute<T>` mantengono il comportamento di polling e fallback esistente.

Le notifiche ripetute si aggregano in una coda nativa di sorgenti dirty; ogni widget interessato viene risvegliato una volta per pubblicazione. `BindingUpdates.Batch(work)` supporta l’annidamento e differisce il lavoro GUI al successivo aggiornamento sicuro; i dati stessi cambiano immediatamente. Non esegue il rollback delle assegnazioni quando `work` solleva un’eccezione. `Context.Update`, `Application.Tick` e `Application.Run` non possono essere eseguiti all’interno di un batch. La costruzione dei widget mantiene il normale ordine di inizializzazione e ciclo di vita figlio/genitore.

La coda pubblica dopo che ogni servizio di frame ha acquisito il proprio snapshot. La sincronizzazione esistente dei widget legge gli attributi interessati; i valori calcolati invariati non emettono hook di modifica né invalidano le proprietà native. Gli input provenienti da snapshot di frame richiedono segnali emessi dopo l’acquisizione; i dati di frame non osservabili dovrebbero usare normali attributi dinamici. Gli aggiornamenti programmatici non emettono eventi di input utente. `SetX`/`ClearX` scollegano la sottoscrizione precedente e `IsXBound` mantiene la sua semantica di attributo. Dismissione o rilascio finale scollegano le sottoscrizioni; lo smontaggio mantiene la configurazione. I getter falliti preservano l’ultimo valore confermato e usano il percorso esistente di ripetizione del ciclo di vita. `FromAttribute` acquisisce la configurazione dell’attributo fornita; sostituire successivamente l’attributo originale non sostituisce questo binding. `FromAttribute` mantiene il polling di fallback così che gli attributi predefiniti e gli stili nativi possano cambiare indipendentemente; il risultato del getter fornito rimane comunque memorizzato nella cache tramite le revisioni di notifica.

Gli stessi setter sono disponibili in VS, nei builder generati e nel codice VS all’interno di `.vswml`. Le espressioni `bind:` esistenti mantengono la loro semantica di polling; `.vswcss` resta un livello di stile. Notifiche e svuotamento appartengono al thread proprietario GUI.

```cpp
auto amount = VS::Gui::Observable<double>(0.25);
VS::Gui::ProgressBar bar = VS::Gui::ProgressBar::Create().Value(amount.AsBinding());

// I setter richiedono una cattura per valore mutable; i getter in sola lettura no.
VS::Gui::BindingUpdates::Batch([amount]() mutable -> void
{
	amount.Set(0.4);
	amount.Set(0.6);
});
// Il successivo Context.Update/Application.Tick conferma 0.6 una sola volta.

array<VS::Gui::ChangeSignal> inputs = {amount};
VS::Gui::Binding<string> caption = VS::Gui::Binding<string>([amount]() -> string
{
	return to_string(amount.Get());
}, inputs);
VS::Gui::Text label = VS::Gui::Text::Create().Text(caption);
```

## Collezioni, navigazione e finestre di dialogo

`ListView` accetta `ListItem`; `TreeView` accetta `TreeItem` annidati. Entrambi forniscono selezione singola tramite la stringa `SelectedKey`, `GetActualSelectedKey()`, `FindItem(key)`, `Select(key)`, `Activate(key)` e gli eventi tipizzati `SelectionChanged` / `ItemActivated`. La `Key` dell’elemento ripiega su `Id`, quindi sul suo ordinale; usare chiavi esplicite stabili per dati mutevoli. Modelli vuoti o senza corrispondenza non selezionano nulla. `Select` richiede una selezione per chiave; `Activate` richiede inoltre un elemento interattivo. Il rilascio del puntatore o Invio/Spazio attiva; le frecce e Inizio/Fine navigano. Sinistra/Destra nell’albero comprimono/espandono o entrano/escono da un ramo. `Expanded` supporta attributi, `IsActuallyExpanded()` legge il candidato corrente e `ExpandedChanged(TreeItem,bool)` segnala le richieste. La compressione preserva le istanze figlie e le loro proprietà `Visibility`.

`TableView` usa `TableColumn` e `TableRow`. Una colonna ha `Key`, `ColumnWidth` (pixel positivi) e `Sortable`; una riga ha una cella widget ordinaria per colonna e una chiave stabile. Il codice può usare `SetColumns(array<TableColumn>)`, `SetRows(array<array<string>>)`, `GetCellText` / `SetCellText` e `SortBy(columnKey,ascending)`. L’ordinamento è stabile, basato sull’ordine ordinale del testo UTF-8, e preserva identità/selezione delle righe; non deduce regole di ordinamento numerico né di collazione della locale. `AutoSort` è `true` per impostazione predefinita per i clic sull’intestazione. Gli eventi includono `ColumnClicked`, `Sorted`, `SelectionChanged` e `ItemActivated`. Si tratta di una tabella widget a selezione singola, con virtualizzazione opzionale della sorgente dati e senza modifica in stile foglio di calcolo. `SetChildren` / `SetRows` in blocco evita di ricostruire l’indice dopo ogni singolo inserimento.

`ComboBox` accetta figli `ListItem` e fornisce `SelectedKey`, `Open`, `Placeholder`, `DropDownHeight`, `Select`, `SetItems`, `GetList`, `RequestOpen` ed eventi di selezione/apertura. Detiene il proprio `Text` di visualizzazione, usando il `Text` dell’elemento selezionato o `Placeholder`. `TabView` accetta pagine `TabItem` con `Key`/`Title`. Una selezione iniziale non associata sceglie la prima pagina abilitata; `Select` la cambia e solleva `SelectionChanged(TabView,string)`. Le pagine rimangono montate; il contenuto inattivo viene soppresso separatamente dalla `Visibility` definita dall’utente. Le intestazioni supportano Sinistra/Destra/Inizio/Fine.

`Menu` contiene `MenuItem`, i cui figli formano sottomenu. `Command` identifica un’azione; `Checkable` / `Checked` supportano azioni selezionabili. `Invoked` segnala il comando sull’elemento e sul menu. I sottomenu usano portali sotto/a destra, navigazione da tastiera ed Esc; una singola pressione del puntatore esterna chiude l’intera catena attiva e viene consumata. `Invoke`, `OpenMenu` e `CloseMenu` riutilizzano lo stesso percorso di interazione. I menu nativi del sistema operativo e la registrazione degli acceleratori sono responsabilità separate dell’host.

`Popup` resta non modale per impostazione predefinita. `Placement` accetta `below`, `right` o `center`; `MatchAnchorWidth` è opzionale. `DismissOnEscape` può disabilitare la chiusura con Esc. `GetDismissReason()` legge `escape`, `outside` o una stringa vuota per richieste esplicite. `Dialog` usa come valori predefiniti `Modal=true`, posizionamento centrato e `DismissOnOutside=false`. Usare `Show()` e `Close(result)` nel ciclo applicativo esistente; `Closed(Dialog,string)` segnala una richiesta/risultato di chiusura. Blocca il focus puntatore/tastiera sullo sfondo, confina la navigazione Tab e ripristina il focus precedente idoneo. Non avvia un ciclo di eventi annidato. I candidati di binding `Open` mantengono la propria sorgente e vengono ripristinati dalla sincronizzazione successiva.

Tutti i controlli usano i builder, attributi, eventi e ML/CSS esistenti. I builder usano `.OnClicked(handler)`; le istanze usano `.AddClicked(handler)` e i corrispondenti metodi `AddXxx`. `SetChildren` sui widget compositi agisce sul contenuto definito dall’utente; `GetChildren` / le query sul genitore mantengono l’albero effettivo e `GetContentChildren` restituisce il contenitore del contenuto definito dall’utente. Le modifiche strutturali si eseguono al di fuori dei getter/hook di aggiornamento, oppure tramite `Context.Post`. Vedere l’[esempio completo](../../../../Examples/CompositeControls/main.vs), il suo [ML](../../../../Examples/CompositeControls/page.vswml) e [CSS](../../../../Examples/CompositeControls/page.vswcss). `Grid` usa per impostazione predefinita colonne di uguale larghezza tramite `Columns` e supporta tracce e span responsivi 0.6.1 (`FGridTrack`, `FGridBreakpoint`, `column-tracks`/`row-tracks`, `ColumnSpan`/`RowSpan`); le larghezze indipendenti delle tabelle usano `TableColumn.ColumnWidth`.

`MenuItem.IsActuallyChecked()` legge il candidato di input corrente; richieste consecutive lo commutano finché la sincronizzazione non ripristina un modello `Checked` associato. `Closed` di `Dialog` usa uno snapshot del risultato acquisito prima delle callback `OpenChanged`, incluse le callback che riaprono la finestra di dialogo.

Le liste e le tabelle basate su dati supportano la virtualizzazione automatica ad altezza fissa: `ListView.SetVirtualItems(labels, rowHeight=28, overscan=2)` e `TableView.SetVirtualRows(rows, rowHeight=28, overscan=2)` creano/riciclano solo le righe nella viewport. `SetVirtualItemText(index,text)` e `SetCellText(key,column,text)` aggiornano i dati memorizzati, incluse le righe fuori schermo. `SetVirtualSource(keys,rowHeight,factory,overscan=2)` supporta righe personalizzate con chiave: la factory riceve `(string key, CollectionItem recycled)` e restituisce la stessa riga o una sostituzione non collegata (`TableView` richiede `TableRow`). Deve ripristinare completamente lo stato appartenente alla vecchia chiave. `RefreshVirtualItems()` riassocia le righe visibili; `SetVirtualOrder(keys)` preserva tutte le chiavi per l’ordinamento esterno. Le tabelle virtuali integrate mantengono l’ordinamento testuale stabile; le sorgenti personalizzate gestiscono `ColumnClicked` e forniscono il proprio ordine.

`GetItemCount()` conta le righe logiche; `GetItems()`, `GetRealizedItemCount()` e `FindItem()` descrivono le righe realizzate. La selezione sopravvive al riciclo; usare `ScrollToItem(key)` per mostrare una chiave fuori schermo. Le righe focalizzate, premute o catturate restano realizzate fino al termine della proprietà dell’input. La realizzazione viene eseguita nella fase differita sicura di `Context.Update`; le modifiche rilevate per la prima volta durante il layout vengono realizzate al successivo aggiornamento. Le righe hanno un’altezza border-box fissa e ritagliano il proprio contenuto; il padding personalizzato delle righe deve rientrare in quell’estensione. Le chiavi sono non vuote e univoche, `overscan` è `0..256` e l’estensione totale delle righe è limitata a 16.777.216 pixel logici. La sostituzione/ordinamento della sorgente non può avvenire dentro la sua factory o un getter. Gli errori della factory si propagano e possono essere ritentati a un aggiornamento successivo; le righe restituite trasferiscono la proprietà alla vista. I figli definiti dall’utente esistenti, `SetItems` e `SetRows` mantengono il comportamento originale del ciclo di vita dei widget. Sono supportate anche righe virtuali ad altezza variabile e la virtualizzazione di `TreeView` (`SetVirtualTree`).

Una richiesta `ScrollToItem` effettuata prima del primo layout viene corretta quando è nota la viewport effettiva; uno scorrimento esplicito successivo ha precedenza.

## Valori predefiniti del backend di Context

Per `VS::Gui::Context("", width, height)` che utilizza il bridge standard della factory applicativa, vince un backend esplicito nel costruttore; altrimenti viene usata la scelta di invocazione, poi il valore predefinito della factory applicativa/di ambiente. Se nessuno dei due fornisce una scelta, GUI ripiega su `rmlui`. Una callback host di query del backend che restituisce una stringa vuota lascia quel livello non specificato; non disabilita il servizio. Un valore esplicito `auto` o `none` rimane esplicito e non viene sostituito da `rmlui`. Una configurazione di ambiente che memorizza un valore di backend vuoto viene normalizzata a `none`, come descritto nelle regole comuni di selezione. Una factory `Context` personalizzata dell’host gestisce autonomamente il nome del backend.

<a id="context-callback-reentrancy"></a>

## Restrizioni sulle callback di Context

Tenere le modifiche di configurazione di `Context` fuori dalle callback invocate durante la sostituzione di temi, servizi di frame, servizi puntatore o servizi di input testuale. La configurazione ricorsiva dello stesso `Context` viene rifiutata. Usare `Post` per pianificare lavoro successivo sul thread proprietario.

## Interazioni desktop, controlli, multi-finestra ed estensibilità (0.6.1)

- **Punti di ingresso pubblici, snapshot di risorse e servizi di piattaforma (`GUI-01..06`, `PLAT-01..12`)**:
  - **C++ e Host**: `FContext::SwitchResourceSnapshot` e `FContext::SwitchResourceSnapshotAtomic` preconvalidano risorse richieste e sostituzioni di fogli di stile prima di confermarle atomicamente (con rollback completo in caso di errore), abilitando l’hot reload di `.vswcss` esterni senza ricompilare gli script (`GUI-27`). `FContext::SetFileDialogServices` instrada finestre di dialogo asincrone Apri/Salva/Cartella per generazione del provider, ID finestra, tipo di dialogo e `RequestId`, gestendo correttamente annullamento, chiusura della finestra e provider non disponibili. `MakeRegisteredServiceFactories` inoltra `ServiceConfiguration`/`ServiceResources` e rispetta la priorità di `ReadResource`. `FContext::RegisterCommand` applica il ciclo di vita delle callback dei comandi e garantisce che uno `Scope` debole scaduto non degradi mai ad ambito globale di finestra.
  - **Script (`VS::Gui`)**: `Context::ShowFileDialog(FileDialogOptions, callback)` recapita `FileDialogResult` (`RequestId`, `Kind`, `Status`, `Paths`, `FilterIndex`, `Error`); i widget ricevono `DropFiles` multi-file (con coordinate logiche opzionali, fallback a livello di finestra e ambito modale). `Context` espone inoltre `RegisterCommand`, `UnregisterCommand`, `ExecuteCommand`, `OpenContextMenu`, `GetContextMenuTarget` e query/azioni desktop di piattaforma (`HasClipboardFormat`, `SetClipboardFiles`/`GetClipboardFiles`, `GetWindowState`, `MaximizeWindow`, `RestoreWindow`, `SetWindowFullscreen`, `GetDisplayScale`, `GetSystemTheme`, `IsReducedMotionEnabled`/`IsHighContrastEnabled`, `OpenLocalFile`, `RevealLocalFile`, `GetSupportedPrintFormats`, `PrintFile`, `ShowNotification`, `DismissNotification`, `StartFileDragOut`, `CaptureInspectorSnapshotJson`).
- **Selezione multipla verificata, focus, animazioni e controlli modulo (`GUI-07..12`)**:
  - `ListView`, `TableView` e `TreeView` espongono tutti la selezione multipla virtualizzata verificata (`SelectionMode` = `"single"`/`"multiple"`, `SelectedKeys`, `GetActualSelectedKeys()`, `SelectedKeysChanged`) supportata da `FMultiSelectionModel` a chiavi logiche, preservando la compatibilità con la selezione singola `SelectedKey`.
  - I widget supportano `label-for` (`LabelFor`), `tab-index` locale (`TabIndex`), `initial-focus`/`default-action`/`cancel-action` modali, `ResolveDescription` e `ToolTip` da focus tastiera (`OpenOnFocus`). I controlli includono `CheckBox` a tre stati (`ThreeState`, `Indeterminate`, `IndeterminateChanged`), `ProgressBar` indeterminata (`Indeterminate`), `ComboBox` ricercabile (`Searchable`) e `FormField`. Le animazioni supportano `OnComplete` (`AnimationOutcome::Completed` / `Cancelled` / `Replaced`).
- **Tabelle, virtualizzazione, griglia responsiva, gesti e workbench (`GUI-13..21`)**:
  - `TableView` aggiunge ridimensionamento/riordino colonne, modifica inline delle celle (`Editable`, `TableCellEditEvent`), ordinamento tipizzato, filtraggio (`SetFilterText`, `SetRowFilter`, `ClearFilter`, `GetFilteredRowCount`), raggruppamento (`GroupBy`, `TableGroupHeader`) e colonne bloccate (`Pinned`, `PinColumn`, `IsColumnPinned`, `GetPinnedColumns`).
  - La virtualizzazione aggiunge righe ad altezza variabile, virtualizzazione `TreeView` (`SetVirtualTree`, `VirtualTreeNode`, `VirtualTreeData`) e attributi di collezione ML dichiarativi (`bind:items`, `item-template`, `row-height`, `overscan`).
  - `Grid` aggiunge tracce e span responsivi (`FGridTrack`, `FGridBreakpoint`, `ColumnTracks`, `RowTracks`, `Breakpoints`, `ColumnSpan`/`RowSpan`).
  - Le animazioni con trasformazioni 2D (`FTransform2D`) includono hit-testing inverso; `ImagePreview` supporta pinch/rotazione touch (`PinchGesture`); VSWCSS supporta `transition` dichiarativa (`FStyleTransition`). Altri controlli includono `DatePicker`, `TimePicker`, `ColorPicker`, `RichText` (`TextSpan`), `ToolBar`, `StatusBar`, `DockPanel` e `DockWorkspace` (`SerializeLayout`/`RestoreLayout`).
- **Multi-finestra, DnD, accessibilità, strumenti, immagini ed estensioni (`GUI-22..29`, `PLAT-03/05`, `IMG-01/02`)**:
  - `Gui::FApplication` multi-finestra (`CreateWindow`, `CloseWindow`, `GetContext(windowId)`, `GetWindowCount`, `CreateTrayIcon`) e script `Application::CreateWindow`/`CloseWindow`/`GetContextByWindowId`.
  - DnD in-finestra con puntatore/tastiera (`FInWindowDragDropSession`, `MoveItemByKey`) e migrazione pannelli tra finestre (`FCrossWindowPanelMigrator`).
  - Snapshot semantico di accessibilità (`FContext::CaptureAccessibilitySnapshot`, `PerformAccessibilityAction`) e bridge Win64 COM UI Automation (`FWin32UiaBridge`, che restituisce `gui.uia_unavailable` su sistemi non Windows).
  - Snapshot dell’ispettore in sola lettura (`FContext::CaptureInspectorSnapshot`, `gui-preview --inspect`) e registrazione/riproduzione deterministica per regressione (`FGuiRecorder`, `FGuiReplayer`).
  - Bridge dinamico per estensioni `vs-gui-*` (`VeroScriptGuiExtensionBridge.h`: `FGuiExtensionHostBridge`, `FGuiExtensionRegistry`, `veroscript_gui_extension_query`), disegno condiviso di texture esterne (`VeroScriptGuiExternalTexture.h`: `FExternalTextureSurface`, `FPaintContext::DrawTexture`), risveglio del ciclo host inattivo (`FContext::SetWakeupCallback`), decodifica SVG statica lato host (`IMG-01`), clock di riproduzione GIF animate (`FAnimatedImagePlayer`, `IMG-02`) e modifica per cluster di grafemi O(1) Unicode 17.0.0 UAX #29 (`FONT-01`).

<!-- docs-navigation -->

---

[GUI](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../../en-US/Reference/Framework.md) · [de-DE](../../de-DE/Reference/Framework.md) · [es-ES](../../es-ES/Reference/Framework.md) · [fr-FR](../../fr-FR/Reference/Framework.md) · [it-IT](Framework.md) · [ja-JP](../../ja-JP/Reference/Framework.md) · [ko-KR](../../ko-KR/Reference/Framework.md) · [pt-BR](../../pt-BR/Reference/Framework.md) · [ru-RU](../../ru-RU/Reference/Framework.md) · [zh-CN](../../zh-CN/Reference/Framework.md) · [zh-TW](../../zh-TW/Reference/Framework.md)
