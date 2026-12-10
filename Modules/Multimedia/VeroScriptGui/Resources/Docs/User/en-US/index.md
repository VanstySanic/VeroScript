# GUI

Gui owns widget trees, builders, attributes, events and ML/CSS. RmlUi is a separately selected layout and rendering implementation.

- [Framework and RmlUi integration](Reference/Framework.md)
- [Markup and styles](Reference/Markup.md)

`vs-gui` / `vs-rmlui`. CMake: `VeroScriptGui` / `VeroScriptRmlUi`; VS: `VS::Gui`.

[VS Code](../../../../../../../Extensions/Editor/VSCode/VeroScriptGuiVSCode/Resources/Docs/User/en-US/index.md) · [JetBrains GUI](../../../../../../../Extensions/Editor/JetBrains/VeroScriptGuiJetBrains/Resources/Docs/User/en-US/index.md)

`gui-compile` requires Application support and produces the standard ZIP `.vsapp` application container. It contains the startup descriptor and the baked GUI image, including its resource metadata and explicitly embedded assets. GUI check/preview and ordinary CLI check/run/inspect read the same container. To run a GUI `.vsapp` in the standalone Runtime, install and enable `vs-gui` and the required compatible backend packages in the project environment. Recompile earlier raw GUI `.vsapp` files. Backends follow the installed environment’s service-selection policy; host, project and command options can override it. Editors do not hardcode RmlUi. [Package manager](../../../../../../../VeroScriptPackageManager/Resources/Docs/User/en-US/index.md)

[Tutorials: Collections, navigation and dialogs](../../../../../../../Resources/Docs/Tutorials/en-US/toolchain/24-gui-collections.md)

Unified automatic, explicit and disabled selection rules are documented in [Service backend selection](../../../../../../../VeroScript/Resources/Docs/User/en-US/introduction.md#backend-selection).

## Desktop interactions, base controls & Unicode 17.0.0 text editing (0.5.1)

- **Desktop file drop & native file dialogs**: Platform, SDL3, and GUI support multi-file desktop drop (with optional logical coordinates, window-level fallback, modal scoping, and separate text drop) plus asynchronous parented Open/Save/Folder native file dialogs.
- **Base keyboard & selection interactions**: Added in-window commands and shortcuts (respecting key consumption, IME, and modal scope), right-click/keyboard context menus, form labels (`LabelFor`/`SetLabelTarget`) and local `TabIndex` ordering, modal `Dialog` initial focus and default/cancel actions, and a shared virtualized multi-select model for `ListView`, `TableView`, and `TreeView`.
- **Unicode 17.0.0 UAX #29 Extended Grapheme Cluster editing**: Text editing and cursor navigation in `TextBox` and `TextArea` operate on Unicode 17.0.0 extended grapheme clusters (aligned with SheenBidi 3.0.0) while preserving logical codepoint `Select(start, end)` intervals.
- **Atomic resource snapshot switching**: `FContext::SwitchResourceSnapshot` validates and swaps resource snapshots atomically with rollback on failure.

<!-- docs-navigation -->

---

[User documentation](../../../../../../../Resources/Docs/User/en-US/index.md)

[en-US](index.md) · [fr-FR](../fr-FR/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
