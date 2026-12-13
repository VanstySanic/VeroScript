# Ресурсы локализации и развёртывание

Эта страница предназначена для сопровождающих каталогов и авторов сборок и пакетов. Выбор языка, пользовательские каталоги и использование SDK описаны в разделе [Локализация диагностики](../../User/ru-RU/localization.md).

## Владение исходниками и развёртывание

Исходные каталоги принадлежат каждому модулю или области в `Resources/Localization/<culture>/`. В общую область Python попадают только сообщения, используемые несколькими инструментами Python. Сборки и пакеты собирают каталоги, требуемые их зависимостями, в развёрнутый каталог `localization/`. Пакеты Runtime/Core SDK включают зависимости CLI, Tooling, LSP, DAP и Interop; WebAssembly включает каталоги ядра и встраивания C++; пакеты Python включают каталоги ядра, C++, Interop и инструментов Python. Каталоги пользовательского интерфейса IDE и установщика остаются отдельными.

```text
VeroScript/Resources/Localization/<culture>/
  language.json, runtime.json, shared.json, host-binding.json, memory.json, i18n.json
Extensions/Language/Cpp/VeroScriptCpp/Resources/Localization/<culture>/embedding.json
VeroScriptInterop/Resources/Localization/<culture>/interop.json
VeroScriptTooling/Resources/Localization/<culture>/
  tooling.json, lsp.json, dap.json
Extensions/Language/Python/Resources/Localization/<culture>/python-tools.json
Extensions/Language/Python/VeroScriptPythonFrontend/Resources/Localization/<culture>/python-frontend.json
Extensions/Language/Python/VeroScriptPythonBindGen/Resources/Localization/<culture>/python-bindgen.json
Extensions/Language/Python/VeroScriptPythonTranspiler/Resources/Localization/<culture>/python-transpiler.json
Extensions/Language/Python/VeroScriptPythonAot/Resources/Localization/<culture>/python-aot.json
VeroScriptInstaller/App/Resources/Localization/<culture>/
```

При запуске непосредственно из рабочего дерева исходников ядро обнаруживает собственные каталоги, а каждый модуль SDK или инструментов добавляет свой каталог `Resources/Localization`. Явно загруженные и развёрнутые каталоги остаются авторитетными; исходные ресурсы не дополняют успешно загруженную замену.

## Обнаружение исходников

`VERO_LOCALIZATION_DIR` задаёт полный корень локализации. Если переменная не задана или не может быть загружена, ядро проверяет следующие расположения по порядку и останавливается на первом корректном дереве:

1. `localization` рядом с исполняемым файлом, затем `../assets/localization` относительно каталога исполняемого файла;
2. до восьми родительских каталогов от каталога исполняемого файла: `localization` в каждом родительском каталоге, затем каталоги ядра исходного модуля, обнаруженного в этом родительском каталоге или среди его непосредственных дочерних каталогов репозитория;
3. `localization` в текущем рабочем каталоге;
4. обнаружение исходного модуля в текущем каталоге, его родителе и родителе родителя; обнаруженный модуль добавляет `VeroScript/Resources/Localization`.

Обнаружение исходников принимает модуль, содержащий `VeroScript/Public/VeroScriptVersion.h`, или репозиторий, содержащий `CMakeLists.txt` ровно с одним таким непосредственным дочерним каталогом. Внешний каталог может быть переименован; отсутствующий или неоднозначный исходный модуль игнорируется. `InitializeModuleFromEnvironment` добавляет относительное к модулю дерево `Resources/Localization` только после того, как инициализация выбрала исходные каталоги. Успешно загруженные явные или развёрнутые деревья сохраняют собственный набор ресурсов.

## Предрелизные проверки

- Каждый дистрибутив должен включать полный и корректный каталог `en-US`;
- каждый дополнительный язык, требуемый для выпуска, должен быть скопирован, встроен или упакован вместе с целевым хостом;
- пути переведённых культур и идентификаторы сообщений должны быть подмножеством английской базы;
- не используйте устаревшую раскладку `en.json`/`zh-CN.json` с доменом в корне; текущий формат — `<culture>/<component>.json`;
- идентификаторы диагностики стабильнее отображаемого текста, поэтому хосты, LSP и DAP должны использовать `MessageId` в логике;
- после упаковки проверьте набор доступных языков, откат к английскому для отсутствующих ключей и подстановку параметров диагностики.


## Мобильные ресурсы и локализация

Общий состав мобильных каталогов, пути развёртывания и процедура явной загрузки поддерживаются в разделе [Мобильные платформы](../../../../../Extensions/Platform/Mobile/VeroScriptMobile/Resources/Docs/Developer/ru-RU/index.md#mobile-localization).

Владение буферами переводов, ошибки и сопровождение экспортов определены в разделе [Interop](../../../../../VeroScriptInterop/Resources/Docs/Developer/ru-RU/abi-and-lifetime.md#localization-abi).

<!-- docs-navigation -->

---

[Документация разработчика](index.md) · [VeroScript](../../../../../Resources/Docs/Developer/ru-RU/index.md)

Язык: [en-US](../en-US/localization-and-resources.md) · [de-DE](../de-DE/localization-and-resources.md) · [es-ES](../es-ES/localization-and-resources.md) · [fr-FR](../fr-FR/localization-and-resources.md) · [it-IT](../it-IT/localization-and-resources.md) · [ja-JP](../ja-JP/localization-and-resources.md) · [ko-KR](../ko-KR/localization-and-resources.md) · [pt-BR](../pt-BR/localization-and-resources.md) · [ru-RU](localization-and-resources.md) · [zh-CN](../zh-CN/localization-and-resources.md) · [zh-TW](../zh-TW/localization-and-resources.md)
