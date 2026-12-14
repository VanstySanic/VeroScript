# Changelog

## 0.8.1

- Align the companion extension, bundled GUI schema, and Runtime verification with VeroScript 0.8.1 (`GUI-01`, `TOOL-01`, `MACRO-01`).
- Support Runtime 0.8.1 GUI preview, checking, `#export define` source detection, and single-pass portable package preparation workflows.

## 0.7.1

- Align the companion extension, bundled GUI schema, and Runtime verification with VeroScript 0.7.1 (`GUI-01..04`, `TOOL-01..03`, `L10N-11`).
- Support Runtime 0.7.1 GUI regression fixes for `ListView.BindVirtualData` rebinding, multi-selection state/notification consistency, table filter data replacement, and combo-box filter visibility/binding preservation.

## 0.6.1

- Align the companion extension and bundled built-in GUI schema with VeroScript 0.6.1 (`GUI-01..29`, `TOOL-05`, `L10N-02`).
- Add all 11 new 0.6.1 built-in GUI controls (`ColorPicker`, `DatePicker`, `DockPanel`, `DockWorkspace`, `FormField`, `ImagePreview`, `RichText`, `StatusBar`, `TableGroupHeader`, `TimePicker`, `ToolBar`) to `builtin.json` (53 controls total).
- Support Runtime 0.6.1 GUI preview workflows including `gui-preview --inspect` and external `.vswcss` hot reload.

## 0.5.1

- Align the companion extension and bundled GUI metadata with VeroScript 0.5.1.
- Include the 0.5.1 desktop file-drop routed events (`drop-position`, `drop-files`, `drop-text`, `drop-cancelled`) in the built-in GUI schema.

## 0.4.1

- Use the Runtime verified by the matching VeroScript extension for GUI check, compile and preview tasks.
- Include the VeroScript 0.4.1 built-in GUI metadata.

## 0.3.1

- Make unsaved `.vswml` edits available to the language server for scripts in the same project.
- Retain native markup diagnostics and suppress duplicate structural messages.

## 0.2.1

- Align the bundled schema and GUI tooling with the VeroScript 0.2.1 release.
- Build manifest translations and runtime messages from the official locale registry.
- Resolve GUI tasks with an absolute input path when no editor or workspace folder is active.
- Save a selected GUI entry at workspace scope when the workspace already defines an entry.

## 0.1.1

- Ship a self-contained README in the VS Code Details view and follow the base extension's declared publisher identity.

- Reuse the shared product icon in extension listings and refresh the packaged PNG during builds.

- Validate GUI artifacts through their provider-aware GUI command, standalone application checking and ordinary checking with the selected source environment; cover explicit standard-library paths with `--path` after the native root-deduplication fix.

- Clarify matching native ABI cohorts for Core, VM and GUI provider acceptance after native updates, and standalone application checks in all six user guides.

- Allow an absolute test directory within the prepared native package project so GUI acceptance sources retain the correct environment ownership.
- Clarify native Context fallback while preserving omitted/auto/none selections, and verify that VM/JIT options are not GUI service roles.
- Preserve qualified internal GUI ancestors after namespace refactoring; document and verify inherited, automatic and disabled native service selections.
- Follow exported native GUI declarations for collection, navigation, menu and dialog hints, retaining unmarked ancestors; add popup placement values and markup selection-color editing.
- Clarify the complete Runtime VM dependency for native GUI tasks while retaining explicit provider selection.
- Follow the native standard `.vsapp` application container in GUI tasks; verify GUI outputs through ordinary CLI inspection and checking.
- Give VSWML and VSWCSS distinct light/dark file icons aligned with the base VeroScript icon.
- Give native GUI task acceptance a bounded cold-compilation budget while keeping editor waits short; document asynchronous task execution and the text-layout backend in all six user guides.
- Isolate editor regression tests from VS Code word suggestions, close editors with a supported command and terminate unfinished native test tasks on failure.
- Keep custom tag names such as `constructor` and `toString` from being mistaken for built-in directive entries during attribute completion.
- Fix completion boundaries at closed tags and unfinished CSS EOF, numeric dimension replacement, spaced assignments and duplicate attributes after closing quotes.
- Parse native CSS URLs once with case/escape handling; retain XML comments in embedded bodies and omit empty outline entries.
- Route native VSIX acceptance through the installed task provider, with an optional explicit test package environment.

- Add a separate VeroScript GUI companion extension depending on the base VeroScript extension.
- Add VSWML/VSWCSS editing, bounded structural hints, native declaration metadata and custom schema hints.
- Add explicit native check/compile/preview tasks using the base extension's scoped tools API 1.
- Add six UI/documentation locales and standalone build, package and regression test entry points.
- Verify editing in a real Windows Extension Host and local VSIX packages; require separate successful native GUI acceptance before release.
