# VeroScriptPlatform — Foundation

Platform fornisce contratti per finestre, metriche logiche/pixel, tastiera, mouse, touch, testo UTF-8/IME e appunti. Le interfacce native non hanno dipendenze da Core o SDL; gli adattatori script opzionali espongono `VS::Platform`.

Le query script su capacità, metriche delle finestre e snapshot di input sono metodi `const` e funzionano con catture per valore in sola lettura. Il consumo di eventi, il reset dell’input e le modifiche alle finestre richiedono un ricevitore scrivibile; usare `mutable` o una cattura per riferimento scrivibile per tali callback.

Creare i servizi sul thread principale dell’applicazione. Pompare la coda nativa condivisa una sola volta, oppure usare la modalità esterna e inviare eventi normalizzati. Chiudere le superfici grafiche prima delle finestre. Svuotare la coda di rilascio delle risorse da thread esterni sul thread proprietario prima dello spegnimento.

## Uso dell’SDK nativo installato

```cmake
find_package(VeroScriptPlatform 0.7.1 EXACT CONFIG REQUIRED)
target_link_libraries(app PRIVATE VeroScript::Platform)
```

Le coordinate della finestra seguono la piattaforma nativa. `ScaleX`/`ScaleY` convertono le coordinate della finestra in pixel disegnabili; `DisplayScale` è la scala UI preferita in pixel. Possono differire. L’input indipendente dalla densità usa `guiX = windowX * ScaleX / DisplayScale`; il disegno usa `pixelX = guiX * DisplayScale`. Gli script interrogano `window.GetDisplayScale()`. Aggiornare le metriche quando cambiano le dimensioni in pixel o la scala dello schermo.

## Dispositivi di input multipli

<a id="input-device-snapshots"></a>

`service.GetInputDevices()` restituisce uno snapshot con `int64 Count` e `Get(index)`. Ogni dispositivo espone `Kind`, `DeviceId`, `Name`, `Aggregate` e `Connected`. `service.GetInputState(kind,id)` restituisce uno snapshot immutabile: `Device`, `KeyCount`, `PointerCount`, `Modifiers`, `GetKey(index)`, `GetPointer(index)`, `IsKeyDown(Key)` e `IsScanCodeDown(int)`. I campi dei tasti sono `Key/ScanCode/WindowId`; i campi dei puntatori sono `PointerId/WindowId/X/Y/Pressure/Buttons`. Gli indici sono verificati. Interrogare le capacità con `SupportsInputDevices/SupportsInputState/SupportsDeviceEvents()`.

Usare `(InputDeviceKind,DeviceId)` come identità; gli ID puntatore hanno ambito per dispositivo. `Kind` è `Unknown/Keyboard/Mouse/Touch/Joystick/Gamepad`. Gli ID pari a zero indicano esplicitamente input aggregato; l’enumerazione fisica non garantisce identità di eventi nativi per singolo mouse. Lo stato proviene dagli eventi consumati da questo servizio; pompare prima di interrogare. I bit dei modificatori dello snapshot descrivono i propri tasti modificatori premuti, senza lo stato dei blocchi di sistema. I cambi di dispositivo usano `InputDeviceAdded/Removed`; gli eventi espongono `DeviceKind`, `DeviceName`, `AggregateDevice`, `Synthetic`.

Disconnessione, cambi di focus/ciclo di vita e distruzione della finestra cancellano i tasti/contatti interessati, emettendo rilasci/annullamenti sintetici prima dell’evento del motivo. `ClearInputState(windowId)` azzera una finestra, o tutte con zero, scarta l’input normalizzato in coda per quell’ambito ed emette `InputStateReset`. Un reset inviato dall’host preserva l’ordine degli eventi successivi. Un reset globale sintetico segnala anche la perdita di notifiche: azzerare le catture locali e gli stati premuti e rieseguire l’enumerazione. I servizi esterni hanno stato indipendente alimentato dall’host. Il backend selezionato definisce il rilevamento nativo e le categorie di dispositivi supportate; consultare la relativa guida per le limitazioni sugli eventi fisici. Ricompilare insieme host nativi e provider.

Quando un dispositivo con ID diverso da zero si disconnette, anche l’input aggregato tenuto premuto dello stesso tipo viene rilasciato in modo conservativo: la sua origine fisica non può essere identificata. Altre pressioni aggregate richiedono input successivo per essere osservate di nuovo. Se cambia l’instradamento del rilascio o il layout dei tasti, il rilascio/annullamento sintetico azzera anche il proprietario originale della pressione.

`COMPONENTS Platform` → `VeroScript::Platform`; `COMPONENTS PlatformBindings` → `VeroScript::PlatformBindings` + `VeroScript::Core`.

## Finestre host, cursori e cattura

`Window.SetCursor(Cursor,bool visible)`, `SetMouseCapture(bool)`, `HasMouseCapture()` e `IsBorrowed()` sono disponibili tramite l’adattatore comune. `Service.SupportsSystemCursor`/`SupportsMouseCapture`/`SupportsBorrowedWindows` annunciano il supporto dell’API; un driver nativo può comunque rifiutare un’operazione. La cattura SDL richiede che la finestra possieda sia il focus del mouse sia quello della tastiera. Perdita di focus, occultamento, riduzione a icona, passaggio in background, chiusura e reset dell’input rilasciano la cattura. La configurazione del cursore si applica mentre la finestra ha il focus del mouse; l’uscita ripristina il cursore visibile predefinito. Gli host devono coordinare la proprietà globale di cursore/cattura SDL. `IService.AttachWindow` in C++ accetta `FBorrowedWindowOptions` con `HandleKind="sdl3.window"`, l’indirizzo attendibile `SDL_Window` e un `Owner` condiviso non nullo. Gli indirizzi non sono esposti agli script. `Close` annulla la registrazione del wrapper senza distruggere la finestra nativa; la distruzione nativa invalida il wrapper e cancella l’input osservato. Chiudere le superfici grafiche prima che l’host distrugga la finestra. `Owner` viene conservato finché il rilascio del wrapper non viene distrutto; non può impedire a un host di distruggere esplicitamente in anticipo la finestra nativa.

Vedere [VeroScriptSdl3 — Foundation — Finestre host, cursori e cattura](../../../../../Backend/VeroScriptSdl3/Resources/Docs/User/it-IT/index.md#host-window-retirement).

## Selezione dell’API grafica e lavoro asincrono

Creare finestre compatibili con `FWindowOptions.GraphicsApi` o `Service.CreateWindowForGraphics(title,width,height,visible,graphicsApi)`. L’hint deve corrispondere all’API scelta; le finestre prese in prestito devono essere già compatibili.

Vedere [VeroScriptGraphics — Risorse e disegno 2D — Selezione dell’API grafica e lavoro asincrono](../../../../../VeroScriptGraphics/Resources/Docs/User/it-IT/index.md#resource-retirement).

## Controller e feedback

<a id="controllers-and-feedback"></a>

`InputDeviceKind::Gamepad` espone gli slot standard `GamepadAxis` e `GamepadButton`; `Joystick` espone assi/pulsanti/hat grezzi a base zero. Un dispositivo fisico ha un solo flusso, selezionato dalla sua mappatura. Gli ID dispositivo sono identità di connessione diverse da zero, mai ID hardware aggregati o persistenti. I controller sono globali (`WindowId=0`); usare `(Kind,DeviceId)` e pompare prima di leggere gli snapshot. I cambi di mappatura rilasciano il vecchio layout e annunciano la sostituzione, quindi rieseguire l’enumerazione dopo le notifiche di topologia.

I dispositivi e gli eventi di connessione espongono `AxisCount`, `ButtonCount`, `HatCount`, `SupportsRumble` (in C++ `bRumble`). I gamepad standard hanno 6 slot di assi e 26 slot di pulsanti, inclusi controlli assenti su un modello particolare; i controlli assenti restano neutri. Gli snapshot nativi contengono `Axes`, `ControllerButtons`, `Hats` densi; gli script usano `GetAxis(int64)` / `GetGamepadAxis(GamepadAxis)`, `IsButtonDown(int64)` / `IsGamepadButtonDown(GamepadButton)`, `GetHat(int64)->Hat` e i tre conteggi. Gli indici sono verificati. Gli eventi `ControllerAxis`, `ControllerButtonDown/Up`, `ControllerHat` portano `Control` e `Value`. Gli assi sono normalizzati in `[-1,1]`, i grilletti mappati in `[0,1]`; non viene imposta alcuna zona morta. I valori degli hat usano l’enum pubblico `Hat`. Lo stato del pulsante deriva dal tipo di evento down/up.

`SupportsControllers()` e `SupportsRumble()` annunciano il supporto del servizio. Verificare `SupportsRumble` di ciascun dispositivo prima di chiamare `Rumble(kind,id,lowFrequency,highFrequency,int64 milliseconds)`. Le ampiezze devono essere valori finiti `0..1` e la durata `0..65535` ms. Una nuova chiamata sostituisce il feedback di quel dispositivo; durata zero o due ampiezze a zero lo arrestano. Dispositivi non supportati o disconnessi e chiamate da thread errato falliscono esplicitamente. Il metodo predefinito indipendente dal backend segnala non supportato.

Reset completo (`ClearInputState(0)`), background/chiusura, disconnessione, overflow delle notifiche e dismissione del servizio neutralizzano i controlli interessati e arrestano il feedback avviato da questo servizio. Perdita di focus, occultamento o riduzione a icona di una finestra gestita neutralizzano conservativamente anche i controller globali; un reset esplicito specifico di una finestra non azzera i controller globali. Rilasci di pulsanti mancanti o neutralizzazioni di assi/hat vengono sintetizzati prima dell’evento del motivo. SDL nativo può già fornire rilasci di disconnessione; questi non devono essere sintetici. Gli snapshot rimangono immutabili. I flussi esterni accettano metadati/input normalizzati dei controller senza aprire dispositivi nativi; questo provider SDL in modalità esterna non invia feedback nativo. I provider host possono implementare lo stesso contratto `Rumble`.

Verificare `SupportsControllers()` e le capacità di feedback di ciascun dispositivo. La disponibilità fisica dipende da sistema operativo, dispositivo e driver. La politica per l’input in background appartiene all’host. Giroscopi, touchpad dei controller, trackball ed effetti avanzati di force-feedback sono esclusi da questa interfaccia. Le risorse native e il feedback vengono rilasciati sul thread proprietario; continuare a svuotare la coda di rilascio prima dello scaricamento.

<a id="window-and-events"></a>

Gli host nativi includono `VeroScriptPlatformApi.h`: `IService` gestisce le operazioni di finestre/eventi, `IWindow` espone lo stato della finestra e `FInputDevice` / `FInputState` rappresentano snapshot di input. Gli ID sono identità opache, non indirizzi nativi. Una richiesta di chiusura è un evento; l’host decide quando chiudere. `PollEvent` separa il successo dell’operazione dalla disponibilità dell’evento e reimposta un risultato vuoto a `None`. `WaitEvent` accetta `0..50` millisecondi; gli host con pompa esterna gestiscono l’attesa e forniscono gli eventi tramite `SubmitEvent`. Le stringhe testo/IME sono UTF-8 di proprietà, mentre gli offset di selezione IME contano i caratteri Unicode. `ScanCode` è un codice di utilizzo USB HID pagina tastiera, oppure zero se non mappato. I codici dei pulsanti del mouse sono 1=sinistro, 2=centrale, 3=destro, 4=indietro, 5=avanti; la maschera dei pulsanti usa il bit N-1. Le aree di input testuale usano coordinate finestra native; il loro offset del cursore è orizzontale da X.

## Servizi di piattaforma desktop (0.6.1)

- **Appunti tipizzati (`PLAT-01`)**: `EClipboardFormat` (`Text`, `PngImage`, `FilePaths`) supporta testo UTF-8, immagini PNG ed elenchi di percorsi file (`CF_HDROP` su Windows) insieme alle query di disponibilità dei formati.
- **Stato della finestra, DPI misti e multi-finestra (`PLAT-02`, `PLAT-03`)**: `EWindowState` (`Normal`, `Minimized`, `Maximized`, `Fullscreen`), transizioni massimizza/ripristina/schermo intero, tracciamento `DisplayScale` per DPI misti e instradamento di eventi/finestre di dialogo multi-finestra.
- **Tema di sistema e preferenze di accessibilità (`PLAT-04`, `PLAT-05`)**: `ESystemTheme` (`Unknown`, `Light`, `Dark`) e `FAccessibilityPreferences` (`bHighContrast`, `bReducedMotion`) con segnalazione live delle modifiche; gli snapshot di accessibilità desktop si collegano a Win64 UI Automation (`FWin32UiaBridge`).
- **File locali, stampa, area di notifica, menu nativi, notifiche, drag-out e gesti (`PLAT-06..12`)**: `OpenLocalFile` / `RevealLocalFile`, `PrintFile` opzionale (`FPrintOptions`, `FPrintResult`, `EPrintStatus`), area di notifica (`FTrayOptions`, `FTrayMenuItem`, `FTrayActivation`), barra dei menu nativa della finestra (`FMenuItem`, `FMenuActivation`), notifiche desktop (`FNotificationOptions`, `FNotificationActivation`), drag-out nativo di file in uscita (`EFileDragEffect`, `FFileDragOutResult`) e gesti pinch del trackpad (`PinchGesture`). La disponibilità è condizionata dalle capacità di sistema operativo e provider.

<!-- docs-navigation -->

---

[VeroScript](../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
