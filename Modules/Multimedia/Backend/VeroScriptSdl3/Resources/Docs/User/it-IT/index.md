# VeroScriptSdl3 — Foundation

Gli host script devono selezionare esplicitamente un backend VM; la registrazione dei binding Platform, Graphics o Audio non ne seleziona alcuno. Eseguire l’host di esempio da sorgenti con `VeroScriptVisualExample --vm-backend <VM-library-or-directory> program.vs`. `--check program.vs` convalida gli script ordinari senza una VM. Quando viene fornita una VM, l’esempio passa la stessa factory alla compilazione e all’esecuzione in modo che i processori di compilazione degli script usino il backend selezionato. Gli SDK di servizio nativi rimangono indipendenti dalle implementazioni VM.

Il backend SDL3 utilizza SDL 3.4.18 e l’ID provider `sdl3`. Fornisce `platform/sdl3`, oltre a `graphics/sdl3` e `audio/sdl3` quando tali capacità sono incluse nel pacchetto installato. Platform, Graphics e Audio condividono il runtime SDL.

La registrazione non inizializza SDL. Creare e utilizzare i servizi sul thread principale/proprietario dell’applicazione. Anche il rendering offscreen richiede un driver video/grafico utilizzabile. Le risorse conservate mantengono attivo il provider; svuotare la coda di rilascio sul thread proprietario prima dello spegnimento. La disponibilità dipende dalle capacità installate, dal sistema operativo e dal dispositivo.

## Uso dell’SDK nativo installato

```cmake
find_package(VeroScriptSdl3 0.8.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Sdl3)
```

`VeroScript::Platform`, `VeroScript::Graphics`, `VeroScript::Sdl3`; `VeroScript::PlatformBindings` / `VeroScript::GraphicsBindings` → `VeroScript::Core`.

Vedere [VeroScriptGraphics — Risorse e disegno 2D](../../../../../../VeroScriptGraphics/Resources/Docs/User/it-IT/index.md#graphics-service-contract).

Vedere [VeroScriptGraphics — Risorse e disegno 2D — Uso dell’SDK nativo installato](../../../../../../VeroScriptGraphics/Resources/Docs/User/it-IT/index.md#vertex-color-mode).

## Dispositivi di input

[Platform: Dispositivi di input multipli](../../../../../../VeroScriptPlatform/Resources/Docs/User/it-IT/index.md)

Vedere [VeroScriptPlatform — Foundation — Dispositivi di input multipli](../../../../../../VeroScriptPlatform/Resources/Docs/User/it-IT/index.md#input-device-snapshots).

Disconnessione, cambi di focus/ciclo di vita e distruzione della finestra cancellano i tasti/contatti interessati, emettendo rilasci/annullamenti sintetici prima dell’evento del motivo. `ClearInputState(windowId)` azzera una finestra, o tutte con zero, scarta l’input normalizzato in coda per quell’ambito ed emette `InputStateReset`. Un reset inviato dall’host preserva l’ordine degli eventi successivi. Un reset globale sintetico segnala anche la perdita di notifiche: azzerare le catture locali e gli stati premuti e rieseguire l’enumerazione. I servizi esterni hanno stato indipendente alimentato dall’host. SDL riconcilia la topologia touch durante il pompaggio/enumerazione ogni 250 ms; le modifiche di tastiera/mouse seguono eventi SDL ordinati. I dispositivi penna dedicati sono esclusi da questa implementazione. Ricompilare insieme host nativi e provider.

Vedere [VeroScriptPlatform — Foundation — Dispositivi di input multipli](../../../../../../VeroScriptPlatform/Resources/Docs/User/it-IT/index.md#input-device-snapshots).

La versione fissata di SDL deduplica le transizioni della tastiera utilizzando lo stato globale degli scan code. Più tastiere fisiche che tengono premuto lo stesso tasto possono produrre una ripetizione apparente e un rilascio mancante. Gli ID sorgente o la modalità tastiera raw non garantiscono uno stato fisico completo per singola tastiera. Gli snapshot di Platform tracciano accuratamente il flusso di eventi recapitato; usare un host esterno con transizioni di dispositivo complete quando è richiesta tale garanzia fisica.

## Finestre host, cursori e cattura

`Window.SetCursor(Cursor,bool visible)`, `SetMouseCapture(bool)`, `HasMouseCapture()` e `IsBorrowed()` sono disponibili tramite l’adattatore comune. `Service.SupportsSystemCursor`/`SupportsMouseCapture`/`SupportsBorrowedWindows` annunciano il supporto dell’API; un driver nativo può comunque rifiutare un’operazione. La cattura SDL richiede che la finestra possieda sia il focus del mouse sia quello della tastiera. Perdita di focus, occultamento, riduzione a icona, passaggio in background, chiusura e reset dell’input rilasciano la cattura. La configurazione del cursore si applica mentre la finestra ha il focus del mouse o possiede la cattura; l’uscita ripristina il cursore visibile predefinito a meno che il trascinamento non mantenga la cattura. Gli host devono coordinare la proprietà globale di cursore/cattura SDL. `IService.AttachWindow` in C++ accetta `FBorrowedWindowOptions` con `HandleKind="sdl3.window"`, l’indirizzo attendibile `SDL_Window` e un `Owner` condiviso non nullo. Gli indirizzi non sono esposti agli script. `Close` annulla la registrazione del wrapper senza distruggere la finestra nativa; la distruzione nativa invalida il wrapper e cancella l’input osservato. Chiudere le superfici grafiche prima che l’host distrugga la finestra. `Owner` viene conservato finché il rilascio del wrapper non viene distrutto; non può impedire a un host di distruggere esplicitamente in anticipo la finestra nativa.

I cursori di sistema richiedono un cursore predefinito nativo. La versione inclusa di SDL annuncia la cattura esplicita solo per `windows`, `cocoa` e `x11`. Gli altri driver mantengono la cattura logica della GUI senza richiedere una cattura SDL non supportata.

<a id="host-window-retirement"></a>

Il backend SDL rilascia la propria richiesta GPU sulla finestra durante l’evento nativo di distruzione, incluso il rilascio in sospeso di superfici da thread esterni; un `Close` successivo rimane idempotente. Questa osservazione richiede che `SDL_EVENT_WINDOW_DESTROYED` resti abilitato e non filtrato. Gli host che sopprimono tale evento devono chiudere superfici e wrapper prima di distruggere la finestra nativa.

## Selezione dell’API grafica e lavoro asincrono

<a id="sdl-graphics-drivers"></a>

Selezionare un driver disponibile nel provider installato: `direct3d11` o `direct3d11-warp` su Windows, `opengl` (3.3 core), `opengles` (ES 3.0) oppure `webgpu` opzionale. `SDL_GPU` fornisce Direct3D 12, Vulkan o Metal dove supportato. Interrogare il servizio selezionato e gestire come errore un driver non disponibile.

Creare finestre compatibili con `FWindowOptions.GraphicsApi` o `Service.CreateWindowForGraphics(title,width,height,visible,graphicsApi)`. L’hint deve corrispondere all’API scelta; le finestre prese in prestito devono essere già compatibili.

Per Android e per il driver opzionale `opengles` su iOS/iPadOS/tvOS, creare esattamente una finestra Platform compatibile con `GraphicsApi="opengles"` prima di creare il dispositivo. I contesti EGL Android possono conservare tale finestra in modo indipendente, per cui il ripristino può preparare una sostituzione mentre il vecchio dispositivo resta attivo; solo una superficie alla volta può detenere la presentazione. UIKit conserva un solo contesto per la finestra. I dispositivi accettano superfici solo per la finestra che conservano. Chiudere superfici e risorse prima dei dispositivi/finestre; la chiusura della finestra invalida i suoi dispositivi. Il driver predefinito `SDL_GPU` ha un percorso di hosting separato.

Vedere [VeroScriptGraphics — Risorse e disegno 2D — Selezione dell’API grafica e lavoro asincrono](../../../../../../VeroScriptGraphics/Resources/Docs/User/it-IT/index.md#asynchronous-requests).

Vedere [VeroScriptGraphics — Risorse e disegno 2D — Selezione dell’API grafica e lavoro asincrono](../../../../../../VeroScriptGraphics/Resources/Docs/User/it-IT/index.md#resource-retirement).

WebGPU richiede il runtime nativo o il port browser corrispondente e le relative note legali originali. Il lavoro nel browser richiede creazione asincrona e cessione per frame; il supporto nativo e quello browser vanno valutati separatamente per l’SDK e il target selezionati.

La selezione dell’API predefinita è condivisa da `CreateDevice` e `CreateDeviceAsync`. Una build nativa solo WebGPU con driver vuoto usa il percorso di richiesta asincrono. `Device.Poll` di DX11 rileva la rimozione e invalida le risorse del dispositivo; il ripristino richiede comunque la ricreazione degli asset. L’annullamento WebGPU è sicuro prima/dopo il completamento e se ripetuto; un `GetPixels` fallito preserva il proprio output.

## Controller e feedback

Vedere [VeroScriptPlatform — Foundation — Controller e feedback](../../../../../../VeroScriptPlatform/Resources/Docs/User/it-IT/index.md#controllers-and-feedback).

## Audio

Quando l’audio è incluso, il provider SDL fornisce `audio/sdl3` (`veroscript.audio`, 0.8.1). `CreateAudio` inizializza solo l’audio, condividendo il runtime SDL esistente. `VS::Audio` fornisce flussi di riproduzione/registrazione, snapshot dei dispositivi e modifiche aggregate della topologia, code PCM limitate e controllo di guadagno/pausa. La conversione nativa dei flussi gestisce frequenze di campionamento e canali; il modulo pubblico Audio decodifica RIFF/WAVE PCM/float non compressi senza dispositivo.

I flussi partono in pausa e sono indipendenti. Un overflow in registrazione cancella i dati non letti e mantiene il proprio flag; il thread audio non esegue callback script. Chiudere i flussi e svuotare la coda di rilascio sul thread proprietario. Un SDK Linux distribuito richiede un driver reale come ALSA/PulseAudio. I permessi del microfono e i gesti utente nel browser spettano all’host; la disponibilità dei dispositivi deve essere verificata sul target effettivo.

<a id="audio-event-pumping"></a>

Chiamare regolarmente `PollEvent()` o `GetDevices()` sul thread proprietario. L’adattatore SDL3 pompa le callback del thread principale e le notifiche native senza rimuovere gli eventi SDL dell’host, anche nelle applicazioni solo audio. Lo stato di connessione utilizza l’enumerazione live dei dispositivi; un formato conservato da un vecchio flusso non dimostra che il dispositivo sia online.

<a id="uikit-device-recovery"></a>

Su iOS/iPadOS/tvOS, il dispositivo `opengles` segnala `bDeviceRecovery == false` (`SupportsDeviceRecovery()` negli script). La sua finestra consente un solo contesto EAGL conservato, quindi non preparare una sostituzione accanto al vecchio dispositivo con `RecoverDevice`/`RecoverDeviceAsync`. Chiudere e rilasciare le vecchie superfici, risorse e dispositivo, svuotare la coda di rilascio sul thread proprietario, quindi creare un nuovo dispositivo e caricare di nuovo gli asset. Gli altri driver hanno capacità di dispositivo proprie; le regole di sostituzione EGL di Android non stabiliscono il supporto al ripristino su UIKit.

## Capacità desktop e integrazione host Android (0.6.1)

- **Appunti, finestre, tema e file (`PLAT-01..04`, `PLAT-06/07`)**: implementa appunti tipizzati (testo UTF-8, immagini PNG, percorsi file Windows `CF_HDROP`), massimizzazione/ripristino/schermo intero delle finestre e tracciamento `DisplayScale` per DPI misti, instradamento di eventi/finestre di dialogo multi-finestra, rilevamento del tema di sistema e di movimento ridotto/contrasto elevato, `OpenLocalFile`/`RevealLocalFile` e `PrintFile` opzionale (incluso Cocoa PDF `NSPrintOperation` su macOS).
- **Area di notifica Win64, barra dei menu nativa, notifiche e drag-out OLE (`PLAT-08..11`)**: fornisce icone di sistema Win64 `SDL_tray`, barre dei menu native Win32, notifiche desktop e drag-out OLE Win64 `DoDragDrop` per file in uscita.
- **Pinch trackpad Cocoa e host Android SDL3 (`PLAT-12`, `MOBILE-03`)**: traduce i gesti pinch del trackpad Cocoa di macOS in eventi `PinchGesture`. Le app GUI Android utilizzano direttamente l’host Java `SDLActivity` di SDL3 dai sorgenti Java SDL3 vendored/installati.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
