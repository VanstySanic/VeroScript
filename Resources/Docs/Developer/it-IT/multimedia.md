# Manutenzione multimediale

Questa guida condivisa per manutentori definisce i confini dei provider e la procedura di verifica utilizzati nei moduli multimediali. Comportamento pubblico e API restano nella guida User di ciascun modulo; i dettagli di implementazione restano nella relativa guida Developer.

Mantenere gli header pubblici indipendenti da tipi di terze parti. I contratti generici appartengono al rispettivo modulo Media; librerie concrete e avvisi originali appartengono al backend selezionato. Preservare i contratti di errore/output e di proprietà durante l'aggiornamento di un provider. Ricompilare insieme provider e consumer dopo una modifica al contratto di servizio o all'identità Core.

Usare il punto di ingresso CMake del modulo e i test registrati dal relativo `CMakeLists.txt` quando l'esecuzione è consentita. Validare separatamente i consumer CMake installati, i consumer facoltativi script/provider nativo e ciascuna piattaforma dichiarata. I controlli statici di documentazione/risorse non certificano rendering, font, dispositivi, target mobile o integrazione IDE. Tenere le misurazioni temporanee fuori dalle guide User.

Preservare le licenze originali e gli inventari dei sorgenti fissati per ogni dipendenza ridistribuita. I testi legali di terze parti mantengono la propria lingua originale.

Per build da sorgenti che abilitano i binding Core, seguire [Selezione Core SDK](../../../../VeroScript/Resources/Docs/Developer/it-IT/build-and-assets.md#source-core-sdk-selection).

## Guide dei moduli

| Modulo | Utilizzo | Manutenzione |
| --- | --- | --- |
| VeroScriptPlatform | [User](../../../../Modules/Multimedia/VeroScriptPlatform/Resources/Docs/User/it-IT/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptPlatform/Resources/Docs/Developer/it-IT/index.md) |
| VeroScriptGraphics | [User](../../../../Modules/Multimedia/VeroScriptGraphics/Resources/Docs/User/it-IT/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptGraphics/Resources/Docs/Developer/it-IT/index.md) |
| VeroScriptAudio | [User](../../../../Modules/Multimedia/VeroScriptAudio/Resources/Docs/User/it-IT/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptAudio/Resources/Docs/Developer/it-IT/index.md) |
| VeroScriptImage | [User](../../../../Modules/Multimedia/VeroScriptImage/Resources/Docs/User/it-IT/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptImage/Resources/Docs/Developer/it-IT/index.md) |
| VeroScriptFont | [User](../../../../Modules/Multimedia/VeroScriptFont/Resources/Docs/User/it-IT/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptFont/Resources/Docs/Developer/it-IT/index.md) |
| VeroScriptGui | [User](../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/User/it-IT/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/Developer/it-IT/index.md) |
| VeroScriptSdl3 | [User](../../../../Modules/Multimedia/Backend/VeroScriptSdl3/Resources/Docs/User/it-IT/index.md) | [Developer](../../../../Modules/Multimedia/Backend/VeroScriptSdl3/Resources/Docs/Developer/it-IT/index.md) |
| VeroScriptStb | [User](../../../../Modules/Multimedia/Backend/VeroScriptStb/Resources/Docs/User/it-IT/index.md) | [Developer](../../../../Modules/Multimedia/Backend/VeroScriptStb/Resources/Docs/Developer/it-IT/index.md) |
| VeroScriptFontBackend | [User](../../../../Modules/Multimedia/Backend/VeroScriptFontBackend/Resources/Docs/User/it-IT/index.md) | [Developer](../../../../Modules/Multimedia/Backend/VeroScriptFontBackend/Resources/Docs/Developer/it-IT/index.md) |
| VeroScriptRmlUi | [User](../../../../Modules/Multimedia/Backend/VeroScriptRmlUi/Resources/Docs/User/it-IT/index.md) | [Developer](../../../../Modules/Multimedia/Backend/VeroScriptRmlUi/Resources/Docs/Developer/it-IT/index.md) |
| VeroScriptMedia | [User](../../../../Modules/Multimedia/VeroScriptMedia/Resources/Docs/User/it-IT/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptMedia/Resources/Docs/Developer/it-IT/index.md) |
| VeroScriptMediaGStreamer | [User](../../../../Modules/Multimedia/Backend/VeroScriptMediaGStreamer/Resources/Docs/User/it-IT/index.md) | [Developer](../../../../Modules/Multimedia/Backend/VeroScriptMediaGStreamer/Resources/Docs/Developer/it-IT/index.md) |
| VeroScriptCEF | [User](../../../../Modules/Multimedia/VeroScriptCEF/Resources/Docs/User/it-IT/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptCEF/Resources/Docs/Developer/it-IT/index.md) |
| VeroScriptWebView | [User](../../../../Modules/Multimedia/VeroScriptWebView/Resources/Docs/User/it-IT/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptWebView/Resources/Docs/Developer/it-IT/index.md) |
| VeroScriptWebViewBackend | [User](../../../../Modules/Multimedia/Backend/VeroScriptWebViewBackend/Resources/Docs/User/it-IT/index.md) | [Developer](../../../../Modules/Multimedia/Backend/VeroScriptWebViewBackend/Resources/Docs/Developer/it-IT/index.md) |
| VeroScriptGuiMedia | [User](../../../../Modules/Multimedia/VeroScriptGuiMedia/Resources/Docs/User/it-IT/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptGuiMedia/Resources/Docs/Developer/it-IT/index.md) |
| VeroScriptGuiCEF | [User](../../../../Modules/Multimedia/VeroScriptGuiCEF/Resources/Docs/User/it-IT/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptGuiCEF/Resources/Docs/Developer/it-IT/index.md) |
| VeroScriptGuiWebView | [User](../../../../Modules/Multimedia/VeroScriptGuiWebView/Resources/Docs/User/it-IT/index.md) | [Developer](../../../../Modules/Multimedia/VeroScriptGuiWebView/Resources/Docs/Developer/it-IT/index.md) |

L'installazione aggregata dei componenti GUI e di base utilizza ambiti `block(SCOPE_FOR VARIABLES ...)` di CMake 3.25+. Ripristinare ciascuna selezione di componente annidato propagando `CMAKE_INSTALL_MANIFEST_FILES` e `CMAKE_ABSOLUTE_DESTINATION_FILES`. Ciò mantiene intatti l'installazione delle dipendenze e il relativo inventario file attraverso i componenti annidati Gui/RmlUi/risorse; i consumer SDK installati e il filtraggio finale del rilascio restano controlli separati.

<!-- docs-navigation -->

---

[Manutenzione della documentazione](index.md)

[en-US](../en-US/multimedia.md) · [de-DE](../de-DE/multimedia.md) · [es-ES](../es-ES/multimedia.md) · [fr-FR](../fr-FR/multimedia.md) · [it-IT](multimedia.md) · [ja-JP](../ja-JP/multimedia.md) · [ko-KR](../ko-KR/multimedia.md) · [pt-BR](../pt-BR/multimedia.md) · [ru-RU](../ru-RU/multimedia.md) · [zh-CN](../zh-CN/multimedia.md) · [zh-TW](../zh-TW/multimedia.md)
