# Manutenzione di VeroScriptFont

## Proprietà del codice e verifica

Questo modulo detiene i contratti per font, shaping e layout del testo. La sua interfaccia pubblica è dichiarata in [`Public/VeroScriptFontLayout.h`](../../../../Public/VeroScriptFontLayout.h); gli input specifici del modulo si trovano in [`Resources/Tests`](../../../Tests).

I confini condivisi dei provider, i requisiti di ricompilazione, la verifica e la gestione delle risorse legali sono descritti in [Manutenzione multimediale](../../../../../../../Resources/Docs/Developer/it-IT/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Guida utente](../../User/it-IT/index.md)
- [Standard](../../../../../../../Resources/Docs/Standards/it-IT/GENERAL.md)

<a id="font-layout-maintenance"></a>

I layout immutabili conservano il proprio testo e il servizio selezionato. La loro cache sincronizzata di line-run contiene al massimo quattro analisi immutabili; i frammenti con stile selezionano i run logici intersecanti. Saltare la convalida UTF-8 solo quando un layout convalidato detiene il buffer e la lunghezza esatti. Preservare la convalida degli intervalli di cluster e l’ordine dei glifi nello shaping di fallback. `VeroScriptFontContractTests` e `VeroScriptFontLayoutContractTests` usano mock senza un provider concreto; il corpus backend e i test script appartengono a FontBackend. I binding devono selezionare esplicitamente una VM invece di dipendere da header di test privati di Core.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
