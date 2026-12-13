# Manutenzione di VeroScriptFontBackend

## Proprietà del codice e verifica

Questo modulo gestisce i provider di shaping dei font, rasterizzazione e analisi bidirezionale del testo. La sua interfaccia pubblica è dichiarata in [`Public/VeroScriptFontBackend.h`](../../../../Public/VeroScriptFontBackend.h); gli input specifici del modulo si trovano in [`Resources/Tests`](../../../Tests).

I confini condivisi dei provider, i requisiti di ricompilazione, la verifica e la gestione delle risorse legali sono descritti in [Manutenzione multimediale](../../../../../../../../Resources/Docs/Developer/it-IT/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Guida utente](../../User/it-IT/index.md)
- [Standard](../../../../../../../../Resources/Docs/Standards/it-IT/GENERAL.md)

<a id="native-provider-maintenance"></a>

Il modulo opzionale `VeroScriptFontBackendModule` registra separatamente i servizi font e text-layout. Gli host statici usano `veroscript_font_backend_query`; gli host di estensioni dinamiche usano `veroscript_extension_query`. Convalidare ogni servizio richiesto rispetto al contratto di Font prima del cast. I font face e gli oggetti di analisi conservati devono mantenere attivo il lease del provider indipendentemente dall’handle del registro originale. Mantenere qui gli input, le note legali e la build del provider nativo FreeType/HarfBuzz/SheenBidi; Font detiene i contratti pubblici, il font predefinito e i test indipendenti sui contratti mock.

## Compilazione e ciclo di vita del provider

`VEROSCRIPT_BUILD_FONT_BACKEND` seleziona questo modulo. `VEROSCRIPT_FONT_BACKEND_NATIVE_EXTENSION` compila il provider abbinato al Core; `VEROSCRIPT_FONT_BACKEND_STATIC_PROVIDER` seleziona il suo punto di ingresso statico con nome. Font detiene le interfacce generiche e non rileva mai un backend concreto. Mantenere qui i font face FreeType/HarfBuzz e l’analisi SheenBidi, gli input fissati e le risorse legali. Font e text-layout rimangono descrittori di servizio indipendenti, anche quando i loro ID backend coincidono.

I test di regressione degli script collegano esplicitamente il corrispondente `VeroScriptBytecodeVm` e usano la sua factory pubblica. Conservare separatamente face, oggetti di analisi e snapshot di layout dopo il rilascio degli handle del registro quando si verificano i lease del modulo. Verificare le build solo native e abbinate al Core, l’isolamento delle dipendenze e i consumer SDK ricollocati quando l’esecuzione è consentita; registrare gli errori effettivi e i target saltati.

[Contratti pubblici font/layout](../../../../../../VeroScriptFont/Resources/Docs/User/it-IT/index.md) · [Manutenzione consumer GUI](../../../../../../VeroScriptGui/Resources/Docs/Developer/it-IT/index.md#gui-text-layout-maintenance)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/Developer/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
