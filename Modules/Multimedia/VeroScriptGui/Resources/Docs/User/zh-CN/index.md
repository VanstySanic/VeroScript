# GUI

Gui 负责控件树、构建器、属性、事件和 ML/CSS；RmlUi 是单独选择的布局与绘制实现。

- [框架与 RmlUi 接入](Reference/Framework.md)
- [标记与样式](Reference/Markup.md)

`vs-gui` / `vs-rmlui`. CMake: `VeroScriptGui` / `VeroScriptRmlUi`; VS: `VS::Gui`.

[VS Code](../../../../../../../Extensions/Editor/VSCode/VeroScriptGuiVSCode/Resources/Docs/User/zh-CN/index.md) · [JetBrains GUI](../../../../../../../Extensions/Editor/JetBrains/VeroScriptGuiJetBrains/Resources/Docs/User/zh-CN/index.md)

`gui-compile` 需要 Application 支持，生成标准 ZIP `.vsapp` 应用容器，包含启动描述、GUI 编译映像、资源元数据及显式嵌入的资源。GUI 检查／预览和通用 CLI 检查／运行／inspect 读取同一容器。要用独立 Runtime 运行 GUI `.vsapp`，请在项目环境中安装并启用 `vs-gui` 和所需的兼容后端包。此前的原始 GUI `.vsapp` 文件需要重新编译。后端遵循已安装环境的服务选择规则，宿主、项目配置和命令选项可以覆盖默认值；编辑器不会写死 RmlUi。 [包管理器](../../../../../../../VeroScriptPackageManager/Resources/Docs/User/zh-CN/index.md)

脚本适配发行同时提供带顶层目录的 SDK ZIP／tar.gz 与根目录含 `veroscript-package.json` 的 `.vspkg`。后者保留运行资源、动态模块、分析目录和许可证，不包含开发头文件、CMake 导出或静态库。离线安装时需显式提供依赖归档，或在项目依赖中声明其本地路径。

GUI 安装包使用现有 `veroscript.gui.tools` 宿主服务，需要已接入 GuiScript 的 CLI／Runtime 或嵌入宿主。安装不能为纯 Core 自动提供 GUI 服务。SDL3、RmlUi、Stb、FontBackend 是分别安装和选择的后端；通过对应 `--gui-backend`、`--platform-backend` 等选项或项目 `services` 配置使用，安装本身不改变服务选择。

[教程: 集合、导航与对话框](../../../../../../../Resources/Docs/Tutorials/zh-CN/toolchain/24-gui-collections.md)

自动、显式选择及禁用的统一规则见 [服务后端选择](../../../../../../../VeroScript/Resources/Docs/User/zh-CN/introduction.md#backend-selection).

## 桌面交互、控件体系、多窗口与扩展能力（0.6.1）

- **桌面文件拖放、异步文件对话框与平台服务**：Platform / SDL3 / GUI 支持多文件 `DropFiles`（含可选逻辑坐标、窗口级回退、模态范围控制与独立文本拖放）、带提供者代次/窗口/类型/`requestId` 路由的异步打开/保存/目录原生对话框（`Context::ShowFileDialog`、`FileDialogOptions`、`FileDialogResult`），以及 `Context` 桌面平台服务接线（类型化剪贴板、窗口状态、显示缩放、系统主题、减少动态效果/高对比度、打开/定位/打印本地文件、系统托盘、原生菜单栏、桌面通知与文件拖出）。
- **命令、焦点、控件与已验证多选**：窗口内命令与快捷键（尊重按键消费、IME、过期弱作用域与模态作用域）、右键与键盘上下文菜单、`label-for`、局部 `tab-index`、模态 `initial-focus`/`default-action`/`cancel-action`、`ListView`/`TableView`/`TreeView` 已验证虚拟化多选（`SelectionMode`、`SelectedKeys`、`SelectedKeysChanged`，兼容单选 `SelectedKey`）、动画 `OnComplete`（`Completed`/`Cancelled`/`Replaced`）、三态 `CheckBox`、不确定态 `ProgressBar`、可搜索 `ComboBox`、`FormField`、键盘焦点 `ToolTip`（`OpenOnFocus`）与 `ResolveDescription`。
- **表格、虚拟化、响应式网格、手势与工作台控件**：`TableView` 列宽调整/重排/单元格行内编辑/类型化排序筛选分组及固定列；不定高虚拟行、`TreeView` 虚拟化（`SetVirtualTree`）与声明式 ML `bind:items`/`item-template`/`row-height`/`overscan`；响应式表单 `Grid`（`FGridTrack`、`FGridBreakpoint`、`ColumnSpan`/`RowSpan`）；2D `Transform` 动画与逆变换命中测试、`ImagePreview` 触控捏合/双指旋转（`PinchGesture`）及声明式 VSWCSS `transition`；`DatePicker`、`TimePicker`、`ColorPicker`、`RichText`、`ToolBar`、`StatusBar`、`DockPanel` 与 `DockWorkspace`（`SerializeLayout`/`RestoreLayout`）。
- **多窗口、拖放、无障碍、工具链、外置 CSS 与扩展**：多窗口 `Gui::FApplication`、窗内指针/键盘拖放（`FInWindowDragDropSession`）与跨窗口面板迁移（`FCrossWindowPanelMigrator`）、无障碍语义快照（`CaptureAccessibilitySnapshot`）与 Win64 UIA 桥接（`FWin32UiaBridge`）、`gui-preview --inspect` 与 JetBrains GUI 同步、确定性回归录制/回放（`FGuiRecorder`/`FGuiReplayer`）、零脚本重编的外置 `.vswcss` 热重载与多 Context 原子切换（`SwitchResourceSnapshot` / `SwitchResourceSnapshotAtomic`）、动态 `vs-gui-*` 扩展桥接（`VeroScriptGuiExtensionBridge.h`）、共享外部纹理绘制（`FExternalTextureSurface`、`FPaintContext::DrawTexture`）与 `FContext::SetWakeupCallback`，以及 Unicode 17.0.0 UAX #29 O(1) 字素簇编辑。

- **可选 GUI 独立扩展模块（`vs-gui-media`、`vs-gui-cef`、`vs-gui-webview`）**：基于动态 `vs-gui-*` 扩展桥独立安装（CMake 默认 `OFF`，不影响基础 GUI 构建）：`vs-gui-media`（`VeroScriptGuiMedia`，依托 `VeroScriptMedia` + `VeroScriptMediaGStreamer`）提供媒体播放控件；`vs-gui-cef`（`VeroScriptGuiCEF`，依托 `VeroScriptCEF`）提供离屏 Chromium 共享外部纹理绘制与 JS 桥接；`vs-gui-webview`（`VeroScriptGuiWebView`，依托 `VeroScriptWebView` + `VeroScriptWebViewBackend`）提供系统原生网页视图（Windows WebView2、macOS WKWebView、Linux WebKitGTK）。

<!-- docs-navigation -->

---

[用户文档](../../../../../../../Resources/Docs/User/zh-CN/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](index.md) · [zh-TW](../zh-TW/index.md)
