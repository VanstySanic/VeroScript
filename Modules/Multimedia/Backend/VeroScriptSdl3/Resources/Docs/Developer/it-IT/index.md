# VeroScriptSdl3

<a id="provider-boundary"></a>

I contratti pubblici di Platform/Graphics/Audio rimangono indipendenti da SDL e da Core. L’implementazione concreta SDL, il runtime, le opzioni driver e le note legali appartengono a VeroScriptSdl3. Convalidare i contratti corrispondenti, gli SDK installati/ricollocati, i lease del modulo e il rilascio sul thread proprietario quando si modificano i provider. I controlli sul codice sorgente non possono sostituire la verifica effettiva su dispositivo e piattaforma.

## Compilazione e hosting

```sh
cmake -S . -B build/visual -DVS_BUILD_VEROSCRIPT_EMBEDDED_ONLY=ON -DVEROSCRIPT_BUILD_MOBILE_ADAPTERS=OFF -DVEROSCRIPT_BUILD_VISUAL=ON
cmake --build build/visual --config Release
cmake --install build/visual --config Release --component VeroScriptVisual --prefix out/visual-sdk
```

## Manutenzione e verifica

`VEROSCRIPT_SDL3_GRAPHICS` seleziona la registrazione del servizio grafico. I suoi driver sono controllati indipendentemente da `VEROSCRIPT_SDL3_GPU`, `VEROSCRIPT_SDL3_D3D11`, `VEROSCRIPT_SDL3_OPENGL` e `VEROSCRIPT_SDL3_WEBGPU`; WebGPU è disattivato per impostazione predefinita (`OFF`). La selezione di controller e audio usa `VEROSCRIPT_SDL3_CONTROLLERS` e `VEROSCRIPT_SDL3_AUDIO`. WebGPU nativo usa la versione fissata wgpu-native v29.0.1.1 tramite `VEROSCRIPT_WEBGPU_ROOT`; WebGPU per browser usa il port Emdawn fissato. Tenere separati i risultati effettivi di convalida dal supporto alla compilazione.

<a id="sdl-audio-build"></a>

La build audio radice usa `VEROSCRIPT_BUILD_AUDIO=ON`; l’implementazione SDL usa inoltre `VEROSCRIPT_BUILD_SDL3=ON` e `VEROSCRIPT_SDL3_AUDIO=ON`. Anche il punto di ingresso foundation autonomo supporta Audio. Qualificare i driver Linux reali separatamente dalle fixture con dispositivi fittizi.

SDL3 detiene gli handle nativi e apre ogni controller una sola volta. `VEROSCRIPT_SDL3_CONTROLLERS=ON` (predefinito) abilita l’input joystick/gamepad; `OFF` rimuove il supporto nativo ai controller mentre lo stato normalizzato esterno rimane disponibile. L’audio è selezionabile separatamente con `VEROSCRIPT_SDL3_AUDIO`; fotocamera, `SDL_Renderer` e il sottosistema aptico separato restano disabilitati. Il backend preserva gli hint dell’host per l’input in background; la disponibilità effettiva e la vibrazione dipendono da sistema operativo, dispositivo e driver. Giroscopi, touchpad dei controller, trackball ed effetti avanzati di force-feedback sono esclusi da questa interfaccia. Gli handle nativi e il feedback attivo vengono rilasciati sul thread proprietario, anche dopo un rilascio finale da thread esterno. Continuare a svuotare la coda di rilascio prima dello scaricamento. Ricompilare insieme host, provider, binding e consumer SDK.

`VeroScriptSdl3ControllerTests` verifica gamepad virtuali SDL e joystick raw, enumerazione pre-connessa, hotplug, transizioni di mappatura, stato indipendente, normalizzazione, callback di vibrazione, parametri non validi, pulizia e rilascio sul thread proprietario. I test con backend in memoria e i test script SDL verificano lo stesso binding pubblico senza richiedere un controller fisico. Questi test non certificano tutti i controller fisici né i driver di dispositivi mobili, Apple o browser.

`VeroScriptSdl3OpenGl.cpp` utilizza il percorso host-window per `SDL_PLATFORM_ANDROID`, `SDL_PLATFORM_IOS` e `SDL_PLATFORM_TVOS`; richiede OpenGL ES ed esattamente una finestra Platform compatibile, senza finestra ausiliaria nascosta. Android conteggia i contesti EGL conservati separatamente dalle richieste di presentazione della superficie, così sostituzione e annullamento preservano il vecchio dispositivo fino al commit. UIKit mantiene la regola del contesto esclusivo. Inizializzare Android tramite l’integrazione nativa del thread eventi `SDLActivity`/`SDL_main` dell’host; la disponibilità della UI Java non equivale all’inizializzazione nativa sul thread proprietario SDL. Le altre piattaforme richiedono comunque l’inizializzazione sul thread principale dell’applicazione. Mantenere le operazioni su finestra, dispositivo, pompaggio eventi e rilascio sul thread proprietario richiesto. Qualificare separatamente il comportamento SDK e su dispositivo.

[README](../../../../README.md) · [Guida utente](../../User/it-IT/index.md)

I test con eventi sintetici aggirano la deduplicazione upstream di SDL.

`VEROSCRIPT_SDL3_GRAPHICS` è derivato dai driver grafici abilitati; configurare tali opzioni di driver invece di sovrascrivere questo valore derivato.

I renderer `SDL_GPU` riutilizzano le coppie di buffer vertici/indici dismesse entro 128 coppie / 8 MiB, ulteriormente limitate da `MaxGeometryBytes`. Lo spazio di caricamento viene riutilizzato; sia la mappatura dei trasferimenti sia i caricamenti di destinazione ruotano lo spazio ancora referenziato da operazioni GPU in coda. La chiusura del renderer rilascia lo spazio inattivo, mentre la geometria in sospeso mantiene le regole esistenti di proprietà e rilascio sul thread proprietario.

<a id="uikit-recovery-capability"></a>

Mantenere `Graphics/VeroScriptSdl3GraphicsBackend.cpp::GetCapabilities` allineato con la proprietà del contesto conservato: sotto `SDL_PLATFORM_IOS`/`SDL_PLATFORM_TVOS`, solo il driver `opengles` azzera `bDeviceRecovery`. Non dedurre il ripristino dall’ID del provider né dalle altre sette capacità abilitate. UIKit non può creare la sostituzione accanto al vecchio proprietario EAGL; i contesti conservati indipendentemente di Android usano un contratto diverso. La segnalazione delle capacità a runtime e la documentazione pubblica sul ripristino devono cambiare insieme.

<a id="native-provider-maintenance"></a>

Il sorgente del provider detiene i descrittori di servizio specifici di SDL e la query statica con nome `veroscript_sdl3_query`; le build con estensione nativa espongono `veroscript_extension_query`. Registrare solo i servizi e i driver grafici inclusi nella build, verificando indipendentemente ogni contratto pubblico e le capacità effettive. Mantenere input shader, dipendenze dei driver e lease del provider con SDL3 anziché nei contratti indipendenti dal backend. Convalidare rilevamento statico/dinamico, instradamento degli input, grafica, audio e rilascio sul thread proprietario rispetto a consumer corrispondenti; i controlli sintetici o con driver fittizi non certificano i dispositivi fisici.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/Developer/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
