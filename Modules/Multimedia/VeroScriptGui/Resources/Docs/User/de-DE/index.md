# GUI

Gui verantwortet Widget-Bäume, Builder, Attribute, Ereignisse sowie ML/CSS. RmlUi ist eine separat ausgewählte Layout- und Rendering-Implementierung.

- [Framework und RmlUi-Integration](Reference/Framework.md)
- [Markup und Stile](Reference/Markup.md)

`vs-gui` / `vs-rmlui`. CMake: `VeroScriptGui` / `VeroScriptRmlUi`; VS: `VS::Gui`.

[VS Code](../../../../../../../Extensions/Editor/VSCode/VeroScriptGuiVSCode/Resources/Docs/User/de-DE/index.md) · [JetBrains GUI](../../../../../../../Extensions/Editor/JetBrains/VeroScriptGuiJetBrains/Resources/Docs/User/de-DE/index.md)

`gui-compile` erfordert Application-Unterstützung und erzeugt den standardmäßigen ZIP-Anwendungscontainer `.vsapp`. Dieser enthält den Start-Deskriptor und das gebackene GUI-Image einschließlich seiner Ressourcenmetadaten und explizit eingebetteten Assets. GUI-Check/Preview und gewöhnliche CLI-Befehle (`check`/`run`/`inspect`) lesen denselben Container. Um eine GUI-`.vsapp`-Datei in der eigenständigen Runtime auszuführen, installieren und aktivieren Sie `vs-gui` sowie die erforderlichen kompatiblen Backend-Pakete in der Projektumgebung. Kompilieren Sie ältere rohe GUI-`.vsapp`-Dateien neu. Backends folgen der Dienstauswahlrichtlinie der installierten Umgebung; Host-, Projekt- und Befehlsoptionen können sie überschreiben. Editoren codieren RmlUi nicht fest ein. [Paketmanager](../../../../../../../VeroScriptPackageManager/Resources/Docs/User/de-DE/index.md)

[Tutorials: Sammlungen, Navigation und Dialoge](../../../../../../../Resources/Docs/Tutorials/de-DE/toolchain/24-gui-collections.md)

Einheitliche Regeln für die automatische, explizite und deaktivierte Auswahl sind unter [Auswahl von Dienst-Backends](../../../../../../../VeroScript/Resources/Docs/User/de-DE/introduction.md#backend-selection) dokumentiert.

## Desktop-Interaktionen, Steuerelemente, Multi-Window & Erweiterbarkeit (0.6.1)

- **Desktop-Datei-Drop, asynchrone Dateidialoge & Plattformdienste**: Platform, SDL3 und GUI unterstützen Mehrfachdatei-`DropFiles` (mit optionalen logischen Koordinaten, Fenster-Fallback, Modal-Scoping und separatem Text-Drop), asynchrone übergeordnete Öffnen-/Speichern-/Ordner-Dialoge (`Context::ShowFileDialog`, `FileDialogOptions`, `FileDialogResult`) mit Routing über Provider-Generation, Fenster-ID, Dialogtyp und `RequestId` sowie die Anbindung von `Context`-Desktop-Diensten (typisierte Zwischenablage, Fensterzustand, Anzeigeskalierung, Systemdesign, reduzierte Bewegung/hoher Kontrast, Datei öffnen/anzeigen/drucken, Infobereich/Tray, native Menüleiste, Benachrichtigungen und Datei-Drag-out).
- **Befehle, Fokus, Steuerelemente & verifizierte Mehrfachauswahl**: Fensterinterne Befehle und Tastenkürzel (unter Berücksichtigung von Tastenverbrauch, IME, abgelaufenem schwachem Geltungsbereich und Modal-Geltungsbereich), Kontextmenüs per Rechtsklick/Tastatur, Formularbeschriftungen (`label-for`), lokaler `tab-index`, modales `initial-focus`/`default-action`/`cancel-action`, verifizierte virtualisierte Mehrfachauswahl (`SelectionMode`, `SelectedKeys`, `SelectedKeysChanged`) für `ListView`, `TableView` und `TreeView` (bei Wahrung der `SelectedKey`-Kompatibilität für Einzelauswahl), Animations-`OnComplete` (`Completed`/`Cancelled`/`Replaced`), dreistufige `CheckBox`, unbestimmte `ProgressBar`, durchsuchbare `ComboBox`, `FormField`, tastaturfokus-gesteuerter `ToolTip` (`OpenOnFocus`) und `ResolveDescription`.
- **Tabellen, Virtualisierung, responsives Raster, Gesten & Workbench-Steuerelemente**: `TableView`-Spaltengrößenänderung/-Neuanordnung/Inline-Zellenbearbeitung/typisierte Sortierung, Filterung und Gruppierung sowie fixierte Spalten; virtualisierte Zeilen mit variabler Höhe, `TreeView`-Virtualisierung (`SetVirtualTree`) sowie deklaratives ML `bind:items`/`item-template`/`row-height`/`overscan`; responsives Formular-`Grid` (`FGridTrack`, `FGridBreakpoint`, `ColumnSpan`/`RowSpan`); 2D-Transformationsanimationen mit inversem Hit-Testing, `ImagePreview`-Touch-Pinch/Drehen (`PinchGesture`) und deklaratives VSWCSS-`transition`; `DatePicker`, `TimePicker`, `ColorPicker`, `RichText`, `ToolBar`, `StatusBar`, `DockPanel` und `DockWorkspace` (`SerializeLayout`/`RestoreLayout`).
- **Multi-Window, Drag-and-Drop, Barrierefreiheit, Tooling, externes CSS & Erweiterungen**: Multi-Window-`Gui::FApplication`, fensterinternes Zeiger-/Tastatur-Drag-and-Drop (`FInWindowDragDropSession`) und fensterübergreifende Panel-Migration (`FCrossWindowPanelMigrator`), Barrierefreiheits-Semantik-Snapshot (`CaptureAccessibilitySnapshot`) und Win64-UIA-Brücke (`FWin32UiaBridge`), `gui-preview --inspect` & JetBrains-GUI-Synchronisierung, deterministische Regressionsaufzeichnung/-wiedergabe (`FGuiRecorder`/`FGuiReplayer`), atomares `SwitchResourceSnapshot` / `SwitchResourceSnapshotAtomic` mit Hot-Reload externer `.vswcss`-Dateien ohne Skript-Neukompilierung, dynamische `vs-gui-*`-Erweiterungsbrücke (`VeroScriptGuiExtensionBridge.h`), gemeinsames Zeichnen externer Texturen (`FExternalTextureSurface`, `FPaintContext::DrawTexture`) und `FContext::SetWakeupCallback` sowie Unicode-17.0.0-UAX-#29-O(1)-Graphem-Bearbeitung.

- **Optionale GUI-Erweiterungsmodule (`vs-gui-media`, `vs-gui-cef`, `vs-gui-webview`)**: Werden unabhängig auf der dynamischen `vs-gui-*`-Erweiterungsbrücke installiert (in CMake standardmäßig `OFF`, damit Basis-GUI-Builds schlank bleiben): `vs-gui-media` (`VeroScriptGuiMedia`, unterstützt durch `VeroScriptMedia` + `VeroScriptMediaGStreamer`) stellt Medienwiedergabe-Widgets bereit; `vs-gui-cef` (`VeroScriptGuiCEF`, unterstützt durch `VeroScriptCEF`) bietet Off-Screen-Chromium-Rendering mit gemeinsamem Zeichnen externer Texturen und JS-Brücke; `vs-gui-webview` (`VeroScriptGuiWebView`, unterstützt durch `VeroScriptWebView` + `VeroScriptWebViewBackend`) stellt native Betriebssystem-WebViews bereit (Windows WebView2, macOS WKWebView, Linux WebKitGTK).

<!-- docs-navigation -->

---

[Benutzerdokumentation](../../../../../../../Resources/Docs/User/de-DE/index.md)

[en-US](../en-US/index.md) · [de-DE](index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
