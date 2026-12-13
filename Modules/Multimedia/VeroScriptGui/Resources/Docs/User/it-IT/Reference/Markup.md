# VSWML e VSWCSS

> Questa pagina descrive il caricatore nativo `FMarkupProgram`. Per gli import VS ordinari, lo Schema basato su annotazioni, i builder generati, proprietà/eventi personalizzati e factory tipizzate, vedere la [guida al framework](Framework.md). Le restrizioni dell’adattatore nativo riportate di seguito si applicano a quell’API di caricamento.

Usare l’API pubblica in `VeroScriptGuiMarkup.h` per caricare markup in un albero `FWidget` con proprietà tipizzate ed eventi instradati, quindi allegarlo a un contesto esistente. Testo, font, immagini, disegno personalizzato e controlli di base sono supportati. Il caricatore nativo registra solo `Widget` per impostazione predefinita; usare il percorso di compilazione VS basato su Schema per la libreria di controlli integrata e le relative proprietà/eventi tipizzati, oppure fornire esplicitamente factory di tipi nativi. Il formato markup non richiede uno specifico backend di layout o grafico.

## Caricamento

```cpp
#include "VeroScriptGuiMarkup.h"
#include <utility>

bool LoadMarkupUi(const std::string& Entry,
				  std::shared_ptr<VeroScript::Gui::FWidget>& OutRoot,
				  std::string& Error)
{
	using namespace VeroScript;
	Gui::FMarkupSource Source;
	Gui::FMarkupDiagnostic Diagnostic;
	if (!Gui::ReadMarkupFile({}, Entry, Source, Error))
	{
		return false;
	}
	Gui::FMarkupCompileOptions Options;
	Options.Read = Gui::ReadMarkupFile;
	auto Program = Gui::FMarkupProgram::Compile(Source, Options, Diagnostic);
	if (!Program)
	{
		Error = Diagnostic.Format();
		return false;
	}
	auto Root = Program->Create({}, Diagnostic);
	if (!Root)
	{
		Error = Diagnostic.Format();
		return false;
	}
	OutRoot = std::move(Root);
	Error.clear();
	return true;
}
```

Allegare la radice restituita a un `FContext` esistente con `SetRoot` e completare un `Update` riuscito prima del rendering. La funzione di caricamento di per sé non crea finestre, dispositivi o backend.

L’host sceglie il percorso di ingresso. I riferimenti `src` interni si risolvono rispetto al file dichiarante, indipendentemente dalla directory di lavoro. Un `FMarkupReader` personalizzato può invece utilizzare identità opache di modulo/risorsa. `GetDependencies` espone snapshot sorgente immutabili letti dal frontend; gli import VS transitivi restano responsabilità di Core. La compilazione non richiede finestra né GPU. Ogni chiamata a `Create` produce widget e stato script indipendenti. Le istanze sopravvivono al `Program` compilato. Il ricaricamento/ricompilazione tramite `FMarkupProgram::Create` è esplicito e non fornisce hot reload automatico né migrazione dello stato; per l’hot reload di `.vswcss` esterni tra contesti senza ricompilare gli script, usare `FContext::SwitchResourceSnapshotAtomic`.

I percorsi del filesystem passati come stringhe sono UTF-8. Quando sorgenti MSVC o definizioni di macro generate contengono percorsi non ASCII, compilare tali sorgenti con `/utf-8`.

## Markup e componenti

- UTF-8, una sola radice, sintassi in stile XML sensibile a maiuscole/minuscole, attributi tra virgolette, commenti, CDATA, cinque entità XML con nome ed entità numeriche. `bind:` e `on:` sono integrati; non dichiarare `xmlns`.
- Qualsiasi widget registrato può essere la radice di un’istanza ordinaria. Ogni widget può contenere più figli; tag accoppiati e auto-chiudenti sono equivalenti.
- Direttive radice: più `import`/`style`, al massimo uno `script`. Gli import `.vswml` devono contenere componenti; gli import `.vs` contengono script. Gli stili accettano `src` o contenuto inline. Le direttive annidate dentro i widget vengono rifiutate.
- Funzionano sia i nomi originali delle proprietà sia i Mark, come `Width`/`width`, `HitTest`/`hit-test`; ortografie duplicate per la stessa proprietà vengono rifiutate. ML riserva `id` e `class` minuscoli; i valori sono sensibili a maiuscole/minuscole.
- Gli attributi ordinari sono letterali fissi. `bind:gap="ReadGap"` o `bind:gap="{ Count + 1 }"` installa un getter. `on:pointer-down="Increment"` o `on:pointer-down="{ Count = Count + 1; }"` installa un gestore. Il codice tra parentesi graffe usa normali espressioni/istruzioni VS.

```xml
<Widget id="root">
    <import src="card.vswml" />
    <style src="page.vswcss" />
    <preview-card id="first"><Widget Height="20px" /></preview-card>
    <PreviewCard id="second" />
</Widget>
```

```xml
<!-- card.vswml -->
<component type="Demo::PreviewCard" mark="preview-card" base="Widget">
	<template><Widget id="content" Height="40px" /></template>
	<style>:root { padding: 8px; } #content { background-color: #4080c0; }</style>
</component>
```

`type` è il nome di tipo VS qualificato; il suo nome breve e l’opzionale `mark` fungono da tag. Un componente ha esattamente un `template`. `base` può riferirsi a un componente ML importato o a una factory nativa registrata. Template e stili si espandono dalla base alla derivata; template ed ereditarietà ricorsivi vengono rifiutati. Si tratta di ereditarietà dei template nel frontend, non del protocollo completo e arbitrario di esportazione/ereditarietà di classi VS/ML.

I template dei componenti hanno ambiti privati per ID, stili e script. Le pagine vedono le radici dei componenti, non gli elementi interni. `FMarkupProgram::Find(componentRoot, "content")` interroga l’ambito del componente. I figli aggiunti nel punto di utilizzo mantengono il proprio ambito dichiarante. Anche i figli interni esistenti delle factory native sono privati. Chiamate native arbitrarie a `AddChild` dopo la creazione non aggiungono automaticamente l’appartenenza all’ambito ML. Gli ID duplicati falliscono, inclusi i cambi atomici di ID.

## Stili e proprietà

```css
:root { --space: 8px; layout: vertical; padding: 12px; gap: var(--space); }
preview-card { height: 80px; background-color: #203040; }
#first { padding: 10px 12px; }
Widget > .accent { width: 50%; }
preview-card:hover { background-color: #4080c0; }
```

Selettori: tipo/Mark originale, `*`, `.class`, `#id`, composti, discendente, `>`, elenchi separati da virgola; stati: `:root`, `:hover`, `:active`, `:focus`, `:focus-within`, `:disabled`, `:checked`, `:read-only`. Gli stati si aggiornano in `Update` dopo il dispatch degli input. Inoltrare gli eventi normalizzati Platform di annullamento, focus/ciclo di vita e reset; il reset dell’input azzera lo stato GUI.

Precedenza: predefinito → tema → stili del template → stili di utilizzo → letterale/getter locale. All’interno di uno stesso ambito si confrontano specificità di ID, classe/stato e tipo, quindi l’ordine nel sorgente. La precedenza dell’ambito precede la specificità tra ambiti diversi. `FMarkupProgram::SetTheme` imposta/rimuove il tema del runtime dell’istanza. `SetClasses`/`SetId` hanno effetto al successivo aggiornamento. In CSS sono accettate solo le proprietà abilitate allo stile. Le proprietà di base espongono binding getter. Il compilatore usa gli schema `GuiProperty` per distinguere valori semplici da proprietà `Attribute` associabili sui controlli concreti.

| Nomi originali | Mark CSS | Consentito in CSS |
| --- | --- | --- |
| Width, Height, Padding, Gap | width, height, padding, gap | Sì |
| Layout, Visibility, Opacity, Background | layout, visibility, opacity, background-color | Sì |
| HitTest, Enabled, Focusable | hit-test, enabled, focusable | No; solo configurazione ML/locale |

Le lunghezze accettano numeri, `px`/`dp`, percentuali e `auto`, soggetti alla convalida della proprietà. `Padding` accetta da una a quattro lunghezze in pixel non negative. `Background` accetta RGB/RGBA esadecimali, `rgb`/`rgba` e colori con nome di base, convertendo sRGB codificato in RGBA lineare nativo. Il parsing non modifica la locale del processo. Le proprietà personalizzate ereditano i valori calcolati dal genitore e supportano `var(--name, fallback)` con fallback annidato. Variabili mancanti, cicli e tipi risultanti non validi segnalano le posizioni nel sorgente. L’ereditarietà delle variabili avviene all’interno di un singolo runtime ML; alberi creati separatamente non condividono implicitamente variabili. La tipografia eredita come descritto di seguito; le altre proprietà ordinarie non acquisiscono regole di ereditarietà HTML.

Selettori non supportati, RCSS arbitrario, `!important`, regole `@` e animazioni CSS `@keyframes`/keyframe vengono diagnosticati (la `transition` VSWCSS dichiarativa è supportata nella 0.6.1). Controlli, proprietà o eventi sconosciuti e nodi di testo grezzi sono errori. `Set` sostituisce un getter locale; `Clear` rimuove la sorgente locale, esponendo lo stile/valore predefinito corrente senza ripristinare un vecchio getter. Gli errori dei getter fanno fallire l’aggiornamento.

## Script VS opzionali

Compilare con `-DVEROSCRIPT_GUI_SCRIPTING=ON` e collegare `VeroScript::GuiScript`. Riutilizza il target `VeroScriptCpp` dell’host oppure trova il corrispondente C++ Runtime SDK tramite `CMAKE_PREFIX_PATH`. Markup e stili statici non richiedono dipendenza da Core. Configurare `FMarkupScriptOptions.Engine` come per il normale incorporamento VS, quindi passare `MakeMarkupScriptFactory(options)` a `Program->Create`.

```xml
<Widget>
    <script><![CDATA[
    public:
        int64 Count = 0;
        @GuiMethod(Mark = "increment")
        void Increment()
        {
            Count = Count + 1;
        }
    ]]></script>
    <Widget id="bar" Height="32px"
            bind:width="{ VS::Gui::Length::Percent(20 + cast&lt;double&gt;(Count % 8) * 10) }"
            on:pointer-down="increment" />
</Widget>
```

Lo script inline contiene membri di classe. Le pagine ricevono un oggetto stato indipendente; lo stato del componente deriva da `VS::Gui::Widget`, riferendosi alla radice nativa esistente del componente. Costruire l’intero albero, costruire lo stato script, quindi installare getter ed eventi. I costruttori possono interrogare `elements` inizializzato, ma layout e montaggio non sono completi. I binding si aggiornano a ogni `Update` secondo le normali regole di cache, dipendenze e sola lettura di Gui.

Una pagina ordinaria può invece usare `<script src="logic.vs" type="App::Logic" />`. Il `context` generato è un’istanza di quella classe. I membri pubblici non qualificati si risolvono su di essa, le variabili locali effettuano normalmente lo shadowing e restano valide le regole di accesso VS. Le espressioni senza stato funzionano senza blocco script. Gli host possono fornire un `IMarkupScriptContext` come terzo argomento di `Create` invece di un blocco script; i due non possono coesistere. I componenti usano il proprio contesto.

I nomi incorporati sono `self`, `context`, `elements`; i gestori ricevono inoltre `sender`, `event`, `arg0`/`arg1`. Il contesto inline è lo stato corrente; il `this` di un componente espone i metodi base `GetX`/`SetX`/`ClearX`. `elements.Find(id)` può restituire `null`; `Require(id)` fallisce quando assente. Le viste trattengono i widget in modo debole. I metodi getter/gestore con nome richiedono `@GuiMethod`; funzionano sia il nome originale sia il Mark opzionale. I nomi delle annotazioni GUI e i nomi delle loro opzioni ignorano la distinzione tra maiuscole e minuscole ASCII. I nomi delle annotazioni Core rimangono sensibili a maiuscole/minuscole per impostazione predefinita; la reflection `find_arguments(name)` usa comunque l’esatta ortografia memorizzata dell’argomento. I valori Mark restano sensibili a maiuscole/minuscole. I gestori instradati accettano nessun argomento, `Event`, mittente `Widget`, oppure mittente più `Event`; firme incompatibili o ambigue falliscono. I gestori instradati restituiscono `void`. I delegati `GuiEvent` personalizzati preservano i tipi di parametri e di ritorno dichiarati attraverso il percorso del compilatore.

`Event` espone `Target`/`CurrentTarget`, `X`/`Y`/`DeltaX`/`DeltaY`/`Pressure`, `Type`/`Key`/`ScanCode`/`Button`/`Modifiers`/`Buttons`, `PointerId`/`DeviceId`/`WindowId`/`TimestampNanoseconds`, `Text`/`SelectionStart`/`SelectionLength`, `Repeat`/`Synthetic`. I valori numerici seguono i contratti Platform. `StopPropagation`, `StopImmediatePropagation` e `PreventDefault` sono validi solo durante il dispatch sincrono. Un evento conservato trattiene i dati di input e riferimenti deboli ai widget, non uno stack frame nativo preso in prestito.

Le normali espressioni della libreria standard funzionano: dopo aver importato `attribute.vs`, `{ Value.get() }` legge un `std::attribute<double>` e un evento può chiamare `Value.set(...)` per l’aggiornamento successivo. Localizzazione e formattazione usano normali chiamate VS e i servizi Core dell’host; `Text` e i controlli modificabili sono disponibili; non esiste alcuna sintassi implicita per chiavi di localizzazione ML. Associare il testo alle normali chiamate Core di localizzazione/formattazione.

Le direttive `import` ML usano il lettore fornito; `ReadMarkupFile` risolve solo riferimenti relativi al filesystem. Per importare una libreria standard tramite ML, fornire un lettore che la risolva oppure eseguire il normale import Core dentro un file VS esterno. Le impostazioni di ricerca degli import Core non modificano implicitamente il lettore ML.

La configurazione dell’engine mantiene i normali requisiti di ciclo di vita dell’incorporamento. I cataloghi `ModuleEnvironment` esistenti vengono composti con i binding di Gui senza mutare l’ambiente pubblicato; conflitti di identità/nome sono errori. Compilazione, creazione, chiamate e distruzione sono operazioni sul thread proprietario. Se lo stato script viene rilasciato definitivamente altrove, chiamare `CollectMarkupScripts` sul suo thread di creazione prima di spegnere l’host.

Le factory native devono restituire widget nuovi sul thread proprietario, inclusi tutti i discendenti; nodi già inizializzati o già appartenenti a ML vengono rifiutati. Nelle espressioni e nei blocchi di binding, `self`, `context`, `elements`, `sender`, `event`, `arg0` e `arg1` sono riservati. Variabili locali, parametri lambda, binding `foreach`/`catch` e alias di tipo locali non possono ridichiararli.

## Ambito supportato

Sono disponibili gli schema `GuiWidget`/`GuiProperty`/`GuiEvent`, i builder, gli artefatti preparati (baked), gli import ML diretti e l’anteprima CLI. Sono forniti controlli di base, di collezione e di navigazione, incluse le finestre di dialogo modali. Le estensioni opzionali per editor sono documentate separatamente. La CLI abilitata per GUI registra `gui-check`/`gui-compile`/`gui-preview`; comandi e factory tipizzate sono descritti nella [guida al framework](Framework.md). Le funzionalità non supportate non ripiegano silenziosamente su HTML/RML.

Usare il [markup contatore](../../../../Examples/Markup/counter.vswml), il [markup componente](../../../../Examples/Markup/card.vswml) e il [foglio di stile condiviso](../../../../Examples/Markup/layout.vswcss) come input. Questi esempi sono inclusi con la documentazione integrata Resources; non presumere che un archivio SDK funzionale contenga una directory degli esempi.

## Convalidare un candidato o sostituire un foglio di stile da C++

<a id="native-gui-validation"></a>

Usare un SDK GUI il cui `VeroScriptGuiContext.h` dichiari `ValidateCandidate` e `ReplaceStyleSheet`. Sul thread proprietario GUI inattivo, chiamare `ValidateCandidate` sull’`FContext` attivo. Preparare il candidato in un contesto separato e chiamare `Update` su quel contesto per verificarne il layout. L’albero corrente e le sue sottoscrizioni sono in sola lettura durante la callback. Le letture di proprietà sull’albero attivo recuperano i valori confermati, incluse le proprietà ereditate. Una proprietà priva di valore confermato segnala `gui.binding_uninitialized`. Restituire `false` rifiuta il candidato. Passare autonomamente al nuovo contesto dopo il successo della convalida.

Per un aggiornamento solo stile, compilare la sostituzione con `FStyleSheet::Compile` o `CompileTyped` secondo necessità, utilizzando l’identità sorgente originale. Chiamare `FContext::ReplaceStyleSheet(scope, sourceIdentity, replacement, error)` con l’ambito di dichiarazione dell’allegato. Per un ambito markup, ottenerlo dalla sua radice tramite `GetDeclarationScope()`. Ambito e identità devono identificare esattamente un foglio allegato. Il metodo convalida la cascata sostitutiva prima di accettarla, così un foglio rifiutato lascia al suo posto quello corrente. Dopo il successo, chiamare `Update` prima del rendering. I widget esistenti vengono riutilizzati e si applicano le normali regole di layout e focus.

## Testo, font, immagini e disegno

`Text` è UTF-8 letterale, mai interpretato come RML. Usare `Text="..."` o un binding di attributo stringa; il testo grezzo nel corpo ML e il markup inline misto rimangono non supportati. Famiglia/dimensione/peso/stile del font, colore/allineamento del testo, spazi bianchi, ellissi, altezza riga, spaziatura lettere, direzione e lingua si ereditano dal genitore se non configurati localmente. `Direction` imposta la direzione di base del paragrafo: `auto`/`ltr`/`rtl`. `auto` usa il primo carattere forte di ciascun paragrafo, con fallback LTR; `Language` seleziona la lingua di shaping e non sovrascrive la direzione `auto`. RmlUi impagina run a direzione mista preservando valori UTF-8 logici e offset di selezione per code point. `Direction="auto" Language="ar"` in ML e `direction: auto; language: ar;` in CSS usano le stesse proprietà; l’allineamento sinistra/destra rimane fisico.

Vedere [Contratti del framework GUI — Testo, font, immagini e disegno](Framework.md#image-resources).

Il contenuto integrato immagine e testo precede i widget figli nel layout predefinito, nell’ordine immagine/testo/figli; modificare proprietà o ricostruire l’albero preserva questo ordine.

I getter `Image`, `BackgroundImage` e `MaskImage` restituiscono identità/URL risolti sia per valori letterali sia per valori associati, così l’inoltro a un altro modulo preserva l’origine della risorsa.

Vedere [Contratti del framework GUI — Testo, font, immagini e disegno](Framework.md#compositor-properties).

[Framework](Framework.md)

| Proprietà | Mark CSS | Stile |
| --- | --- | --- |
| Text, Image | text, image | No |
| FontFamily, FontSize, FontWeight, FontStyle | font-family, font-size, font-weight, font-style | Sì |
| TextColor, TextAlign, WhiteSpace, TextOverflow | color, text-align, white-space, text-overflow | Sì |
| LineHeight, LetterSpacing, Direction, Language | line-height, letter-spacing, direction, language | Sì |
| CornerRadius, ClipContent | border-radius, clip-content | Sì |
| BorderWidth, BorderColor | border-width, border-color | Sì |
| Cursor | cursor | Sì |
| BackgroundImage, MaskImage, BoxShadow | background-image, mask-image, box-shadow | Sì |
| Transform, Filter, BackdropFilter | transform, filter, backdrop-filter | Sì |

Vedere [Contratti del framework GUI — Testo, font, immagini e disegno](Framework.md#native-resource-services).

Cursore: `VS::Gui::Cursor`; ML `Cursor="pointer"`; CSS `cursor: pointer`. Eredita e supporta binding `Attribute`. `Auto` seleziona il comportamento del controllo, `None` nasconde il cursore. Vedere [Framework](Framework.md) per i servizi puntatore e le notifiche sui confini della finestra.

## Collezioni dichiarative, transizioni e hot reload CSS esterno (0.6.1)

- **Collezioni virtualizzate dichiarative**: `ListView`, `TableView` e `TreeView` supportano gli attributi di collezione ML dichiarativi `bind:items`, `item-template`, `row-height` e `overscan`, insieme agli attributi di selezione multipla (`selection-mode`, `selected-keys`, `on:selected-keys-changed`).
- **Attributi di focus, etichette e modali**: i widget accettano `label-for`, `tab-index` locale e gli attributi modali `initial-focus`, `default-action` e `cancel-action`. `Grid` accetta `column-tracks`, `row-tracks` e `breakpoints` in ML e VSWCSS.
- **Transizioni VSWCSS dichiarative e hot reload CSS esterno**: VSWCSS supporta `transition` (`FStyleTransition`) per le proprietà di presentazione animabili (incluso `transform` 2D). I fogli di stile esterni `.vswcss` referenziati tramite `<style src="..." />` possono essere ricompilati e sostituiti su uno o più contesti tramite `FContext::SwitchResourceSnapshot` / `FContext::SwitchResourceSnapshotAtomic` senza ricompilare gli script.

<!-- docs-navigation -->

---

[GUI](../index.md) · [VeroScript](../../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../../en-US/Reference/Markup.md) · [de-DE](../../de-DE/Reference/Markup.md) · [es-ES](../../es-ES/Reference/Markup.md) · [fr-FR](../../fr-FR/Reference/Markup.md) · [it-IT](Markup.md) · [ja-JP](../../ja-JP/Reference/Markup.md) · [ko-KR](../../ko-KR/Reference/Markup.md) · [pt-BR](../../pt-BR/Reference/Markup.md) · [ru-RU](../../ru-RU/Reference/Markup.md) · [zh-CN](../../zh-CN/Reference/Markup.md) · [zh-TW](../../zh-TW/Reference/Markup.md)
