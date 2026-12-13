# Manutenzione di VeroScriptRmlUi

## Proprietà del codice e verifica

Questo modulo detiene l’adattatore di rendering, layout e input per la GUI e le relative dipendenze vendored. La sua interfaccia pubblica è dichiarata in [`Public/VeroScriptRmlUi.h`](../../../../Public/VeroScriptRmlUi.h); gli input specifici del modulo si trovano in [`Resources/Tests`](../../../Tests).

I confini condivisi dei provider, i requisiti di ricompilazione, la verifica e la gestione delle risorse legali sono descritti in [Manutenzione multimediale](../../../../../../../../Resources/Docs/Developer/it-IT/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Guida utente](../../User/it-IT/index.md)
- [Standard](../../../../../../../../Resources/Docs/Standards/it-IT/GENERAL.md)

La misurazione del testo utilizza cache dei contenuti a dimensione limitata: le larghezze includono gli intervalli di paragrafo e riga, la direzione, la lingua, la spaziatura, il kerning e la revisione del font di fallback; l’analisi dei paragrafi utilizza come chiave anche il servizio effettivo di text-layout. Ricreare un proprietario di paragrafo immutabile non richiede una nuova analisi. La cache delle larghezze per face è limitata a 1.024 voci / 512 KiB e l’analisi dei paragrafi a 2.048 voci / 8 MiB di testo. Il layout completo di glifi, cursore e selezione mantiene il normale percorso di shaping.

I contenitori verticali annidati ad altezza automatica usano il flusso a blocchi con elementi di spaziatura privati per evitare misurazioni intrinseche ripetute nei layout flex annidati. Gli elementi figli nascosti mantengono lo spazio; i figli compressi e flottanti non entrano in questo flusso. I layout orizzontali, a griglia, con a capo automatico, splitter e con contenuto modificabile mantengono i propri percorsi specializzati. I gradienti lineari affini a due stop possono usare i colori dei vertici; gli altri gradienti mantengono la rasterizzazione. I passaggi isolati di clip-mask usano target temporanei a budget limitato e ripiegano sul compositore generale quando il budget è insufficiente. Le maschere annidate, morbide e inverse mantengono la semantica premultiplied source-over.

L’analisi del paragrafo più recente rimane disponibile durante la sua misurazione, incluso un singolo paragrafo più grande del budget LRU per il testo; viene sostituita dall’analisi del paragrafo successivo o rilasciata insieme alle risorse dei font.

<a id="native-provider-maintenance"></a>

Il modulo opzionale `VeroScriptRmlUiModule` fornisce il provider GUI nativo e deve corrispondere alla build di Core/Gui. Mantenere sincronizzati gli header RmlUi con patch locali, la libreria compilata e l’inventario di patch/note legali; non mescolare una build di sistema di RmlUi con gli header di questo adattatore. Il percorso dati dell’SDK nativo non richiede il provider opzionale di binding Core. Font, text-layout, Image e Graphics rimangono dipendenze selezionate; la durata delle istanze di servizio e gli errori dell’atlante seguono la guida pubblica di RmlUi. Preservare questi confini quando si modificano le cache delle risorse o la sincronizzazione.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/Developer/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
