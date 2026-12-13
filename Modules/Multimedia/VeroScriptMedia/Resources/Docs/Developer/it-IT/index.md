# Manutenzione di VeroScriptMedia

## Proprietà del codice e confini

Questo modulo detiene il contratto di riproduzione multimediale indipendente dal backend (`IService`, `ISession`, `FVideoFrame`, `IAudioOutputSink`, `FSessionDeliveryGuard` e `FProviderRegistry`). La sua interfaccia pubblica è dichiarata in [`Public/VeroScriptMedia.h`](../../../../Public/VeroScriptMedia.h) e deve rimanere priva di dipendenze da GStreamer, FFmpeg, GUI o Core così che provider ed estensioni UI rimangano disaccoppiati in modo pulito.

## Compilazione, target e verifica

Compilato come libreria statica `VeroScriptMedia` (`VeroScript::Media`), opt-in tramite `VEROSCRIPT_BUILD_MEDIA=OFF` (abilitato automaticamente da `VEROSCRIPT_BUILD_MEDIA_GSTREAMER` o `VEROSCRIPT_BUILD_GUI_MEDIA`). Si installa sotto il componente `VeroScriptMedia` con configurazione CMake a versione esatta `VeroScriptMediaConfig.cmake`. I test di contratto risiedono in [`Resources/Tests/MediaContractTests.cpp`](../../../Tests/MediaContractTests.cpp) (`VeroScriptMediaContractTests`).

I confini condivisi dei provider, i requisiti di ricompilazione, la verifica e la gestione delle risorse legali sono descritti in [Manutenzione multimediale](../../../../../../../Resources/Docs/Developer/it-IT/multimedia.md).

- [CMakeLists.txt](../../../../CMakeLists.txt)
- [README](../../../../README.md)
- [Guida utente](../../User/it-IT/index.md)
- [Standard](../../../../../../../Resources/Docs/Standards/it-IT/GENERAL.md)

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/Developer/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
