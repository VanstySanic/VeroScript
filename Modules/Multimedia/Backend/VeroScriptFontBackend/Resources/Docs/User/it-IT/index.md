# FontBackend

## Uso del servizio

`FontBackend::CreateFontService()` fornisce `font/font-backend`. FreeType carica font, metriche e glifi A8/a colori; HarfBuzz esegue lo shaping di forme contestuali, legature, sistemi di scrittura, lingua e direzione. Ogni face possiede i propri byte e sincronizza le modifiche. Gli oggetti di servizio pubblici non espongono alcun tipo FreeType/HarfBuzz.

Usare le factory native oppure l’API script Font registrata con il backend `font-backend` in un host compatibile. Il provider mantiene un lease del modulo tramite i face conservati. Installare Font e FontBackend, oltre ai componenti opzionali provider/Font Bindings quando necessario. Il font predefinito e la relativa licenza separata appartengono a Font. L’analisi bidirezionale dei paragrafi appartiene a `FTextLayout`; il supporto allo shaping dipende inoltre dai font selezionati.

## SDK e integrazione

```cmake
find_package(VeroScriptFontBackend 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::FontBackend)
```

L’SDK nativo è utilizzabile senza Core. Gli script binding e i provider nativi sono opzionali e devono corrispondere alla build effettiva di Core, all’ABI pubblica e alla toolchain; una versione prodotto corrispondente da sola non è sufficiente. Installare le dipendenze native oltre a tutti i componenti Bindings richiesti.

- [Image](../../../../../../VeroScriptImage/Resources/Docs/User/it-IT/index.md) · [Font](../../../../../../VeroScriptFont/Resources/Docs/User/it-IT/index.md)
- [GUI](../../../../../../VeroScriptGui/Resources/Docs/User/it-IT/index.md)

FontBackend detiene FreeType, HarfBuzz e SheenBidi, inclusa l’implementazione dell’analisi dei paragrafi e le note legali originali. Le factory native `CreateFontService()` e `CreateTextLayoutService()` forniscono servizi separati per font e layout del testo; entrambi si registrano con il backend `font-backend` quando viene compilato il provider nativo opzionale.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
