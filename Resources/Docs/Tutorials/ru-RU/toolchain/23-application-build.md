# Сборка библиотеки и приложения

Предварительные требования: совместимый CLI со службами Build и Application, доступное для записи хранилище и поставляемый пример `hello`. Эта задача использует только содержимое скриптов; установка нативных провайдеров или сетевых служб не требуется.

Замените `/absolute/hello` на абсолютный путь в вашей системе; например, в Windows — `C:/work/hello`.

1. Используйте ссылку на манифест, чтобы найти пример `hello`, затем скопируйте весь каталог примера по выбранному доступному для записи абсолютному пути. Сохраните `src` и `package`. Сначала проверьте план, затем соберите цель `application` с профилем `release`. Сборка автоматически включает библиотечную зависимость.

   [veroscript-build.json](../../../../../VeroScriptBuild/Resources/Examples/hello/veroscript-build.json)

```sh
veroscript build --path /absolute/hello --profile release --target application --plan --json
veroscript build --path /absolute/hello --profile release --target application
veroscript /absolute/hello/dist/release/portable/application/sample.vsapp
```

2. План отображает граф зависимостей без выполнения пользовательских шагов. Успешная сборка создаёт `dist/release/portable/application/sample.vsapp` и артефакт библиотеки. Запуск приложения выводит `result: 42` и возвращает `0`. Ошибку плана или сборки необходимо исправить до запуска; одна лишь генерация не гарантирует успешного выполнения.

3. Измените ответ библиотеки на `43`, получите новый план и пересоберите. Ожидаемый вывод станет `result: 43`. Не редактируйте сгенерированный контейнер; в качестве входных данных используйте исходники и конфигурацию сборки.

[Build](../../../../../VeroScriptBuild/Resources/Docs/User/ru-RU/index.md) · [Application](../../../../../VeroScriptApplication/Resources/Docs/User/ru-RU/index.md)

## Исходные входные файлы

- [veroscript-build.json](../../../../../VeroScriptBuild/Resources/Examples/hello/veroscript-build.json)
- [src/main.vs](../../../../../VeroScriptBuild/Resources/Examples/hello/src/main.vs)
- [src/library.vs](../../../../../VeroScriptBuild/Resources/Examples/hello/src/library.vs)
- [package/veroscript-package.json](../../../../../VeroScriptBuild/Resources/Examples/hello/package/veroscript-package.json)
- [package/scripts/library.vs](../../../../../VeroScriptBuild/Resources/Examples/hello/package/scripts/library.vs)

## Рабочий процесс с зафиксированными внешними зависимостями

Чтобы упаковать настольное приложение, зависимости которого устанавливаются при первом запуске из зафиксированного манифеста:

1. Используйте конкретную непереносимую цель (`"platform": "host"`) в `veroscript-build.json`, храните `veroscript-project.json` и `veroscript.lock` в корне проекта и добавьте цель сборки с `"environment": {"mode": "external", "provision": "locked"}`.
2. Соберите пакет (`veroscript build --path /absolute/project`).
3. Проверьте поведение только для чтения до первого запуска (`--check` и `--no-install` завершаются с ненулевым кодом, не создавая `--application-data-root`), затем выполните холодный запуск, тёплый запуск и ручной экспорт для среды выполнения только для потребления:

```sh
veroscript-runtime --check --offline --application-data-root /absolute/data-root /absolute/ext-locked.vsapp
veroscript-runtime --offline --application-data-root /absolute/data-root /absolute/ext-locked.vsapp -- arg1
veroscript-runtime --offline --no-install --application-data-root /absolute/data-root /absolute/ext-locked.vsapp -- arg1
veroscript-runtime --check --offline --application-data-root /absolute/data-root /absolute/ext-locked.vsapp

# Pure-consumer Runtime manual export:
veroscript-runtime --export-dependencies /absolute/export-dir /absolute/ext-locked.vsapp
veroscript install --path /absolute/export-dir --locked --offline
veroscript-runtime --path /absolute/export-dir /absolute/ext-locked.vsapp -- arg1
```

Ожидаемые результаты: первый `--check` завершается с ненулевым кодом без записи в `/absolute/data-root`; холодный запуск подготавливает точное зафиксированное окружение и запускает приложение; тёплый запуск и второй `--check` выполняются успешно без повторной установки; `--export-dependencies` записывает `veroscript-project.json` и `veroscript.lock` для офлайн-установки с фиксацией.

<!-- docs-navigation -->

---

[Учебные пособия](../index.md)

Язык: [en-US](../../en-US/toolchain/23-application-build.md) · [de-DE](../../de-DE/toolchain/23-application-build.md) · [es-ES](../../es-ES/toolchain/23-application-build.md) · [fr-FR](../../fr-FR/toolchain/23-application-build.md) · [it-IT](../../it-IT/toolchain/23-application-build.md) · [ja-JP](../../ja-JP/toolchain/23-application-build.md) · [ko-KR](../../ko-KR/toolchain/23-application-build.md) · [pt-BR](../../pt-BR/toolchain/23-application-build.md) · [ru-RU](23-application-build.md) · [zh-CN](../../zh-CN/toolchain/23-application-build.md) · [zh-TW](../../zh-TW/toolchain/23-application-build.md)
