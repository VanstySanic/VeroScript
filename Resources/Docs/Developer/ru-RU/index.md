# Сопровождение документации

[Исходный код на GitHub](https://github.com/VanstySanic/VeroScript)

<a id="documentation-ownership"></a>

## Канонические источники и владение

| Содержимое | Поддерживаемый оригинал |
| --- | --- |
| Введение в репозиторий и быстрый старт | [Английский README репозитория](../../../../README.md) и переводы в `Resources/Docs/Repository/` |
| Общая интеграция редакторов | [Сопровождение интеграции редакторов](editors.md) |
| Общие маршруты чтения, связи между модулями, учебные пособия и стандарты разработки и вклада в проект | Корневой каталог `Resources/Docs` |
| Поведение модуля, публичный API, значения по умолчанию и ограничения; архитектура модуля, сборка и сопровождение | `Resources/Docs/User/<locale>` и `Developer/<locale>` соответствующего модуля |
| Общее сопровождение провайдеров мультимедийных модулей | [Сопровождение мультимедиа](multimedia.md) |
| Экспортированные деревья All/User и ZIP-архивы | Сгенерированный вывод; отредактируйте указанный оригинал и опубликуйте повторно |

Поддерживайте один оригинал для каждой темы и локали. Вводные страницы могут давать краткий обзор и ссылаться на владельца; полные контракты, процедуры и изменяемые значения по умолчанию принадлежат владельцу. Обновляйте параллельные оригиналы на всех зарегистрированных языках. Общие межмодульные процедуры принадлежат этому каталогу; детали протоколов и SDK принадлежат своему модулю. Предыдущие редакции документации сохраняются в системе контроля версий.

`documentation.json` регистрирует манифесты модулей и вспомогательные ресурсы. `manifest.json` каждого модуля сопоставляет его пользовательские оригиналы со стабильными маршрутами публикации; страницы разработчика остаются в соответствующем модуле. Исходник может быть опубликован один раз в коллекции All. Пакет User проецирует то же содержимое User/Tutorials из неё. Упакованные копии не являются дополнительными источниками сопровождения.

## Локализация и пути

<a id="official-locale-registry"></a>

Регистрируйте каждый официальный язык один раз в [Resources/locales.json](../../../locales.json). Укажите его канонический тег, отображаемое название на родном языке и переведённые метки документации. Добавьте соответствующую документацию и каталоги сообщений в каталоги владельцев. Сохраняйте имена файлов, идентификаторы сообщений и аргументы форматирования согласованными с оригиналами. Используйте оригинал на упрощённом китайском языке для стандартов проекта и `en-US` для контрактов диагностических сообщений.

Из корня репозитория выполните `python Resources/Tools/Packaging/veroscript_docs.py sync-navigation`, чтобы обновить селекторы языков в исходниках. Затем проверьте коллекцию и перечни локализованных ресурсов перед публикацией. Синхронизатор обновляет селектор в конце нижнего колонтитула `<!-- docs-navigation -->`. Для селектора в другом месте поместите `<!-- locale-navigation -->` непосредственно перед его строкой.

Поддерживайте селектор языков и шаги быстрого старта в README репозитория согласованными во всех локализованных версиях. `documentation.json` регистрирует эти страницы как исходные точки входа для проверки ссылок. Они сопровождаются вместе с репозиторием, вне пакетов документации All и User.

Сохраняйте имена файлов страниц и их семантику согласованными на всех зарегистрированных языках, включая Overview. Сохраняйте имена API, идентификаторы диагностики, ключи JSON, команды и исполняемый код. Предыдущие результаты приёмки относятся только к зафиксированным в них исходникам, артефактам и окружениям.

Манифесты модулей сопоставляют пользовательские оригиналы со стабильными путями публикации. Переписывайте ссылки на включённые страницы и ресурсы в относительные URL, сохраняя локали, якоря, закодированные пути, параметры запроса, изображения и ссылочные определения; оставляйте код и HTML-комментарии нетронутыми. Ссылки только на исходники открывают онлайн-репозиторий. Историческая документация восстанавливается через систему контроля версий, а не копируется в публикации.

Для исходного формата поддерживаемых файлов документации и локализации следуйте [общим правилам переводов строк](../../Standards/ru-RU/GENERAL.md). Эти правила репозитория не меняют поддержку ввода CRLF языком и инструментами. Публикация генерирует нормализованные копии без перезаписи поддерживаемых оригиналов или бинарных ресурсов.

## Проверка и публикация

Выполняйте приведённые ниже команды из корня репозитория. Каждая публикация пересобирается из текущих оригиналов; обычные правки текста сразу попадают в следующую публикацию. Фиксируйте в git только поддерживаемые оригиналы. Сборка коллекции отклоняет изменения исходников во время генерации и очищает временный каталог при успехе или сбое. CI проверяет паритет локалей, перечни файлов, точные байты публикации и ссылки. Текст Markdown/JSON публикации использует LF; оригинальные уведомления о лицензиях, бинарные ресурсы и авторские оригиналы сохраняют исходные байты.

```powershell
python Resources/Tools/Packaging/veroscript_docs.py check
python Resources/Tools/Packaging/veroscript_docs.py check-collection
python Resources/Tools/Packaging/veroscript_docs.py publish --audience All --output .tmp/docs-preview
python Resources/Tools/Packaging/veroscript_docs.py verify-publication --audience All --output .tmp/docs-preview
./Resources/Tools/Packaging/package-veroscript-docs.ps1 -OutRoot .tmp/docs-collection-package
./Resources/Tools/Packaging/package-veroscript-docs.ps1 -Audience User -OutRoot .tmp/docs-user-package
```

`build` и `publish` требуют выделенного пустого подкаталога вывода внутри `.tmp` или `dist` репозитория. Прямой вывод в исходный `Release` или существующую управляемую коллекцию отклоняется; публикация Resources проходит через транзакционный бизнес-публикатор. Используйте новый каталог предпросмотра для каждого запуска. Для повторного экспорта автономных ZIP-архивов используйте `package-veroscript-docs.ps1`, который подготавливает и проверяет новый пакет перед заменой предыдущего артефакта.

<a id="integrated-publication-views"></a>

`package-veroscript-docs.ps1` по умолчанию собирает All, включая Overview, User, Developer, Standards, Tutorials, примечания к выпускам и связанные ресурсы. `-Audience User` публикует справочники в `docs/User/<locale>/...`, полные учебные пособия в `docs/Tutorials/<locale>/...` и примечания к выпускам в `docs/Releases/<locale>/...` вместе с их зависимостями. В обоих представлениях ссылки из примечаний к выпускам на включённые страницы User, учебные пособия и другие примечания к выпускам работают офлайн. Страницы Developer и ссылки только на исходники открывают репозиторий. Ни одна аудитория не включает History.

Этот скрипт экспортирует автономную документацию и не публикует в управляемую коллекцию продуктов. Его вывод по умолчанию — `dist/docs/<Audience>/<version>/` или `dist/docs/Custom/<version>/` при `-SourceRoot`. Используйте `-OutRoot` для выделенного альтернативного каталога вывода. Полные выпуски Resources собирают представление User через публикатор продуктов.

Полные выпуски публикуют представление User через Resources по пути `Release/Resources/any/<version>/Resources/Docs/` рядом с `Resources/Scripts` и `Resources/Assets`. Текущие архивы и установщики Runtime/SDK/расширений не включают авторскую документацию и примеры. См. [release-layout.md](../../../../VeroScriptInstaller/Resources/Docs/Developer/ru-RU/release-layout.md) в руководстве разработчика Installer для политики состава пакетов.

[Стандарты разработки и вклада в проект](../../Standards/ru-RU/README.md) применяются только к работе над репозиторием VeroScript, а не к использованию SDK, и не добавляют условий к лицензии MIT. В `documentation.json` значение `standardsAudience` должно быть `Developer`: стандарты включаются только в `All` как материал для разработчиков, но не в `User`, пользовательскую документацию в Resources, архивы Runtime/SDK/расширений или установщики. Уведомления об авторских правах и лицензиях в исходниках остаются нетронутыми.

Стандарты разработки и вклада поддерживаются в `Resources/Docs/Standards/<locale>`: `zh-CN` определяет правила, а остальные языки остаются эквивалентными. Публикация читает эти оригиналы напрямую. У этого автономного репозитория нет зеркала стандартов IDE. `sync-standards` обновляет управляемую ссылку только тогда, когда каталог документации обнаруживает потребителя ValenceStudio; в противном случае зеркало не создаётся.

Требуется Python 3.11+. `check` проверяет исходники и любого обнаруженного потребителя стандартов; `check-collection` проверяет временную полную коллекцию; `build/verify` выполняют предпросмотр извлечения User; `publish/verify-publication` публикуют и проверяют All или User из текущих оригиналов. Пользовательский `-SourceRoot` экспортирует явно указанное дерево и не может сочетаться с `-Audience`. Отсутствующие или выходящие за пределы ссылки, отсутствующие якоря, пустые деревья, символические ссылки и специальные записи отклоняются; источник и вывод не могут пересекаться. ZIP включает скрытые ресурсы и пустые каталоги; при неудачной замене восстанавливается предыдущий артефакт, а при сбое отката сохраняется резервная копия для восстановления. Онлайн-ссылки на исходники требуют доступа к сети; HTML-рендереры должны преобразовывать ссылки `.md` и сохранять идентификаторы заголовков. Для сборок продуктов, проверок состава и записей приёмки среды выполнения следуйте [процедуре проверки выпуска](../../../../VeroScriptInstaller/Resources/Docs/Developer/ru-RU/release-validation.md).

## Манифест модуля

В верхнеуровневом `Resources/Docs/documentation.json` префикс `$module/` обозначает корень исходного модуля-владельца. Сохраняйте имена каталогов продуктов, такие как `VeroScript`, неизменными; манифесты модулей по-прежнему используют пути относительно собственного каталога Docs. После перемещения или переименования внешнего каталога обновите буквальные команды в документации и фактические пути в рабочих процессах репозитория. Скрипты PowerShell, используемые с Windows PowerShell 5.1, должны сохранять UTF-8 BOM, если содержат символы вне ASCII.

```json
{
  "schemaVersion": 1,
  "module": "VeroScriptCli",
  "user": [
    {
      "source": "User/{locale}/index.md",
      "output": "{locale}/toolchain/cli.md"
    },
    {
      "source": "User/{locale}/packages.md",
      "output": "{locale}/toolchain/packages.md"
    }
  ],
  "developer": true
}
```

## Назначение документов

User описывает задачи потребителя, поведение публичного API, конфигурацию и ограничения. Developer описывает архитектуру, владение реализацией, сборку, тестирование и публикацию. Tutorials обучает задаче через предварительные требования, шаги и ожидаемые результаты. Standards содержит только утверждённые сопровождающим правила разработки и вклада в этот проект. Предыдущие планы и свидетельства проверок принадлежат системе контроля версий или временным выводам и никогда не сертифицируют изменённую рабочую область.

Не включайте в тексты документов, заголовки и имена файлов календарные даты и необязательные персональные идентификаторы. Общие описания излагают поведение без повторения номера текущего выпуска. Сохраняйте точные версии там, где этого требуют совместимость, требования к инструментам, контракты ABI или форматов, исполняемые примеры, выбор артефактов или оригинальные уведомления о лицензиях. Ссылайтесь на поддерживаемые метаданные вместо копирования изменяющихся идентификаторов. Помещайте датированные журналы и снимки приёмки в игнорируемые временные выводы. Страницы User не повторяют методику тестирования и внутренние детали реализации.

## Ссылки и границы аудиторий

Относительные ссылки на страницах User должны разрешаться внутри представления User, Tutorials или зарегистрированных вспомогательных ресурсов. Относительная ссылка из User на Developer или Standards блокирует публикацию как All, так и User. Держите реализацию сервера, сопровождение и процедуры приёмки на страницах Developer, а наблюдаемое использование описывайте в User. Страницы Developer могут ссылаться на соответствующий контракт User. Проверяйте исходную коллекцию и оба пакета аудиторий после изменения межмодульных ссылок.

## Справочники модулей

| Область | Справочники |
| --- | --- |
| Язык и инструменты | [VeroScript](../../../../VeroScript/Resources/Docs/Developer/ru-RU/index.md) · [CLI](../../../../VeroScriptCli/Resources/Docs/Developer/ru-RU/index.md) · [Tooling](../../../../VeroScriptTooling/Resources/Docs/Developer/ru-RU/index.md) |
| SDK хоста | [Interop](../../../../VeroScriptInterop/Resources/Docs/Developer/ru-RU/index.md) · [C++](../../../../Extensions/Language/Cpp/Resources/Docs/Developer/ru-RU/index.md) · [Python](../../../../Extensions/Language/Python/Resources/Docs/Developer/ru-RU/index.md) · [C#](../../../../Extensions/Language/CSharp/Resources/Docs/Developer/ru-RU/index.md) · [Java](../../../../Extensions/Language/Java/Resources/Docs/Developer/ru-RU/index.md) · [Языковые адаптеры](source-adapters.md) · [WebAssembly](../../../../Extensions/Platform/WebAssembly/Resources/Docs/Developer/ru-RU/index.md) |
| Движки выполнения | [Bytecode VM](../../../../Modules/Execution/VeroScriptBytecodeVm/Resources/Docs/Developer/ru-RU/index.md) · [AsmJit](../../../../Modules/Execution/VeroScriptAsmJit/Resources/Docs/Developer/ru-RU/index.md) |
| Пакеты и приложения | [PackageManager](../../../../VeroScriptPackageManager/Resources/Docs/Developer/ru-RU/index.md) · [Application](../../../../VeroScriptApplication/Resources/Docs/Developer/ru-RU/index.md) · [Build](../../../../VeroScriptBuild/Resources/Docs/Developer/ru-RU/index.md) · [Installer](../../../../VeroScriptInstaller/Resources/Docs/Developer/ru-RU/index.md) |
| Редакторы | [VS Code](../../../../Extensions/Editor/VSCode/VeroScriptVSCode/Resources/Docs/Developer/ru-RU/index.md) · [VS Code GUI](../../../../Extensions/Editor/VSCode/VeroScriptGuiVSCode/Resources/Docs/Developer/ru-RU/index.md) · [JetBrains](../../../../Extensions/Editor/JetBrains/VeroScriptJetBrains/Resources/Docs/Developer/ru-RU/index.md) · [JetBrains GUI](../../../../Extensions/Editor/JetBrains/VeroScriptGuiJetBrains/Resources/Docs/Developer/ru-RU/index.md) |
| Встраиваемые платформы | [Mobile](../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/Developer/ru-RU/index.md) · [Android](../../../../Extensions/Platform/Mobile/VeroScriptAndroid/Resources/Docs/Developer/ru-RU/index.md) · [iOS](../../../../Extensions/Platform/Mobile/VeroScriptIOS/Resources/Docs/Developer/ru-RU/index.md) |
| Данные и сеть | [JSON](../../../../Modules/Network/VeroScriptJson/Resources/Docs/Developer/ru-RU/index.md) · [Network](../../../../Modules/Network/VeroScriptNetwork/Resources/Docs/Developer/ru-RU/index.md) · [HTTP](../../../../Modules/Network/VeroScriptHttp/Resources/Docs/Developer/ru-RU/index.md) · [WebSocket](../../../../Modules/Network/VeroScriptWebSocket/Resources/Docs/Developer/ru-RU/index.md) · [Boost](../../../../Modules/Network/Backend/VeroScriptBoost/Resources/Docs/Developer/ru-RU/index.md) · [Curl](../../../../Modules/Network/Backend/VeroScriptCurl/Resources/Docs/Developer/ru-RU/index.md) · [P2P](../../../../Modules/Network/VeroScriptP2P/Resources/Docs/Developer/ru-RU/index.md) · [DataChannel](../../../../Modules/Network/Backend/VeroScriptDataChannel/Resources/Docs/Developer/ru-RU/index.md) |
| Мультимедиа и GUI | [Platform](../../../../Modules/Multimedia/VeroScriptPlatform/Resources/Docs/Developer/ru-RU/index.md) · [Graphics](../../../../Modules/Multimedia/VeroScriptGraphics/Resources/Docs/Developer/ru-RU/index.md) · [Audio](../../../../Modules/Multimedia/VeroScriptAudio/Resources/Docs/Developer/ru-RU/index.md) · [Image](../../../../Modules/Multimedia/VeroScriptImage/Resources/Docs/Developer/ru-RU/index.md) · [Font](../../../../Modules/Multimedia/VeroScriptFont/Resources/Docs/Developer/ru-RU/index.md) · [Gui](../../../../Modules/Multimedia/VeroScriptGui/Resources/Docs/Developer/ru-RU/index.md) · [Sdl3](../../../../Modules/Multimedia/Backend/VeroScriptSdl3/Resources/Docs/Developer/ru-RU/index.md) · [Stb](../../../../Modules/Multimedia/Backend/VeroScriptStb/Resources/Docs/Developer/ru-RU/index.md) · [FontBackend](../../../../Modules/Multimedia/Backend/VeroScriptFontBackend/Resources/Docs/Developer/ru-RU/index.md) · [RmlUi](../../../../Modules/Multimedia/Backend/VeroScriptRmlUi/Resources/Docs/Developer/ru-RU/index.md) · [Media](../../../../Modules/Multimedia/VeroScriptMedia/Resources/Docs/Developer/ru-RU/index.md) · [MediaGStreamer](../../../../Modules/Multimedia/Backend/VeroScriptMediaGStreamer/Resources/Docs/Developer/ru-RU/index.md) · [CEF](../../../../Modules/Multimedia/VeroScriptCEF/Resources/Docs/Developer/ru-RU/index.md) · [WebView](../../../../Modules/Multimedia/VeroScriptWebView/Resources/Docs/Developer/ru-RU/index.md) · [WebViewBackend](../../../../Modules/Multimedia/Backend/VeroScriptWebViewBackend/Resources/Docs/Developer/ru-RU/index.md) · [GuiMedia](../../../../Modules/Multimedia/VeroScriptGuiMedia/Resources/Docs/Developer/ru-RU/index.md) · [GuiCEF](../../../../Modules/Multimedia/VeroScriptGuiCEF/Resources/Docs/Developer/ru-RU/index.md) · [GuiWebView](../../../../Modules/Multimedia/VeroScriptGuiWebView/Resources/Docs/Developer/ru-RU/index.md) |

Используйте относительные ссылки между актуальными руководствами в том же репозитории. Онлайн-URL репозитория не должны обходить границы аудиторий или превращать включённую документацию в сетевую зависимость; проверки исходников и публикаций отклоняют их. Ссылки на исходный код сохраняют прежнее поведение.

<a id="current-publication-policy"></a>

Обе аудитории (All и User) публикуют только актуальную документацию. Каталоги History, старые планы и снимки проверок не являются входными данными публикации; сохраняйте предыдущие редакции в системе контроля версий, а точные свидетельства проверок — в игнорируемых временных выводах. Источник или пользовательский SourceRoot, содержащий путь History, отклоняется, включая варианты регистра. Публикуйте Overview, User, Developer, Standards, полные Tutorials и их зависимости в соответствии с выбранной аудиторией.

<a id="module-entrypoints"></a>

Корневой README модуля представляет его назначение, связанные модули, ссылки на документацию и лицензию. Его `Resources/Docs/README` служит селектором языка и аудитории для публикации коллекции. Подробное использование принадлежит User, реализация/сборка/проверка — Developer, а пошаговые уроки — Tutorials. Подмодули языковых инструментов ссылаются на оригиналы руководств своей группы. Держите эти входные файлы краткими и обновляйте их относительные ссылки при перемещении файлов; не ведите второе руководство или журнал приёмки в README.

[Сопровождение адаптеров исходных языков](source-adapters.md) · [Реестр версий и контрактов](version-contracts.md)

<!-- docs-navigation -->

---

[Документация разработчика](index.md)

Язык: [en-US](../en-US/index.md) · [de-DE](../de-DE/index.md) · [es-ES](../es-ES/index.md) · [fr-FR](../fr-FR/index.md) · [it-IT](../it-IT/index.md) · [ja-JP](../ja-JP/index.md) · [ko-KR](../ko-KR/index.md) · [pt-BR](../pt-BR/index.md) · [ru-RU](index.md) · [zh-CN](../zh-CN/index.md) · [zh-TW](../zh-TW/index.md)
