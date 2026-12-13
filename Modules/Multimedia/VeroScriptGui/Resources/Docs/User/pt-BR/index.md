# GUI

O módulo Gui gerencia árvores de widgets, builders, atributos, eventos e ML/CSS. O RmlUi é uma implementação de layout e renderização selecionada separadamente.

- [Framework e integração com RmlUi](Reference/Framework.md)
- [Marcação e estilos](Reference/Markup.md)

`vs-gui` / `vs-rmlui`. CMake: `VeroScriptGui` / `VeroScriptRmlUi`; VS: `VS::Gui`.

[VS Code](../../../../../../../Extensions/Editor/VSCode/VeroScriptGuiVSCode/Resources/Docs/User/pt-BR/index.md) · [JetBrains GUI](../../../../../../../Extensions/Editor/JetBrains/VeroScriptGuiJetBrains/Resources/Docs/User/pt-BR/index.md)

`gui-compile` exige suporte a Application e produz o contêiner de aplicativo padrão ZIP `.vsapp`. Ele contém o descritor de inicialização e a imagem GUI compilada (baked), incluindo seus metadados de recursos e ativos incorporados explicitamente. Os comandos de verificação/visualização de GUI e os comandos comuns de check/run/inspect da CLI leem o mesmo contêiner. Para executar um `.vsapp` de GUI no Runtime independente, instale e habilite `vs-gui` e os pacotes de backend compatíveis exigidos no ambiente do projeto. Recompile arquivos `.vsapp` de GUI brutos anteriores. Os backends seguem a política de seleção de serviços do ambiente instalado; opções de host, projeto e comando podem sobrescrevê-la. Os editores não fixam RmlUi no código. [Gerenciador de pacotes](../../../../../../../VeroScriptPackageManager/Resources/Docs/User/pt-BR/index.md)

[Tutoriais: Coleções, navegação e diálogos](../../../../../../../Resources/Docs/Tutorials/pt-BR/toolchain/24-gui-collections.md)

As regras unificadas de seleção automática, explícita e desativada estão documentadas em [Seleção de backend de serviço](../../../../../../../VeroScript/Resources/Docs/User/pt-BR/introduction.md#backend-selection).

## Interações de desktop, controles, múltiplas janelas e extensibilidade (0.6.1)

- **Soltar arquivos no desktop, diálogos assíncronos de arquivo e serviços de plataforma**: Platform, SDL3 e GUI oferecem suporte a `DropFiles` com múltiplos arquivos (com coordenadas lógicas opcionais, fallback no nível da janela, escopo modal e soltura de texto separada), diálogos assíncronos Abrir/Salvar/Pasta vinculados à janela pai (`Context::ShowFileDialog`, `FileDialogOptions`, `FileDialogResult`) com roteamento por geração do provedor/janela/tipo/requestId e integração de serviços desktop em `Context` (área de transferência tipada, estado da janela, escala de exibição, tema do sistema, movimento reduzido/alto contraste, abrir/revelar/imprimir arquivo, bandeja do sistema, barra de menus nativa, notificações e arrastar arquivos para fora).
- **Comandos, foco, controles e seleção múltipla verificada**: Comandos e atalhos na janela (respeitando consumo de teclas, IME, escopo fraco expirado e escopo modal), menus de contexto por clique direito/teclado, rótulos de formulário (`label-for`), `tab-index` local, atributos modais `initial-focus`/`default-action`/`cancel-action`, seleção múltipla virtualizada verificada (`SelectionMode`, `SelectedKeys`, `SelectedKeysChanged`) em `ListView`, `TableView` e `TreeView` (preservando compatibilidade de seleção única com `SelectedKey`), `OnComplete` de animação (`Completed`/`Cancelled`/`Replaced`), `CheckBox` de três estados, `ProgressBar` indeterminada, `ComboBox` pesquisável, `FormField`, `ToolTip` por foco de teclado (`OpenOnFocus`) e `ResolveDescription`.
- **Tabelas, virtualização, grade responsiva, gestos e controles de workbench**: Redimensionamento/reordenação de colunas, edição de célula em linha, ordenação/filtragem/agrupamento tipados e colunas fixadas em `TableView`; linhas virtuais de altura variável, virtualização em `TreeView` (`SetVirtualTree`) e atributos declarativos ML `bind:items`/`item-template`/`row-height`/`overscan`; `Grid` responsivo para formulários (`FGridTrack`, `FGridBreakpoint`, `ColumnSpan`/`RowSpan`); animações de transformação 2D com hit-testing inverso, gestos táteis de pinça/rotação em `ImagePreview` (`PinchGesture`) e `transition` declarativo em VSWCSS; `DatePicker`, `TimePicker`, `ColorPicker`, `RichText`, `ToolBar`, `StatusBar`, `DockPanel` e `DockWorkspace` (`SerializeLayout`/`RestoreLayout`).
- **Múltiplas janelas, DnD, acessibilidade, ferramentas, CSS externo e extensões**: `Gui::FApplication` com múltiplas janelas, DnD por ponteiro/teclado na janela (`FInWindowDragDropSession`) e migração de painéis entre janelas (`FCrossWindowPanelMigrator`), instantâneo semântico de acessibilidade (`CaptureAccessibilitySnapshot`) e ponte UIA para Win64 (`FWin32UiaBridge`), `gui-preview --inspect` e sincronização com JetBrains GUI, gravação/reprodução determinística de regressão (`FGuiRecorder`/`FGuiReplayer`), `SwitchResourceSnapshot` / `SwitchResourceSnapshotAtomic` atômico com recarregamento a quente de `.vswcss` externo sem recompilar scripts, ponte dinâmica de extensões `vs-gui-*` (`VeroScriptGuiExtensionBridge.h`), pintura de textura externa compartilhada (`FExternalTextureSurface`, `FPaintContext::DrawTexture`) e `FContext::SetWakeupCallback`, além de edição de grafemas Unicode 17.0.0 UAX #29 em O(1).

- **Módulos opcionais de extensão GUI (`vs-gui-media`, `vs-gui-cef`, `vs-gui-webview`)**: Instalados de forma independente sobre a ponte dinâmica de extensões `vs-gui-*` (padrão `OFF` no CMake para manter os builds base de GUI enxutos): `vs-gui-media` (`VeroScriptGuiMedia`, apoiado por `VeroScriptMedia` + `VeroScriptMediaGStreamer`) fornece widgets de reprodução de mídia; `vs-gui-cef` (`VeroScriptGuiCEF`, apoiado por `VeroScriptCEF`) fornece renderização off-screen do Chromium com pintura de textura externa compartilhada e ponte JS; `vs-gui-webview` (`VeroScriptGuiWebView`, apoiado por `VeroScriptWebView` + `VeroScriptWebViewBackend`) fornece web views nativas do sistema operacional (WebView2 no Windows, WKWebView no macOS, WebKitGTK no Linux).

<!-- docs-navigation -->

---

[Documentação do usuário](../../../../../../../Resources/Docs/User/pt-BR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
