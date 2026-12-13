# GUI

Gui отвечает за деревья виджетов, построители (builders), атрибуты, события и ML/CSS. RmlUi — отдельно выбираемая реализация компоновки и рендеринга.

- [Фреймворк и интеграция RmlUi](Reference/Framework.md)
- [Разметка и стили](Reference/Markup.md)

`vs-gui` / `vs-rmlui`. CMake: `VeroScriptGui` / `VeroScriptRmlUi`; VS: `VS::Gui`.

[VS Code](../../../../../../../Extensions/Editor/VSCode/VeroScriptGuiVSCode/Resources/Docs/User/ru-RU/index.md) · [JetBrains GUI](../../../../../../../Extensions/Editor/JetBrains/VeroScriptGuiJetBrains/Resources/Docs/User/ru-RU/index.md)

`gui-compile` требует поддержки Application и создаёт стандартный ZIP-контейнер приложения `.vsapp`. Он содержит дескриптор запуска и запечённый образ GUI, включая метаданные ресурсов и явно встроенные ресурсы. Проверка/предпросмотр GUI и обычные команды CLI check/run/inspect читают один и тот же контейнер. Чтобы запустить GUI `.vsapp` в автономном Runtime, установите и включите `vs-gui` и необходимые совместимые пакеты бэкендов в окружении проекта. Перекомпилируйте ранние сырые файлы GUI `.vsapp`. Бэкенды следуют политике выбора сервисов установленного окружения; параметры хоста, проекта и командной строки могут переопределять её. Редакторы не привязываются жёстко к RmlUi. [Менеджер пакетов](../../../../../../../VeroScriptPackageManager/Resources/Docs/User/ru-RU/index.md)

[Учебники: коллекции, навигация и диалоги](../../../../../../../Resources/Docs/Tutorials/ru-RU/toolchain/24-gui-collections.md)

Единые правила автоматического, явного и отключённого выбора описаны в разделе [Выбор бэкенда сервисов](../../../../../../../VeroScript/Resources/Docs/User/ru-RU/introduction.md#backend-selection).

## Настольные взаимодействия, элементы управления, многооконность и расширяемость (0.6.1)

- **Перетаскивание файлов, асинхронные файловые диалоги и сервисы платформы**: Platform, SDL3 и GUI поддерживают многофайловый `DropFiles` (с опциональными логическими координатами, откатом на уровень окна, модальной областью и отдельным перетаскиванием текста), асинхронные файловые диалоги открытия/сохранения/выбора папки с привязкой к родительскому окну (`Context::ShowFileDialog`, `FileDialogOptions`, `FileDialogResult`) с маршрутизацией по поколению провайдера, окну, типу и `RequestId`, а также подключение настольных сервисов в `Context` (типизированный буфер обмена, состояние окна, масштаб экрана, системная тема, уменьшенное движение/высокая контрастность, открытие/показ/печать файлов, трей, нативная строка меню, уведомления и исходящее перетаскивание файлов).
- **Команды, фокус, элементы управления и проверенный множественный выбор**: внутриоконные команды и горячие клавиши (с учётом потребления клавиш, IME, истёкшей слабой области и модальной области), контекстные меню по правой кнопке мыши и клавиатуре, подписи форм (`label-for`), локальный `tab-index`, модальные `initial-focus`/`default-action`/`cancel-action`, проверенный виртуализированный множественный выбор (`SelectionMode`, `SelectedKeys`, `SelectedKeysChanged`) в `ListView`, `TableView` и `TreeView` (с сохранением совместимости одиночного выбора `SelectedKey`), `OnComplete` анимаций (`Completed`/`Cancelled`/`Replaced`), трёхсостоянный `CheckBox`, неопределённый `ProgressBar`, `ComboBox` с поиском, `FormField`, `ToolTip` по фокусу клавиатуры (`OpenOnFocus`) и `ResolveDescription`.
- **Таблицы, виртуализация, адаптивная сетка, жесты и элементы рабочего пространства**: изменение ширины и порядка столбцов, встроенное редактирование ячеек, типизированная сортировка, фильтрация, группировка и закреплённые столбцы в `TableView`; виртуализированные строки переменной высоты, виртуализация `TreeView` (`SetVirtualTree`) и декларативные атрибуты ML `bind:items`/`item-template`/`row-height`/`overscan`; адаптивная сетка форм `Grid` (`FGridTrack`, `FGridBreakpoint`, `ColumnSpan`/`RowSpan`); анимации 2D-преобразований с обратным определением попаданий, сенсорный щипок и поворот в `ImagePreview` (`PinchGesture`) и декларативный `transition` в VSWCSS; `DatePicker`, `TimePicker`, `ColorPicker`, `RichText`, `ToolBar`, `StatusBar`, `DockPanel` и `DockWorkspace` (`SerializeLayout`/`RestoreLayout`).
- **Многооконность, DnD, доступность, инструментарий, внешний CSS и расширения**: многооконный `Gui::FApplication`, внутриоконный DnD указателем и клавиатурой (`FInWindowDragDropSession`) и перенос панелей между окнами (`FCrossWindowPanelMigrator`), снимок семантики доступности (`CaptureAccessibilitySnapshot`) и мост Win64 UIA (`FWin32UiaBridge`), `gui-preview --inspect` и синхронизация JetBrains GUI, детерминированная запись и воспроизведение регрессий (`FGuiRecorder`/`FGuiReplayer`), атомарные `SwitchResourceSnapshot` / `SwitchResourceSnapshotAtomic` с горячей перезагрузкой внешних `.vswcss` без перекомпиляции скриптов, динамический мост расширений `vs-gui-*` (`VeroScriptGuiExtensionBridge.h`), разделяемое рисование внешних текстур (`FExternalTextureSurface`, `FPaintContext::DrawTexture`) и `FContext::SetWakeupCallback`, а также редактирование графем UAX #29 Unicode 17.0.0 за O(1).

- **Опциональные модули расширений GUI (`vs-gui-media`, `vs-gui-cef`, `vs-gui-webview`)**: устанавливаются независимо поверх динамического моста расширений `vs-gui-*` (по умолчанию `OFF` в CMake, чтобы базовые сборки GUI оставались компактными): `vs-gui-media` (`VeroScriptGuiMedia`, на базе `VeroScriptMedia` + `VeroScriptMediaGStreamer`) предоставляет виджеты воспроизведения мультимедиа; `vs-gui-cef` (`VeroScriptGuiCEF`, на базе `VeroScriptCEF`) предоставляет внеэкранный рендеринг Chromium с разделяемым рисованием внешних текстур и мостом JS; `vs-gui-webview` (`VeroScriptGuiWebView`, на базе `VeroScriptWebView` + `VeroScriptWebViewBackend`) предоставляет нативные веб-представления ОС (Windows WebView2, macOS WKWebView, Linux WebKitGTK).

<!-- docs-navigation -->

---

[Документация пользователя](../../../../../../../Resources/Docs/User/ru-RU/index.md)

[en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
