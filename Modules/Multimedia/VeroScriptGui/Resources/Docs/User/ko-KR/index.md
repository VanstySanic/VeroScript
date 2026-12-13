# GUI

Gui는 위젯 트리, 빌더, 속성, 이벤트와 ML/CSS를 제공합니다. RmlUi는 별도로 선택하는 레이아웃 및 렌더링 구현입니다.

- [프레임워크와 RmlUi 통합](Reference/Framework.md)
- [마크업과 스타일](Reference/Markup.md)

`vs-gui` / `vs-rmlui`. CMake: `VeroScriptGui` / `VeroScriptRmlUi`; VS: `VS::Gui`.

[VS Code](../../../../../../../Extensions/Editor/VSCode/VeroScriptGuiVSCode/Resources/Docs/User/ko-KR/index.md) · [JetBrains GUI](../../../../../../../Extensions/Editor/JetBrains/VeroScriptGuiJetBrains/Resources/Docs/User/ko-KR/index.md)

`gui-compile`에는 Application 지원이 필요하며 표준 ZIP `.vsapp` 응용 프로그램 컨테이너를 생성합니다. 시작 설명, 컴파일된 GUI 이미지, 리소스 메타데이터와 명시적으로 포함한 자산을 보존합니다. GUI 검사/미리 보기와 일반 CLI 검사/실행/inspect는 같은 컨테이너를 읽습니다. 독립 실행형 Runtime에서 GUI `.vsapp`을 실행하려면 프로젝트 환경에 `vs-gui`와 필요한 호환 백엔드 패키지를 설치하고 활성화합니다. 이전 원시 GUI `.vsapp` 파일은 다시 컴파일하십시오. 백엔드는 설치 환경의 서비스 선택 규칙을 따르며 호스트, 프로젝트 설정 및 명령 옵션으로 재정의할 수 있습니다. 편집기는 RmlUi를 고정하지 않습니다. [패키지 관리자](../../../../../../../VeroScriptPackageManager/Resources/Docs/User/ko-KR/index.md)

[튜토리얼: 컬렉션, 탐색 및 대화 상자](../../../../../../../Resources/Docs/Tutorials/ko-KR/toolchain/24-gui-collections.md)

자동 선택, 명시 선택 및 비활성화의 공통 규칙은 다음을 참조하세요: [서비스 백엔드 선택](../../../../../../../VeroScript/Resources/Docs/User/ko-KR/introduction.md#backend-selection).

## 데스크톱 상호작용, 컨트롤, 다중 창 및 확장성 (0.6.1)

- **파일 드롭, 비동기 파일 대화상자 및 데스크톱 서비스**: Platform / SDL3 / GUI에서 다중 파일 `DropFiles`(선택적 논리 좌표, 창 폴백, 모달 범위, 텍스트 드롭 분리), 공급자 세대/창/종류/`requestId` 라우팅을 지원하는 비동기 네이티브 파일 대화상자(`Context::ShowFileDialog`, `FileDialogOptions`, `FileDialogResult`), 그리고 `Context` 데스크톱 서비스 연동(형식 지정 클립보드, 창 상태, 디스플레이 배율, 시스템 테마, 모션 감소/고대비, 로컬 파일 열기/표시/인쇄, 트레이, 네이티브 메뉴 바, 알림, 외부 파일 드래그)을 지원합니다.
- **명령, 포커스, 컨트롤 및 검증된 다중 선택**: 창 내 명령 및 단축키(키 소비, IME, 만료된 약한 스코프, 모달 범위 준수), 우클릭/키보드 컨텍스트 메뉴, `label-for`, 로컬 `tab-index`, 모달 `initial-focus`/`default-action`/`cancel-action`, `ListView`/`TableView`/`TreeView`에서 검증된 가상화 다중 선택(`SelectionMode`, `SelectedKeys`, `SelectedKeysChanged`, 단일 선택 `SelectedKey` 호환 유지), 애니메이션 `OnComplete`(`Completed`/`Cancelled`/`Replaced`), 3상태 `CheckBox`, 불확정 `ProgressBar`, 검색 가능 `ComboBox`, `FormField`, 키보드 포커스 `ToolTip`(`OpenOnFocus`), `ResolveDescription`.
- **테이블, 가상화, 반응형 그리드, 제스처 및 워크벤치 컨트롤**: `TableView` 열 크기 조절/재정렬/인라인 셀 편집/형식 기반 정렬·필터·그룹화 및 고정 열, 가변 높이 가상 행, `TreeView` 가상화(`SetVirtualTree`), 선언적 ML `bind:items`/`item-template`/`row-height`/`overscan`, 반응형 폼 `Grid`(`FGridTrack`, `FGridBreakpoint`, `ColumnSpan`/`RowSpan`), 2D `Transform` 애니메이션과 역변환 히트 테스트, `ImagePreview` 터치 핀치/회전(`PinchGesture`), 선언적 VSWCSS `transition`, `DatePicker`/`TimePicker`/`ColorPicker`/`RichText`, `ToolBar`/`StatusBar`/`DockPanel`/`DockWorkspace`(`SerializeLayout`/`RestoreLayout`).
- **다중 창, DnD, 접근성, 도구, 외부 CSS 및 확장**: 다중 창 `Gui::FApplication`, 창 내 포인터/키보드 DnD(`FInWindowDragDropSession`)와 창 간 패널 이동(`FCrossWindowPanelMigrator`), 접근성 시맨틱 스냅샷(`CaptureAccessibilitySnapshot`) 및 Win64 UIA 브리지(`FWin32UiaBridge`), `gui-preview --inspect` 및 JetBrains GUI 동기화, 결정론적 녹화/재생(`FGuiRecorder`/`FGuiReplayer`), 스크립트 재컴파일 없는 외부 `.vswcss` 핫 리로드와 원자적 스냅샷 전환(`SwitchResourceSnapshot` / `SwitchResourceSnapshotAtomic`), 동적 `vs-gui-*` 확장 브리지(`VeroScriptGuiExtensionBridge.h`), 공유 외부 텍스처 그리기(`FExternalTextureSurface`, `FPaintContext::DrawTexture`)와 `FContext::SetWakeupCallback`, 그리고 Unicode 17.0.0 UAX #29 O(1) 자소 편집.

- **선택적 GUI 확장 모듈 (`vs-gui-media`, `vs-gui-cef`, `vs-gui-webview`)**: 동적 `vs-gui-*` 확장 브리지 위에 독립 패키지로 설치되며(CMake 기본값 `OFF`, 기본 GUI 빌드에 영향 없음), `vs-gui-media`(`VeroScriptGuiMedia`, `VeroScriptMedia` + `VeroScriptMediaGStreamer` 연동)는 미디어 재생 위젯을, `vs-gui-cef`(`VeroScriptGuiCEF`, `VeroScriptCEF` 연동)는 공유 외부 텍스처 렌더링 및 JS 브리지 기반 오프스크린 Chromium을, `vs-gui-webview`(`VeroScriptGuiWebView`, `VeroScriptWebView` + `VeroScriptWebViewBackend` 연동)는 네이티브 OS 웹뷰(Windows WebView2, macOS WKWebView, Linux WebKitGTK)를 제공합니다.

<!-- docs-navigation -->

---

[사용자 문서](../../../../../../../Resources/Docs/User/ko-KR/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](../ru-RU/index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
