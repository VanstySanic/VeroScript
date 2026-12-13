# GUI

Gui owns widget trees, builders, attributes, events and ML/CSS. RmlUi is a separately selected layout and rendering implementation.

- [Framework and RmlUi integration](Reference/Framework.md)
- [Markup and styles](Reference/Markup.md)

`vs-gui` / `vs-rmlui`. CMake: `VeroScriptGui` / `VeroScriptRmlUi`; VS: `VS::Gui`.

[VS Code](../../../../../../../Extensions/Editor/VSCode/VeroScriptGuiVSCode/Resources/Docs/User/en-US/index.md) · [JetBrains GUI](../../../../../../../Extensions/Editor/JetBrains/VeroScriptGuiJetBrains/Resources/Docs/User/en-US/index.md)

`gui-compile` requires Application support and produces the standard ZIP `.vsapp` application container. It contains the startup descriptor and the baked GUI image, including its resource metadata and explicitly embedded assets. GUI check/preview and ordinary CLI check/run/inspect read the same container. To run a GUI `.vsapp` in the standalone Runtime, install and enable `vs-gui` and the required compatible backend packages in the project environment. Recompile earlier raw GUI `.vsapp` files. Backends follow the installed environment’s service-selection policy; host, project and command options can override it. Editors do not hardcode RmlUi. [Package manager](../../../../../../../VeroScriptPackageManager/Resources/Docs/User/en-US/index.md)

[Tutorials: Collections, navigation and dialogs](../../../../../../../Resources/Docs/Tutorials/en-US/toolchain/24-gui-collections.md)

Unified automatic, explicit and disabled selection rules are documented in [Service backend selection](../../../../../../../VeroScript/Resources/Docs/User/en-US/introduction.md#backend-selection).

## Desktop interactions, controls, multi-window & extensibility (0.6.1)

- **Desktop file drop, async file dialogs & platform services**: Platform, SDL3, and GUI support multi-file `DropFiles` (with optional logical coordinates, window-level fallback, modal scoping, and separate text drop), asynchronous parented Open/Save/Folder dialogs (`Context::ShowFileDialog`, `FileDialogOptions`, `FileDialogResult`) with provider-generation/window/kind/requestId routing, and `Context` desktop service wiring (typed clipboard, window state, display scale, system theme, reduced-motion/high-contrast, open/reveal/print file, tray, native menu bar, notifications, and file drag-out).
- **Commands, focus, controls & verified multi-select**: In-window commands and shortcuts (respecting key consumption, IME, expired weak scope, and modal scope), right-click/keyboard context menus, form labels (`label-for`), local `tab-index`, modal `initial-focus`/`default-action`/`cancel-action`, verified virtualized multi-select (`SelectionMode`, `SelectedKeys`, `SelectedKeysChanged`) on `ListView`, `TableView`, and `TreeView` (preserving single-select `SelectedKey` compatibility), animation `OnComplete` (`Completed`/`Cancelled`/`Replaced`), tri-state `CheckBox`, indeterminate `ProgressBar`, searchable `ComboBox`, `FormField`, keyboard-focus `ToolTip` (`OpenOnFocus`), and `ResolveDescription`.
- **Tables, virtualization, responsive grid, gestures & workbench controls**: `TableView` column resize/reorder/inline cell editing/typed sort-filter-group and pinned columns; variable-height virtual rows, `TreeView` virtualization (`SetVirtualTree`), and declarative ML `bind:items`/`item-template`/`row-height`/`overscan`; responsive Form `Grid` (`FGridTrack`, `FGridBreakpoint`, `ColumnSpan`/`RowSpan`); 2D transform animations with inverse hit-testing, `ImagePreview` touch pinch/rotate (`PinchGesture`), and declarative VSWCSS `transition`; `DatePicker`, `TimePicker`, `ColorPicker`, `RichText`, `ToolBar`, `StatusBar`, `DockPanel`, and `DockWorkspace` (`SerializeLayout`/`RestoreLayout`).
- **Multi-window, DnD, accessibility, tooling, external CSS & extensions**: Multi-window `Gui::FApplication`, in-window pointer/keyboard DnD (`FInWindowDragDropSession`) and cross-window panel migration (`FCrossWindowPanelMigrator`), accessibility semantics snapshot (`CaptureAccessibilitySnapshot`) and Win64 UIA bridge (`FWin32UiaBridge`), `gui-preview --inspect` & JetBrains GUI sync, deterministic regression record/replay (`FGuiRecorder`/`FGuiReplayer`), atomic `SwitchResourceSnapshot` / `SwitchResourceSnapshotAtomic` with zero-script-recompile external `.vswcss` hot reload, dynamic `vs-gui-*` extension bridge (`VeroScriptGuiExtensionBridge.h`), shared external texture painting (`FExternalTextureSurface`, `FPaintContext::DrawTexture`) and `FContext::SetWakeupCallback`, plus Unicode 17.0.0 UAX #29 O(1) grapheme editing.

- **Optional GUI extension modules (`vs-gui-media`, `vs-gui-cef`, `vs-gui-webview`)**: Installed independently on top of the dynamic `vs-gui-*` extension bridge (default `OFF` in CMake so base GUI builds stay lean): `vs-gui-media` (`VeroScriptGuiMedia`, backed by `VeroScriptMedia` + `VeroScriptMediaGStreamer`) provides media playback widgets; `vs-gui-cef` (`VeroScriptGuiCEF`, backed by `VeroScriptCEF`) provides off-screen Chromium rendering with shared external texture painting and JS bridging; `vs-gui-webview` (`VeroScriptGuiWebView`, backed by `VeroScriptWebView` + `VeroScriptWebViewBackend`) provides native OS web views (Windows WebView2, macOS WKWebView, Linux WebKitGTK).

<!-- docs-navigation -->

---

[User documentation](../../../../../../../Resources/Docs/User/en-US/index.md)

[en-US](index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
