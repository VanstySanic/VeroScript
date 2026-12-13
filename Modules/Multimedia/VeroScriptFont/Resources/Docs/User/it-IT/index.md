# Font

## Uso del servizio

`Font::IService` detiene i byte dei font caricati tramite i propri face; `IFace` fornisce metadati, metriche, shaping e rasterizzazione. Le posizioni dopo lo shaping usano unità pixel con segno 26.6 e i cluster mantengono gli offset in byte UTF-8 originali. `FShapeOptions` usa come valori predefiniti 16 pixel, direzione automatica, kerning abilitato e l’intero intervallo di byte. Le bitmap contengono copertura A8 o sRGB RGBA8 premoltiplicato, a differenza dell’output di Image. Contratto: `font` / `veroscript.font` / `0.1.2`.

Passare un `ITextLayoutService` esplicito come primo argomento di `FTextLayout::Create(service, text, direction, error)`. Font detiene le interfacce generiche di servizio/analisi; il modulo separato FontBackend fornisce `CreateTextLayoutService()` utilizzando SheenBidi 3.0.0 / Unicode 17.0.0. Il suo contratto di servizio è `text-layout` / `veroscript.text-layout` / `0.1.0`. Preservare l’istanza del servizio nell’identità della cache di layout; l’ID backend da solo non è sufficiente.

`FTextLayout::Create(service, text, direction, error)` analizza testo logico immutabile tramite il servizio di layout selezionato esplicitamente. `GetVisualRuns` applica l’ordinamento bidirezionale specifico della riga; una riga deve restare in un solo paragrafo e iniziare/terminare su confini UTF-8. `ShapeLine` conserva il contesto circostante e restituisce cluster visivi e posizioni del cursore. Il chiamante continua a selezionare le interruzioni di riga e detiene gli atlanti e le risorse GPU. `ShapeWithFallback` conserva i face selezionati. Il font latino predefinito Lato è registrato come `Vero Sans`; sistemi di scrittura aggiuntivi richiedono font adeguati forniti dall’utente. Gli script registrati usano `VS::Font::Service::Create("font-backend").LoadDefault()`; le posizioni negli script sono espresse in pixel.

## SDK e integrazione

```cmake
find_package(VeroScriptFont 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Font)
```

L’SDK nativo è utilizzabile senza Core. Gli script binding e i provider nativi sono opzionali e devono corrispondere alla build effettiva di Core, all’ABI pubblica e alla toolchain; una versione prodotto corrispondente da sola non è sufficiente. Installare le dipendenze native oltre a tutti i componenti Bindings richiesti.

- [Image](../../../../../VeroScriptImage/Resources/Docs/User/it-IT/index.md) · [Font](index.md)
- [GUI](../../../../../VeroScriptGui/Resources/Docs/User/it-IT/index.md)

`ShapeLine` applica la spaziatura tra lettere una sola volta all’ultimo glifo di ciascun cluster visibile; le metriche dei glifi restituite mantengono i loro avanzamenti originali. Una coordinata X del cursore è un punto finale logico della penna, non un bordo visivo del riquadro di delimitazione. Una spaziatura negativa può collocare tale punto finale all’interno dell’inviluppo visivo di un cluster.

<a id="font-layout-boundaries"></a>

La direzione automatica del paragrafo utilizza il primo carattere forte; una direzione esplicita da sinistra a destra o da destra a sinistra fissa la direzione di base. I run visivi di riga seguono UAX #9 L1/L2 dopo l’andata a capo. `FTextLine` espone glifi in ordine visivo, intervalli logici di byte dei cluster e punti di arresto del cursore; un confine di direzione può avere due posizioni del cursore selezionate tramite affinità. I cluster invisibili di solo formato mantengono i punti finali logici del cursore senza glifi o spaziatura. Mantenere logici il testo degli appunti e gli offset. Sebbene `VeroScriptFontGrapheme.h` fornisca query O(1) sui confini di grafema UAX #29 (`FONT-01`), i cursori precisi interni alle legature, l’andata a capo e l’allineamento restano responsabilità dell’host.

## Confini di grafema locali O(1) e avvisi Unicode 17.0.0 (0.6.1)

- **Query locali O(1) sui grafemi UAX #29 (`FONT-01`)**: `VeroScriptFontGrapheme.h` espone `kGraphemeUnicodeVersion` (`"17.0.0"`), `FindGraphemeBoundaries`, `IsGraphemeBoundary`, `NextGraphemeBoundary`, `PrevGraphemeBoundary` e `SnapToGraphemeBoundary` utilizzando finestre di contesto locali all’indietro/in avanti in modo che le singole query di cursore o modifica rimangano O(1) su testi di grandi dimensioni (fino a 1 MiB). Per query ripetute su uno snapshot UTF-8 fisso, `FGraphemeBoundaryIndex` precalcola i confini per ricerche O(log N).
- **Avvisi di copyright e licenza Unicode 17.0.0 (`REL-02`)**: gli archivi sorgente e gli archivi binari Font SDK contenenti le tabelle di grafemi Unicode 17.0.0 generate includono l’intero avviso di copyright e licenza Unicode.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
