# RmlUi

## Uso del servizio

`RmlUi::CreateBackend` adatta gli alberi GUI al renderer Graphics. Un host nativo fornisce sia il servizio font sia il servizio text-layout, oltre a Image a meno che non fornisca un decodificatore per le immagini caricate. Il rendering prende in prestito un dispositivo ed esattamente una destinazione surface/texture; la modalità esplicita solo layout non richiede alcuna destinazione di rendering. Eseguire con successo la sincronizzazione e l’aggiornamento prima del rendering. Il servizio GUI `gui` / `veroscript.gui` utilizza la versione di interfaccia della build Gui.

L’adattatore supporta layout tipizzato, testo, controlli di base, input e le capacità di composizione Graphics che segnala. ML/CSS utilizzano il frontend GUI, non CSS generico da browser né RML nativo. Chiudere il backend sul thread proprietario e completare il rilascio differito prima di chiudere le risorse prese in prestito. Una pulizia fallita mantiene le risorse per un nuovo tentativo. Le capacità e i limiti di layout/renderer/font fanno parte dei provider nativi selezionati; installare un plugin per l’editor non li fornisce.

## SDK e integrazione

Per un progetto CMake desktop, puntare CMake a un set corrispondente di SDK RmlUi e Gui installati. Per un aggiornamento da sorgenti, ricompilare RmlUi e le sue dipendenze rispetto all’SDK selezionato.

```cmake
find_package(VeroScriptRmlUi CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::RmlUi)
```

- [Image](../../../../../../VeroScriptImage/Resources/Docs/User/it-IT/index.md) · [Font](../../../../../../VeroScriptFont/Resources/Docs/User/it-IT/index.md)
- [GUI](../../../../../../VeroScriptGui/Resources/Docs/User/it-IT/index.md)

<a id="composition-resources"></a>

## Composizione e limiti delle risorse

RmlUi supporta maschere annidate/inverse, catture di layer, opacità, luminosità, contrasto, inversione, scala di grigi, saturazione, seppia, rotazione tonalità, sfocatura e ombra esterna. Maschere e filtri richiedono il supporto alla composizione Graphics; le operazioni non supportate segnalano errori. Il sigma della sfocatura è al massimo 64 pixel e il sigma dell’ombra esterna è al massimo 64/3 pixel. I gradienti vengono rasterizzati una volta per geometria in texture nella cache, con un limite di 8192 per dimensione e 16.777.216 pixel.

Le identità delle risorse caricate sono immutabili. Immagini mancanti o non valide producono errori di aggiornamento/rendering; usare una nuova identità o ricreare il contesto dopo aver sostituito i byte errati. L’input immagine è limitato a 64 MiB, le immagini decodificate a 16.384 per dimensione e 16.777.216 pixel, e i dati dei font personalizzati conservati a 128 MiB in totale. Anche il lettore standard `ReadGuiResourceFile` limita ogni file a 64 MiB; un lettore personalizzato non rimuove i limiti per le immagini o per il totale dei font. Configurare i lettori prima che le texture siano in uso.

<a id="font-atlas-and-services"></a>

Le texture dell’atlante dei font sono di 1024 × 1024 pixel; glifi ed effetti devono rientrarvi incluso il padding di impacchettamento. In caso di errore viene segnalato `rmlui.font_atlas_failed` e lo stato rimane dirty in modo che anche i nuovi tentativi segnalino l’errore invece di omettere silenziosamente il testo. I contesti RmlUi attivi condividono il registro dei font e devono usare le stesse istanze di servizio font e text-layout; ID backend uguali da soli non sono sufficienti. È possibile selezionare istanze diverse dopo la chiusura di tutti i contesti. Fornire queste risorse tramite `RmlUi::FOptions` o le opzioni del backend GUI; non sostituirle mentre i contesti sono attivi.

## Aggiornamenti 0.6.1 per rendering, immagini e licenze

- **Texture esterne e formati immagine (`GUI-29`, `IMG-01/02`)**: RmlUi esegue il rendering di mesh `Graphics::ITexture` di proprietà del chiamante o dell’estensione inviate tramite `FPaintContext::DrawTexture`, consuma immagini SVG statiche RGBA8 decodificate dall’host tramite `FImageDecoder` e gestisce la visualizzazione di GIF animate multi-frame con riproduzione idle-gated di `FAnimatedImagePlayer`.
- **Trasformazioni 2D, ispezione e note legali (`GUI-17`, `GUI-25`, `REL-02`)**: le animazioni con trasformazioni 2D partecipano all’hit-testing inverso; `gui-preview --inspect` acquisisce snapshot di sola lettura di layout/focus/stile; gli archivi RmlUi SDK e `vs-rmlui` distribuiscono l’intero avviso di copyright e licenza Unicode 17.0.0 che accompagna le tabelle di grafemi incorporate.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
