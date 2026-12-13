# GUI

Gui detiene alberi di widget, builder, attributi, eventi e ML/CSS. RmlUi è un’implementazione di layout e rendering selezionata separatamente.

- [Framework e integrazione RmlUi](Reference/Framework.md)
- [Markup e stili](Reference/Markup.md)

`vs-gui` / `vs-rmlui`. CMake: `VeroScriptGui` / `VeroScriptRmlUi`; VS: `VS::Gui`.

[VS Code](../../../../../../../Extensions/Editor/VSCode/VeroScriptGuiVSCode/Resources/Docs/User/it-IT/index.md) · [JetBrains GUI](../../../../../../../Extensions/Editor/JetBrains/VeroScriptGuiJetBrains/Resources/Docs/User/it-IT/index.md)

`gui-compile` richiede il supporto Application e produce il contenitore applicativo ZIP standard `.vsapp`. Contiene il descrittore di avvio e l’immagine GUI preparata, inclusi i relativi metadati delle risorse e gli asset incorporati esplicitamente. GUI check/preview e i normali comandi CLI check/run/inspect leggono lo stesso contenitore. Per eseguire un file `.vsapp` GUI nel Runtime autonomo, installare e abilitare `vs-gui` e i pacchetti backend compatibili richiesti nell’ambiente del progetto. Ricompilare i precedenti file `.vsapp` GUI grezzi. I backend seguono la politica di selezione dei servizi dell’ambiente installato; le opzioni di host, progetto e comando possono sovrascriverla. Gli editor non codificano RmlUi in modo rigido. [Gestore di pacchetti](../../../../../../../VeroScriptPackageManager/Resources/Docs/User/it-IT/index.md)

[Tutorial: Collezioni, navigazione e finestre di dialogo](../../../../../../../Resources/Docs/Tutorials/it-IT/toolchain/24-gui-collections.md)

Le regole unificate di selezione automatica, esplicita e disabilitata sono documentate in [Selezione dei backend di servizio](../../../../../../../VeroScript/Resources/Docs/User/it-IT/introduction.md#backend-selection).

## Interazioni desktop, controlli, multi-finestra ed estensibilità (0.6.1)

- **Trascinamento di file desktop, finestre di dialogo file asincrone e servizi di piattaforma**: Platform, SDL3 e GUI supportano `DropFiles` multi-file (con coordinate logiche opzionali, fallback a livello di finestra, ambito modale e rilascio testo separato), finestre di dialogo asincrone con finestra padre Apri/Salva/Cartella (`Context::ShowFileDialog`, `FileDialogOptions`, `FileDialogResult`) con instradamento per generazione del provider/finestra/tipo/requestId e collegamento dei servizi desktop su `Context` (appunti tipizzati, stato finestra, scala schermo, tema di sistema, movimento ridotto/contrasto elevato, apri/mostra/stampa file, area di notifica, barra dei menu nativa, notifiche e drag-out dei file).
- **Comandi, focus, controlli e selezione multipla verificata**: comandi e scorciatoie in-finestra (nel rispetto di consumo tasti, IME, ambito debole scaduto e ambito modale), menu contestuali da clic destro/tastiera, etichette modulo (`label-for`), `tab-index` locale, `initial-focus`/`default-action`/`cancel-action` modali, selezione multipla virtualizzata verificata (`SelectionMode`, `SelectedKeys`, `SelectedKeysChanged`) su `ListView`, `TableView` e `TreeView` (preservando la compatibilità con la selezione singola `SelectedKey`), `OnComplete` delle animazioni (`Completed`/`Cancelled`/`Replaced`), `CheckBox` a tre stati, `ProgressBar` indeterminata, `ComboBox` ricercabile, `FormField`, `ToolTip` da focus tastiera (`OpenOnFocus`) e `ResolveDescription`.
- **Tabelle, virtualizzazione, griglia responsiva, gesti e controlli workbench**: ridimensionamento/riordino colonne, modifica inline delle celle, ordinamento-filtro-raggruppamento tipizzato e colonne bloccate su `TableView`; righe virtuali ad altezza variabile, virtualizzazione `TreeView` (`SetVirtualTree`) e attributi ML dichiarativi `bind:items`/`item-template`/`row-height`/`overscan`; `Grid` responsiva per moduli (`FGridTrack`, `FGridBreakpoint`, `ColumnSpan`/`RowSpan`); animazioni con trasformazioni 2D con hit-testing inverso, pinch/rotazione touch su `ImagePreview` (`PinchGesture`) e `transition` VSWCSS dichiarativa; `DatePicker`, `TimePicker`, `ColorPicker`, `RichText`, `ToolBar`, `StatusBar`, `DockPanel` e `DockWorkspace` (`SerializeLayout`/`RestoreLayout`).
- **Multi-finestra, DnD, accessibilità, strumenti, CSS esterno ed estensioni**: `Gui::FApplication` multi-finestra, DnD in-finestra con puntatore/tastiera (`FInWindowDragDropSession`) e migrazione pannelli tra finestre (`FCrossWindowPanelMigrator`), snapshot semantico di accessibilità (`CaptureAccessibilitySnapshot`) e bridge Win64 UIA (`FWin32UiaBridge`), `gui-preview --inspect` e sincronizzazione JetBrains GUI, registrazione/riproduzione deterministica per regressione (`FGuiRecorder`/`FGuiReplayer`), `SwitchResourceSnapshot` / `SwitchResourceSnapshotAtomic` atomici con hot reload di `.vswcss` esterni senza ricompilazione degli script, bridge dinamico per estensioni `vs-gui-*` (`VeroScriptGuiExtensionBridge.h`), disegno condiviso di texture esterne (`FExternalTextureSurface`, `FPaintContext::DrawTexture`) e `FContext::SetWakeupCallback`, oltre alla modifica per grafemi O(1) Unicode 17.0.0 UAX #29.

- **Moduli di estensione GUI opzionali (`vs-gui-media`, `vs-gui-cef`, `vs-gui-webview`)**: installati indipendentemente sopra il bridge dinamico per estensioni `vs-gui-*` (predefinito `OFF` in CMake per mantenere snelle le build GUI di base): `vs-gui-media` (`VeroScriptGuiMedia`, supportato da `VeroScriptMedia` + `VeroScriptMediaGStreamer`) fornisce widget per la riproduzione multimediale; `vs-gui-cef` (`VeroScriptGuiCEF`, supportato da `VeroScriptCEF`) fornisce rendering Chromium off-screen con disegno condiviso di texture esterne e bridge JS; `vs-gui-webview` (`VeroScriptGuiWebView`, supportato da `VeroScriptWebView` + `VeroScriptWebViewBackend`) fornisce viste web native del sistema operativo (Windows WebView2, macOS WKWebView, Linux WebKitGTK).

<!-- docs-navigation -->

---

[Documentazione utente](../../../../../../../Resources/Docs/User/it-IT/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
